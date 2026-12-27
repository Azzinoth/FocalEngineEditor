#include "ParticleEffectEditorWindow.h"
#include "../FEEditor.h"
#include "../SubSystems/FocalEngine/Core/FENoise.h"

static const ImU32 OverlayColor = IM_COL32(0x16, 0x18, 0x1C, 235);
static const float OverlayMargin = 14.0f;
static const float PlaybackControlsHeight = 54.0f;
static const float TimelineRowHeight = 28.0f;
static const float FoldedTimelineRowHeight = 18.0f;
static const float TimelineAxisHeight = 28.0f;
static const float HiddenTimelineLanesRowHeight = 30.0f;
static const double SecondsShownInTimeline = 12.0;
static const float SecondsBeforeReplay = 0.5f;
static const float SectionTitleHeight = 30.0f;
static const float SmallFontSize = 16.0f;
static const float TinyFontSize = 13.0f;

FEUUID ParticleEffectEditorWindow::ParticleEffectIDOfTextureSelection;
FEUUID ParticleEffectEditorWindow::EmitterIDOfTextureSelection;

static void RenderPoolUsageBarAt(const ImVec2 Min, const float Width, const size_t AliveParticleCount, const size_t MaxParticleCount)
{
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, ImVec2(Min.x + Width, Min.y + 3.0f), FEEditorStyle::CardBorder, 1.5f);
	if (AliveParticleCount == 0 || MaxParticleCount == 0)
		return;

	const float UsedPart = std::min(1.0f, static_cast<float>(AliveParticleCount) / static_cast<float>(MaxParticleCount));
	DrawList->AddRectFilled(Min, ImVec2(Min.x + std::max(3.0f, Width * UsedPart), Min.y + 3.0f), FEEditorStyle::TypeParticleEffect, 1.5f);
}

static void RenderValueLabel(const char* Label, const float FieldsX)
{
	ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 8.0f);
	ImGui::AlignTextToFramePadding();
	ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextMuted), "%s", Label);
	ImGui::SameLine(FieldsX);
}

static bool RenderRangeFields(const char* ID, float& From, float& To, const float Width, const float Speed, const float LowestValue, const float HighestValue, const char* Format)
{
	const float FieldWidth = floorf((Width - ImGui::CalcTextSize("to").x - 12.0f) / 2.0f);
	bool bChanged = false;

	ImGui::PushID(ID);
	ImGui::SetNextItemWidth(FieldWidth);
	if (ImGui::DragFloat("##From", &From, Speed, LowestValue, HighestValue, Format, ImGuiSliderFlags_AlwaysClamp))
	{
		To = std::max(To, From);
		bChanged = true;
	}

	ImGui::SameLine(0.0f, 6.0f);
	ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextDisabled), "to");
	ImGui::SameLine(0.0f, 6.0f);
	ImGui::SetNextItemWidth(FieldWidth);
	if (ImGui::DragFloat("##To", &To, Speed, LowestValue, HighestValue, Format, ImGuiSliderFlags_AlwaysClamp))
	{
		From = std::min(From, To);
		bChanged = true;
	}

	ImGui::PopID();
	return bChanged;
}

static void RenderOffTextInLastField()
{
	const ImVec2 FieldMin = ImGui::GetItemRectMin();
	const ImVec2 FieldMax = ImGui::GetItemRectMax();
	RenderTextAt(ImVec2(FieldMax.x - GetTextWidth("off", TinyFontSize) - 8.0f, FieldMin.y + (FieldMax.y - FieldMin.y - TinyFontSize) / 2.0f), FEEditorStyle::TextDisabled, "off", TinyFontSize);
}

static bool RenderColorField(const char* ID, glm::vec4& Color, const float Width)
{
	bool bChanged = false;
	ImGui::PushID(ID);
	if (ImGui::ColorButton("##Color", ImVec4(Color.x, Color.y, Color.z, Color.w), ImGuiColorEditFlags_AlphaPreviewHalf, ImVec2(Width, ImGui::GetFrameHeight())))
		ImGui::OpenPopup("##ColorPicker");

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 12.0f));
	if (ImGui::BeginPopup("##ColorPicker"))
	{
		ImGui::SetNextItemWidth(260.0f);
		bChanged = ImGui::ColorPicker4("##Picker", &Color.x, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_HDR | ImGuiColorEditFlags_Float);
		if (bChanged)
		{
			Color = glm::max(Color, glm::vec4(0.0f));
			Color.w = std::min(Color.w, 1.0f);
		}
		ImGui::EndPopup();
	}
	ImGui::PopStyleVar();

	ImGui::PopID();
	return bChanged;
}

static bool RenderColorRangeFields(const char* ID, glm::vec4& From, glm::vec4& To, const float Width)
{
	const float FieldWidth = floorf((Width - ImGui::CalcTextSize("to").x - 12.0f) / 2.0f);
	const bool bColorsAreTheSame = From == To;
	bool bChanged = false;

	ImGui::PushID(ID);
	if (RenderColorField("##From", From, FieldWidth))
	{
		if (bColorsAreTheSame)
			To = From;

		bChanged = true;
	}

	ImGui::SameLine(0.0f, 6.0f);
	ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextDisabled), "to");
	ImGui::SameLine(0.0f, 6.0f);
	bChanged |= RenderColorField("##To", To, FieldWidth);

	ImGui::PopID();
	return bChanged;
}

static std::string GetSizeRangeText(const float MinSize, const float MaxSize)
{
	char Text[64] = {};
	if (MinSize == MaxSize)
	{
		sprintf_s(Text, "%.2f m", MinSize);
	}
	else
	{
		sprintf_s(Text, "%.2f - %.2f m", MinSize, MaxSize);
	}

	return Text;
}

static bool RenderVectorFields(const char* ID, glm::vec3& Value, const float Width, const float Speed, const float LowestValue = -FLT_MAX)
{
	const ImU32 AxisColors[3] = { FEEditorStyle::AxisX, FEEditorStyle::AxisY, FEEditorStyle::AxisZ };
	const float FieldWidth = floorf((Width - 12.0f) / 3.0f);
	bool bChanged = false;

	ImGui::PushID(ID);
	for (int i = 0; i < 3; i++)
	{
		ImGui::PushID(i);
		ImGui::SetNextItemWidth(FieldWidth);
		bChanged |= ImGui::DragFloat("##Axis", &Value[i], Speed, LowestValue, FLT_MAX, "%.2f", ImGuiSliderFlags_AlwaysClamp);
		const ImVec2 Min = ImGui::GetItemRectMin();
		// GetColorU32 applies alpha of the style, so the mark of the axis fades when the fields are disabled.
		ImGui::GetWindowDrawList()->AddRectFilled(Min, ImVec2(Min.x + 3.0f, ImGui::GetItemRectMax().y), ImGui::GetColorU32(AxisColors[i]), 2.0f, ImDrawFlags_RoundCornersLeft);
		ImGui::PopID();
		if (i < 2)
			ImGui::SameLine(0.0f, 6.0f);
	}

	ImGui::PopID();
	return bChanged;
}

struct PictureListRow
{
	FETexture* Picture;
	const char* Name;
	const char* Effect;
	const char* Use;
	// nullptr if there is no formula.
	const char* Formula;
};

// Returns index of the row that was clicked in this frame or -1.
static int RenderPictureList(const char* ID, const std::vector<PictureListRow>& Rows, const int SelectedRowIndex)
{
	const float ListWidth = 470.0f;
	const ImVec2 RowSize = ImVec2(ListWidth - 16.0f, 78.0f);
	const ImVec2 PictureSize = ImVec2(124.0f, 70.0f);
	const PictureListRow& SelectedRow = Rows[SelectedRowIndex];
	const ImVec2 FieldMin = ImGui::GetCursorScreenPos();
	const float FieldHeight = ImGui::GetFrameHeight();
	int ClickedRowIndex = -1;

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 8.0f));
	ImGui::SetNextWindowSizeConstraints(ImVec2(ListWidth, 0.0f), ImVec2(ListWidth, FLT_MAX));
	if (ImGui::BeginCombo(ID, "", ImGuiComboFlags_HeightLargest))
	{
		ImDrawList* DrawList = ImGui::GetWindowDrawList();
		for (int i = 0; i < static_cast<int>(Rows.size()); i++)
		{
			const PictureListRow& Row = Rows[i];
			const ImVec2 Min = ImGui::GetCursorScreenPos();
			ImGui::PushID(Row.Name);
			if (ImGui::Selectable("##Row", i == SelectedRowIndex, 0, RowSize))
				ClickedRowIndex = i;
			ImGui::PopID();

			const ImVec2 PictureMin = ImVec2(Min.x + 4.0f, Min.y + 4.0f);
			DrawList->AddImageRounded(Row.Picture->GetTextureID(), PictureMin, ImVec2(PictureMin.x + PictureSize.x, PictureMin.y + PictureSize.y), ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), IM_COL32_WHITE, 3.0f);
			const float TextX = PictureMin.x + PictureSize.x + 12.0f;
			RenderTextAt(ImVec2(TextX, Min.y + 5.0f), FEEditorStyle::Text, Row.Name, SmallFontSize);
			RenderTextAt(ImVec2(TextX, Min.y + 27.0f), FEEditorStyle::TextMuted, Row.Effect, TinyFontSize);
			RenderTextAt(ImVec2(TextX, Min.y + 43.0f), FEEditorStyle::TextDisabled, Row.Use, TinyFontSize);
			if (Row.Formula != nullptr)
				RenderTextAt(ImVec2(TextX, Min.y + 59.0f), FEEditorStyle::Accent, Row.Formula, TinyFontSize);
		}

		ImGui::EndCombo();
	}

	ImGui::PopStyleVar();

	const float PictureHeight = FieldHeight - 6.0f;
	const float PictureWidth = floorf(PictureHeight * PictureSize.x / PictureSize.y);
	const ImVec2 PictureMin = ImVec2(FieldMin.x + 3.0f, FieldMin.y + 3.0f);
	ImGui::GetWindowDrawList()->AddImageRounded(SelectedRow.Picture->GetTextureID(), PictureMin, ImVec2(PictureMin.x + PictureWidth, PictureMin.y + PictureHeight), ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), IM_COL32_WHITE, 2.0f);
	RenderTextAt(ImVec2(PictureMin.x + PictureWidth + 8.0f, FieldMin.y + (FieldHeight - SmallFontSize) / 2.0f), FEEditorStyle::Text, SelectedRow.Name, SmallFontSize);
	return ClickedRowIndex;
}

struct BlendModeOfParticles
{
	FEBlendMode Mode;
	const char* Name;
	const char* Effect;
	const char* Use;
	const char* Formula;
};

// Opaque and Masked are not here, particles with them are drawn as Additive.
static const BlendModeOfParticles BlendModesOfParticles[] = {
	{ FEBlendMode::Translucent, "Translucent", "Covers the scene by its alpha.", "Smoke, dust, leaves.", "scene x (1 - alpha) + color x alpha" },
	{ FEBlendMode::Additive, "Additive", "Color is added to the scene.", "Fire, sparks, glow.", "scene + color x alpha" },
	{ FEBlendMode::PremultipliedAlpha, "Premultiplied alpha", "Texture colors are multiplied by alpha.", "Fire with smoke in one texture.", "scene x (1 - alpha) + color" },
	{ FEBlendMode::Multiply, "Multiply", "Scene is multiplied by the color.", "Shadows, dirt, tinted glass.", "scene x color" }
};

static const BlendModeOfParticles& GetBlendModeOfParticles(const FEBlendMode Mode)
{
	for (const BlendModeOfParticles& BlendMode : BlendModesOfParticles)
	{
		if (BlendMode.Mode == Mode)
			return BlendMode;
	}

	return BlendModesOfParticles[1];
}

static FETexture* GetBlendModePicture(const FEBlendMode Mode)
{
	static std::unordered_map<FEBlendMode, FETexture*> Pictures;
	if (Pictures.find(Mode) != Pictures.end())
		return Pictures[Mode];

	const int Width = 248;
	const int Height = 140;
	const glm::vec3 ParticleColor = glm::vec3(1.0f, 0.55f, 0.25f);
	const glm::vec3 DarkMiddleColor = glm::vec3(0.16f, 0.15f, 0.15f);
	std::vector<unsigned char> Pixels(static_cast<size_t>(Width) * Height * 4, 255);
	for (int y = 0; y < Height; y++)
	{
		const float DistanceFromBandMiddle = fabsf((y + 0.5f) / Height - 0.5f) / 0.3f;
		const float Alpha = glm::clamp((1.0f - DistanceFromBandMiddle) / 0.35f, 0.0f, 1.0f);
		// Band for PremultipliedAlpha has a dark middle with alpha and a glow without alpha around it.
		const float DarkMiddleAlpha = glm::clamp((0.45f - DistanceFromBandMiddle) / 0.2f, 0.0f, 1.0f);
		const float Glow = glm::clamp(1.0f - DistanceFromBandMiddle, 0.0f, 1.0f) * (1.0f - DarkMiddleAlpha);
		for (int x = 0; x < Width; x++)
		{
			const glm::vec3 Scene = glm::vec3((x + 0.5f) / Width);
			glm::vec3 Result;
			switch (Mode)
			{
				case FEBlendMode::Translucent:
					Result = glm::mix(Scene, ParticleColor, Alpha);
					break;

				case FEBlendMode::PremultipliedAlpha:
					Result = Scene * (1.0f - DarkMiddleAlpha) + DarkMiddleColor * DarkMiddleAlpha + ParticleColor * Glow;
					break;

				case FEBlendMode::Multiply:
					Result = Scene * glm::mix(glm::vec3(1.0f), ParticleColor, Alpha);
					break;

				default:
					Result = Scene + ParticleColor * Alpha;
			}

			unsigned char* Pixel = &Pixels[(static_cast<size_t>(y) * Width + x) * 4];
			for (int i = 0; i < 3; i++)
				Pixel[i] = static_cast<unsigned char>(glm::clamp(Result[i], 0.0f, 1.0f) * 255.0f);
		}
	}

	FETexture* Picture = RESOURCE_MANAGER.RawDataToFETexture(Pixels.data(), Width, Height, GL_RGBA8);
	RESOURCE_MANAGER.SetTag(Picture, EDITOR_RESOURCE_TAG);
	Pictures[Mode] = Picture;
	return Picture;
}

static bool RenderBlendModeList(FEBlendMode& BlendMode)
{
	std::vector<PictureListRow> Rows;
	for (const BlendModeOfParticles& CurrentBlendMode : BlendModesOfParticles)
		Rows.push_back({ GetBlendModePicture(CurrentBlendMode.Mode), CurrentBlendMode.Name, CurrentBlendMode.Effect, CurrentBlendMode.Use, CurrentBlendMode.Formula });

	const FEBlendMode PreviousBlendMode = BlendMode;
	const int SelectedRow = static_cast<int>(&GetBlendModeOfParticles(BlendMode) - BlendModesOfParticles);
	const int ClickedRow = RenderPictureList("##BlendMode", Rows, SelectedRow);
	if (ClickedRow != -1)
		BlendMode = BlendModesOfParticles[ClickedRow].Mode;

	return BlendMode != PreviousBlendMode;
}

struct NoiseTypeOfParticles
{
	FEParticleNoiseType Type;
	const char* Name;
	const char* Effect;
	const char* Use;
};

static const NoiseTypeOfParticles NoiseTypesOfParticles[] = {
	{ FEParticleNoiseType::Swirl, "Swirl", "Smooth round swirls, particles stay spread.", "Smoke, magic, embers." },
	{ FEParticleNoiseType::FlatSwirl, "Flat swirl", "Swirls only sideways, never up or down.", "Snow, leaves, ground fog." },
	{ FEParticleNoiseType::Drift, "Drift", "Wide soft pushes, particles form streams.", "Dust, sand, mist." },
	{ FEParticleNoiseType::Jitter, "Jitter", "Each particle shakes on its own.", "Insects, fireflies, sparks." }
};

// Paths of particles that are moved by the noise.
static FETexture* GetNoiseTypePicture(const FEParticleNoiseType Type)
{
	static std::unordered_map<FEParticleNoiseType, FETexture*> Pictures;
	if (Pictures.find(Type) != Pictures.end())
		return Pictures[Type];

	const int Width = 248;
	const int Height = 140;
	const float PixelsPerMeter = 50.0f;
	const int PathsInRow = 16;
	const int PathCount = PathsInRow * 9;
	const int PointsInPath = 100;
	const float DistanceBetweenPoints = 0.01f;
	const float DirectionChangesOfJitter = 5.0f;
	// Flat swirls are visible only from above, so they are shown from there and at an angle.
	const float HeightOfFlatView = Type == FEParticleNoiseType::FlatSwirl ? 0.45f : 1.0f;

	std::vector<float> Brightness(static_cast<size_t>(Width) * Height, 0.0f);
	for (int PathIndex = 0; PathIndex < PathCount; PathIndex++)
	{
		const float StartX = (PathIndex % PathsInRow + FERandom::GetRandomNumberFromSeed(PathIndex, 0)) * Width / PathsInRow;
		const float StartY = (PathIndex / PathsInRow + FERandom::GetRandomNumberFromSeed(PathIndex, 1)) * Height * PathsInRow / PathCount;
		glm::vec2 PositionInPicture = glm::vec2(StartX, StartY / HeightOfFlatView) / PixelsPerMeter;
		for (int PointIndex = 0; PointIndex < PointsInPath; PointIndex++)
		{
			const float PartOfPath = static_cast<float>(PointIndex + 1) / PointsInPath;
			switch (Type)
			{
				case FEParticleNoiseType::FlatSwirl:
				{
					const glm::vec3 Noise = FENoise::GetHorizontalCurlNoise(glm::vec3(PositionInPicture.x, 0.3f, PositionInPicture.y));
					PositionInPicture += glm::vec2(Noise.x, Noise.z) * DistanceBetweenPoints;
					break;
				}

				case FEParticleNoiseType::Drift:
					PositionInPicture += glm::vec2(FENoise::GetVectorNoise(glm::vec3(PositionInPicture, 0.3f))) * DistanceBetweenPoints;
					break;

				case FEParticleNoiseType::Jitter:
					PositionInPicture += glm::vec2(FENoise::GetVectorNoiseOverTime(PathIndex, PartOfPath * DirectionChangesOfJitter)) * DistanceBetweenPoints;
					break;

				default:
					PositionInPicture += glm::vec2(FENoise::GetCurlNoise(glm::vec3(PositionInPicture, 0.3f))) * DistanceBetweenPoints;
			}

			// Path becomes brighter to its end, where the particle is.
			const bool bEndOfPath = PointIndex == PointsInPath - 1;
			const float PointRadius = bEndOfPath ? 2.6f : 1.6f;
			const float PointBrightness = bEndOfPath ? 1.0f : PartOfPath * PartOfPath * 0.8f;
			const glm::vec2 Pixel = PositionInPicture * PixelsPerMeter * glm::vec2(1.0f, HeightOfFlatView);
			for (int y = std::max(0, static_cast<int>(Pixel.y - PointRadius)); y <= std::min(Height - 1, static_cast<int>(Pixel.y + PointRadius) + 1); y++)
			{
				for (int x = std::max(0, static_cast<int>(Pixel.x - PointRadius)); x <= std::min(Width - 1, static_cast<int>(Pixel.x + PointRadius) + 1); x++)
				{
					const float PartOfPixelInPoint = glm::clamp(PointRadius - glm::distance(Pixel, glm::vec2(x, y)), 0.0f, 1.0f);
					float& PixelBrightness = Brightness[static_cast<size_t>(y) * Width + x];
					PixelBrightness = std::max(PixelBrightness, PartOfPixelInPoint * PointBrightness);
				}
			}
		}
	}

	const ImVec4 BackgroundColor = FEEditorStyle::ToVec4(FEEditorStyle::Background);
	const ImVec4 PathColor = FEEditorStyle::ToVec4(FEEditorStyle::TypeParticleEffect);
	std::vector<unsigned char> Pixels(Brightness.size() * 4, 255);
	for (size_t i = 0; i < Brightness.size(); i++)
	{
		const glm::vec3 Color = glm::mix(glm::vec3(BackgroundColor.x, BackgroundColor.y, BackgroundColor.z), glm::vec3(PathColor.x, PathColor.y, PathColor.z), Brightness[i]);
		for (int j = 0; j < 3; j++)
			Pixels[i * 4 + j] = static_cast<unsigned char>(Color[j] * 255.0f);
	}

	FETexture* Picture = RESOURCE_MANAGER.RawDataToFETexture(Pixels.data(), Width, Height, GL_RGBA8);
	RESOURCE_MANAGER.SetTag(Picture, EDITOR_RESOURCE_TAG);
	Pictures[Type] = Picture;
	return Picture;
}

static bool RenderNoiseTypeList(FEParticleNoiseType& NoiseType)
{
	std::vector<PictureListRow> Rows;
	int SelectedRow = 0;
	for (const NoiseTypeOfParticles& CurrentNoiseType : NoiseTypesOfParticles)
	{
		if (CurrentNoiseType.Type == NoiseType)
			SelectedRow = static_cast<int>(Rows.size());

		Rows.push_back({ GetNoiseTypePicture(CurrentNoiseType.Type), CurrentNoiseType.Name, CurrentNoiseType.Effect, CurrentNoiseType.Use, nullptr });
	}

	const FEParticleNoiseType PreviousNoiseType = NoiseType;
	const int ClickedRow = RenderPictureList("##NoiseType", Rows, SelectedRow);
	if (ClickedRow != -1)
		NoiseType = NoiseTypesOfParticles[ClickedRow].Type;

	return NoiseType != PreviousNoiseType;
}

static bool RenderFlipbookGridFields(int& Columns, int& Rows, const float Width)
{
	const float FieldWidth = floorf((Width - ImGui::CalcTextSize("x").x - 12.0f) / 2.0f);
	bool bChanged = false;

	ImGui::BeginGroup();
	ImGui::SetNextItemWidth(FieldWidth);
	bChanged |= ImGui::DragInt("##FlipbookColumns", &Columns, 0.1f, 1, 64, "%d", ImGuiSliderFlags_AlwaysClamp);
	ImGui::SameLine(0.0f, 6.0f);
	ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextDisabled), "x");
	ImGui::SameLine(0.0f, 6.0f);
	ImGui::SetNextItemWidth(FieldWidth);
	bChanged |= ImGui::DragInt("##FlipbookRows", &Rows, 0.1f, 1, 64, "%d", ImGuiSliderFlags_AlwaysClamp);
	if (Columns * Rows == 1)
		RenderOffTextInLastField();

	ImGui::EndGroup();
	return bChanged;
}

static std::vector<FEObject*> GetTexturesForParticles()
{
	std::vector<FEObject*> Result = { RESOURCE_MANAGER.NoTexture };
	for (const FEUUID& TextureID : RESOURCE_MANAGER.GetTextureIDList())
	{
		FETexture* Texture = RESOURCE_MANAGER.GetTexture(TextureID);
		if (Texture->GetType() == FE_TEXTURE_TYPE::FE_TEXTURE_2D && Texture->GetTag() != ENGINE_RESOURCE_TAG && Texture->GetTag() != EDITOR_RESOURCE_TAG)
			Result.push_back(Texture);
	}

	return Result;
}

// Texture over squares that show where it is transparent, without a texture it is the soft round dot that particles are drawn as.
static void RenderTextureOfParticlesAt(FETexture* Texture, const ImVec2 Min, const float Size, const ImU32 BorderColor)
{
	const ImVec2 Max = ImVec2(Min.x + Size, Min.y + Size);
	const float SquareSize = Size / 13.0f;
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, Max, IM_COL32(0x0C, 0x0D, 0x10, 255));
	for (int Row = 0; Row < 13; Row++)
	{
		for (int Column = Row % 2; Column < 13; Column += 2)
			DrawList->AddRectFilled(ImVec2(Min.x + Column * SquareSize, Min.y + Row * SquareSize), ImVec2(Min.x + (Column + 1) * SquareSize, Min.y + (Row + 1) * SquareSize), IM_COL32(0x26, 0x29, 0x2F, 255));
	}

	if (Texture != nullptr)
	{
		DrawList->AddImage(Texture->GetTextureID(), Min, Max);
	}
	else
	{
		const int CircleCount = static_cast<int>(Size / 2.0f);
		for (int i = 0; i < CircleCount; i++)
			DrawList->AddCircleFilled(ImVec2(Min.x + Size / 2.0f, Min.y + Size / 2.0f), Size / 2.0f * (1.0f - static_cast<float>(i) / CircleCount), IM_COL32(255, 255, 255, 255 / CircleCount + 1), 32);
	}

	DrawList->AddRect(Min, Max, BorderColor);
}

ParticleEffectEditorWindow::ParticleEffectEditorWindow(FEParticleEffect* ParticleEffect) : FEAssetViewWindow(ParticleEffect == nullptr ? nullptr : CreateViewScene("Particle effect view scene"))
{
	if (ParticleEffect == nullptr)
		return;

	ParticleEffectID = ParticleEffect->GetID();
	bFloatingAtStart = true;
	FloatingSize = 0.75f;

	PreviewEntity = Scene->CreateEntity("Particle effect view preview");
	PreviewEntity->AddComponent<FEParticleComponent>(ParticleEffect);
	TextureTarget = DRAG_AND_DROP_MANAGER.AddTarget(FE_TEXTURE, DragAndDropTextureCallback, reinterpret_cast<void**>(this), "Drop to assign texture");

	FEEntity* ViewCamera = InjectModelViewCamera();
	if (ViewCamera != nullptr)
	{
		FECameraComponent& CameraComponent = ViewCamera->GetComponent<FECameraComponent>();
		CameraComponent.SetDistanceFogEnabled(false);
		CameraComponent.SetClearColor(glm::vec4(0.012f, 0.014f, 0.018f, 1.0f));
		// Effect has no bounds yet, camera is placed for an effect that is a few meters tall.
		SetViewCameraTarget(glm::vec3(0.0f, 1.7f, 0.0f), 9.5f);
	}
}

ParticleEffectEditorWindow::~ParticleEffectEditorWindow()
{
	delete TextureTarget;
	DeleteViewScene();
}

void ParticleEffectEditorWindow::Open(FEParticleEffect* ParticleEffect)
{
	const std::string WindowCaption = "Particle effect: " + ParticleEffect->GetName() + "##" + UNIQUE_ID.ToString(ParticleEffect->GetID());
	if (FE_IMGUI_WINDOW_MANAGER.GetWindowByCaption(WindowCaption) != nullptr)
	{
		ImGui::SetWindowFocus(WindowCaption.c_str());
		return;
	}

	ParticleEffectEditorWindow* NewWindow = new ParticleEffectEditorWindow(ParticleEffect);
	NewWindow->SetCaption(WindowCaption);
	EDITOR.RegisterEditorSceneWindow(NewWindow);
}

void ParticleEffectEditorWindow::ReplayFinishedEffect()
{
	FEParticleComponent& ParticleComponent = PreviewEntity->GetComponent<FEParticleComponent>();
	if (bPaused || bEmissionStoppedByUser || !ParticleComponent.IsFinished())
	{
		SecondsAfterFinish = 0.0f;
		return;
	}

	SecondsAfterFinish += ImGui::GetIO().DeltaTime;
	if (SecondsAfterFinish >= SecondsBeforeReplay)
		ParticleComponent.Restart();
}

float ParticleEffectEditorWindow::GetPlaybackStripHeight(const float ViewHeight) const
{
	if (bTimelineFolded)
		return PlaybackControlsHeight;

	FEParticleEffect* ParticleEffect = RESOURCE_MANAGER.GetParticleEffect(ParticleEffectID);
	float LanesHeight = 0.0f;
	bool bAnyLaneIsHidden = false;
	for (size_t i = 0; i < ParticleEffect->GetEmitterCount(); i++)
	{
		const FEUUID& EmitterID = ParticleEffect->GetEmitter(i)->ID;
		if (HiddenTimelineLanes.contains(EmitterID))
		{
			bAnyLaneIsHidden = true;
		}
		else
		{
			LanesHeight += FoldedTimelineLanes.contains(EmitterID) ? FoldedTimelineRowHeight : TimelineRowHeight;
		}
	}

	// Lanes take a third of the view at most, more lanes are scrolled.
	LanesHeight = std::min(LanesHeight, floorf(ViewHeight / 3.0f));
	return PlaybackControlsHeight + LanesHeight + TimelineAxisHeight + (bAnyLaneIsHidden ? HiddenTimelineLanesRowHeight : 0.0f);
}

void ParticleEffectEditorWindow::RenderPlaybackStrip(const ImRect View, const float StripHeight)
{
	FEParticleComponent& ParticleComponent = PreviewEntity->GetComponent<FEParticleComponent>();

	const ImVec2 Max = ImVec2(View.Max.x - OverlayMargin, View.Max.y - OverlayMargin);
	const ImVec2 Min = ImVec2(View.Min.x + OverlayMargin, Max.y - StripHeight);
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, Max, OverlayColor, 8.0f);

	if (!bTimelineFolded)
		RenderTimeline(ImVec2(Min.x, Min.y + PlaybackControlsHeight), Max);

	const float ButtonY = Min.y + 10.0f;
	if (RenderButtonAt("##Restart", "Restart", ImVec2(Min.x + 10.0f, ButtonY), ImVec2(84.0f, 34.0f), SmallFontSize))
	{
		ParticleComponent.Restart();
		bEmissionStoppedByUser = false;
	}

	if (RenderButtonAt("##Pause", bPaused ? "Play" : "Pause", ImVec2(Min.x + 102.0f, ButtonY), ImVec2(72.0f, 34.0f), SmallFontSize, bPaused))
		bPaused = !bPaused;

	if (RenderButtonAt("##StopEmitting", "Stop emitting", ImVec2(Min.x + 182.0f, ButtonY), ImVec2(136.0f, 34.0f), SmallFontSize))
	{
		ParticleComponent.StopEmitting();
		bEmissionStoppedByUser = true;
	}
	ShowToolTipWithPadding("No new particles, the ones that are alive finish their life. Restart plays the effect again.");

	const float Speeds[4] = { 0.25f, 0.5f, 1.0f, 2.0f };
	const char* SpeedNames[4] = { "0.25x", "0.5x", "1x", "2x" };
	const ImDrawFlags SpeedCorners[4] = { ImDrawFlags_RoundCornersLeft, ImDrawFlags_RoundCornersNone, ImDrawFlags_RoundCornersNone, ImDrawFlags_RoundCornersRight };
	ImGui::PushFont(nullptr, SmallFontSize);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 9.0f));
	ImGui::SetCursorScreenPos(ImVec2(Min.x + 332.0f, ButtonY));
	for (int i = 0; i < 4; i++)
	{
		if (i > 0)
			ImGui::SameLine(0.0f, 0.0f);

		if (RenderSwitchButton(SpeedNames[i], PlaybackSpeed == Speeds[i], SpeedCorners[i]))
			PlaybackSpeed = Speeds[i];
	}
	const float ControlsMaxX = ImGui::GetItemRectMax().x;
	ImGui::PopStyleVar();
	ImGui::PopFont();

	const ImVec2 FoldButtonMin = ImVec2(Max.x - 44.0f, ButtonY);
	ImGui::SetCursorScreenPos(FoldButtonMin);
	const bool bFoldButtonPressed = ImGui::InvisibleButton("##FoldTimeline", ImVec2(34.0f, 34.0f));
	DrawList->AddRectFilled(FoldButtonMin, ImVec2(FoldButtonMin.x + 34.0f, FoldButtonMin.y + 34.0f), ImGui::IsItemHovered() ? FEEditorStyle::ButtonHovered : FEEditorStyle::Button, 4.0f);
	DrawList->AddRect(FoldButtonMin, ImVec2(FoldButtonMin.x + 34.0f, FoldButtonMin.y + 34.0f), FEEditorStyle::ButtonBorder, 4.0f);
	ImGui::RenderArrow(DrawList, ImVec2(FoldButtonMin.x + 7.0f, FoldButtonMin.y + 7.0f), FEEditorStyle::Text, bTimelineFolded ? ImGuiDir_Up : ImGuiDir_Down);
	ShowToolTipWithPadding(bTimelineFolded ? "Show timeline" : "Hide timeline");
	if (bFoldButtonPressed)
		bTimelineFolded = !bTimelineFolded;

	char TimeText[32] = {};
	sprintf_s(TimeText, "%.1f s", ParticleComponent.GetPlaybackTime());
	const std::string CountText = GetNumberWithSeparators(ParticleComponent.GetAliveParticleCount());
	const float TimeX = FoldButtonMin.x - 14.0f - GetTextWidth("Time 0000.0 s", SmallFontSize);
	const float CountX = TimeX - 26.0f - GetTextWidth("Particles " + CountText, SmallFontSize);
	// Numbers are not shown in a window that is too narrow for them.
	if (CountX < ControlsMaxX + 16.0f)
		return;

	const float TextY = Min.y + (PlaybackControlsHeight - SmallFontSize) / 2.0f;
	RenderTextAt(ImVec2(CountX, TextY), FEEditorStyle::TextMuted, "Particles", SmallFontSize);
	RenderTextAt(ImVec2(CountX + GetTextWidth("Particles ", SmallFontSize), TextY), FEEditorStyle::Text, CountText, SmallFontSize);
	RenderTextAt(ImVec2(TimeX, TextY), FEEditorStyle::TextMuted, "Time", SmallFontSize);
	RenderTextAt(ImVec2(TimeX + GetTextWidth("Time ", SmallFontSize), TextY), FEEditorStyle::Text, TimeText, SmallFontSize);
}

void ParticleEffectEditorWindow::RenderTimeline(const ImVec2 Min, const ImVec2 Max)
{
	FEParticleEffect* ParticleEffect = RESOURCE_MANAGER.GetParticleEffect(ParticleEffectID);
	const double PlaybackTime = PreviewEntity->GetComponent<FEParticleComponent>().GetPlaybackTime();
	const size_t EmitterCount = ParticleEffect->GetEmitterCount();
	const float LaneNameWidth = 148.0f;
	const float LanesX = Min.x + 10.0f + LaneNameWidth;
	float LanesWidth = Max.x - 14.0f - LanesX;

	size_t HiddenLaneCount = 0;
	for (size_t i = 0; i < EmitterCount; i++)
		HiddenLaneCount += HiddenTimelineLanes.contains(ParticleEffect->GetEmitter(i)->ID) ? 1 : 0;

	if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
		DraggedBurstIndex = -1;

	const float AxisY = Max.y - TimelineAxisHeight - (HiddenLaneCount > 0 ? HiddenTimelineLanesRowHeight : 0.0f);
	// Time does not move under the mouse, so a burst can be caught.
	if (DraggedBurstIndex == -1 && !ImGui::IsMouseHoveringRect(Min, ImVec2(Max.x, AxisY)))
		FirstSecondOfTimeline = std::max(0.0, PlaybackTime - 4.0);

	// Lanes are changed after all of them are rendered, so the strip keeps the height it has in this frame.
	const FEUUID* LaneToHideOrShow = nullptr;
	const FEUUID* LaneToFoldOrUnfold = nullptr;
	bool bChanged = false;

	if (AxisY > Min.y)
	{
		ImGui::SetCursorScreenPos(Min);
		ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32_BLACK_TRANS);
		ImGui::BeginChild("##TimelineLanes", ImVec2(Max.x - Min.x, AxisY - Min.y));
		ImDrawList* DrawList = ImGui::GetWindowDrawList();
		LanesWidth = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x - 14.0f - LanesX;

		float RowY = ImGui::GetCursorScreenPos().y;
		for (size_t i = 0; i < EmitterCount; i++)
		{
			FEParticleEmitter* Emitter = ParticleEffect->GetEmitter(i);
			if (HiddenTimelineLanes.contains(Emitter->ID))
				continue;

			const bool bFolded = FoldedTimelineLanes.contains(Emitter->ID);
			const float RowHeight = bFolded ? FoldedTimelineRowHeight : TimelineRowHeight;
			const float LaneHeight = bFolded ? 8.0f : RowHeight - 4.0f;
			const float FontSize = bFolded ? TinyFontSize : SmallFontSize;
			const float EyeHalfSize = bFolded ? 7.0f : 9.0f;
			const float RowCenterY = RowY + (RowHeight - 4.0f) / 2.0f;
			const ImVec2 MarkSize = ImVec2(20.0f, RowHeight - 4.0f);

			ImGui::PushID(static_cast<int>(i));
			ImGui::SetCursorScreenPos(ImVec2(Min.x + 11.0f, RowY));
			if (ImGui::InvisibleButton("##Hide", MarkSize))
				LaneToHideOrShow = &Emitter->ID;
			DrawList->AddImage(SCENE_GRAPH_WINDOW.GetVisibilityIcon(true)->GetTextureID(), ImVec2(Min.x + 12.0f, RowCenterY - EyeHalfSize), ImVec2(Min.x + 12.0f + EyeHalfSize * 2.0f, RowCenterY + EyeHalfSize), ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), ImGui::IsItemHovered() ? IM_COL32_WHITE : IM_COL32(255, 255, 255, 170));
			ShowToolTipWithPadding("Hide this lane");

			ImGui::SetCursorScreenPos(ImVec2(Min.x + 32.0f, RowY));
			if (ImGui::InvisibleButton("##Fold", MarkSize))
				LaneToFoldOrUnfold = &Emitter->ID;
			ImGui::RenderArrow(DrawList, ImVec2(Min.x + 34.0f, RowCenterY - 7.0f), ImGui::IsItemHovered() ? FEEditorStyle::Text : FEEditorStyle::TextMuted, bFolded ? ImGuiDir_Right : ImGuiDir_Down, 0.7f);

			const float NameX = Min.x + 54.0f;
			ImGui::SetCursorScreenPos(ImVec2(NameX, RowY));
			if (ImGui::InvisibleButton("##Name", ImVec2(LanesX - 6.0f - NameX, RowHeight - 4.0f)))
				SelectedEmitterID = Emitter->ID;
			RenderTextAt(ImVec2(NameX, RowCenterY - FontSize / 2.0f), Emitter->ID == SelectedEmitterID ? FEEditorStyle::Text : FEEditorStyle::TextMuted, Emitter->Name, FontSize, LanesX - 8.0f - NameX);

			bChanged |= RenderTimelineLane(Emitter, ImVec2(LanesX, RowCenterY - LaneHeight / 2.0f), ImVec2(LanesWidth, LaneHeight), bFolded);
			ImGui::PopID();
			RowY += RowHeight;
		}

		const float CurrentTimeX = floorf(LanesX + static_cast<float>((PlaybackTime - FirstSecondOfTimeline) / SecondsShownInTimeline) * LanesWidth) + 0.5f;
		if (CurrentTimeX >= LanesX && CurrentTimeX <= LanesX + LanesWidth)
			DrawList->AddLine(ImVec2(CurrentTimeX, Min.y), ImVec2(CurrentTimeX, AxisY), FEEditorStyle::Text);

		ImGui::EndChild();
		ImGui::PopStyleColor();
	}

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	for (int Second = static_cast<int>(std::ceil(FirstSecondOfTimeline)); Second <= static_cast<int>(FirstSecondOfTimeline + SecondsShownInTimeline); Second++)
	{
		const float TickX = floorf(LanesX + static_cast<float>((Second - FirstSecondOfTimeline) / SecondsShownInTimeline) * LanesWidth) + 0.5f;
		DrawList->AddLine(ImVec2(TickX, AxisY), ImVec2(TickX, AxisY + 4.0f), FEEditorStyle::TextDisabled);
		if (TickX < LanesX + LanesWidth - 24.0f)
			RenderTextAt(ImVec2(TickX + 3.0f, AxisY + 2.0f), FEEditorStyle::TextDisabled, std::to_string(Second) + " s", TinyFontSize);
	}

	if (HiddenLaneCount > 0)
	{
		const float ChipY = AxisY + TimelineAxisHeight - 4.0f;
		float ChipX = Min.x + 14.0f;
		RenderTextAt(ImVec2(ChipX, ChipY + 4.0f), FEEditorStyle::TextDisabled, "Hidden", TinyFontSize);
		ChipX += GetTextWidth("Hidden", TinyFontSize) + 10.0f;
		for (size_t i = 0; i < EmitterCount; i++)
		{
			const FEParticleEmitter* Emitter = ParticleEffect->GetEmitter(i);
			if (!HiddenTimelineLanes.contains(Emitter->ID))
				continue;

			const float NameWidth = std::min(GetTextWidth(Emitter->Name, TinyFontSize), 120.0f);
			const ImVec2 ChipMax = ImVec2(ChipX + 34.0f + NameWidth, ChipY + 22.0f);
			// Chips that have no room are not shown, room appears when lanes of other chips are shown.
			if (ChipMax.x > Max.x - 14.0f)
				break;

			ImGui::PushID(static_cast<int>(i));
			ImGui::SetCursorScreenPos(ImVec2(ChipX, ChipY));
			if (ImGui::InvisibleButton("##Show", ImVec2(ChipMax.x - ChipX, 22.0f)))
				LaneToHideOrShow = &Emitter->ID;
			ImGui::PopID();

			DrawList->AddRectFilled(ImVec2(ChipX, ChipY), ChipMax, ImGui::IsItemHovered() ? FEEditorStyle::ButtonHovered : FEEditorStyle::Button, 11.0f);
			DrawList->AddRect(ImVec2(ChipX, ChipY), ChipMax, FEEditorStyle::ButtonBorder, 11.0f);
			DrawList->AddImage(SCENE_GRAPH_WINDOW.GetVisibilityIcon(false)->GetTextureID(), ImVec2(ChipX + 5.0f, ChipY + 3.0f), ImVec2(ChipX + 21.0f, ChipY + 19.0f));
			RenderTextAt(ImVec2(ChipX + 24.0f, ChipY + 4.0f), FEEditorStyle::TextMuted, Emitter->Name, TinyFontSize, NameWidth + 1.0f);
			ShowToolTipWithPadding("Show this lane");
			ChipX = ChipMax.x + 6.0f;
		}
	}

	const auto AddOrRemoveLane = [](std::unordered_set<FEUUID>& Lanes, const FEUUID& EmitterID) {
		if (Lanes.erase(EmitterID) == 0)
			Lanes.insert(EmitterID);
	};

	if (LaneToHideOrShow != nullptr)
		AddOrRemoveLane(HiddenTimelineLanes, *LaneToHideOrShow);

	if (LaneToFoldOrUnfold != nullptr)
		AddOrRemoveLane(FoldedTimelineLanes, *LaneToFoldOrUnfold);

	if (bChanged)
		PROJECT_MANAGER.GetCurrent()->SetModified(true);
}

bool ParticleEffectEditorWindow::RenderTimelineLane(FEParticleEmitter* Emitter, const ImVec2 Min, const ImVec2 Size, const bool bFolded)
{
	const ImU32 CycleColors[2] = { IM_COL32(0x22, 0x50, 0x6B, 255), IM_COL32(0x1B, 0x41, 0x59, 255) };
	const ImU32 StartDelayColor = IM_COL32(0x3A, 0x40, 0x4B, 255);
	const float DistanceToGrabBurst = 6.0f;
	const ImVec2 Max = ImVec2(Min.x + Size.x, Min.y + Size.y);
	const float Rounding = bFolded ? 2.0f : 3.0f;
	std::vector<FEParticleBurst>& Bursts = Emitter->Bursts;
	const float LastTimeOfCycle = std::nextafter(Emitter->Duration, 0.0f);
	// Cycles of a very short duration would be thinner than a pixel.
	const bool bCyclesAreWideEnoughToShow = Emitter->Duration / SecondsShownInTimeline * Size.x >= 2.0;
	const auto TimeToX = [&](const double Time) { return floorf(Min.x + static_cast<float>((Time - FirstSecondOfTimeline) / SecondsShownInTimeline) * Size.x); };

	ImGui::SetCursorScreenPos(Min);
	ImGui::InvisibleButton("##Lane", Size);
	const bool bHovered = ImGui::IsItemHovered();
	const ImVec2 Mouse = ImGui::GetIO().MousePos;
	const double TimeUnderMouse = FirstSecondOfTimeline + (Mouse.x - Min.x) / Size.x * SecondsShownInTimeline;
	if (bHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
		SelectedEmitterID = Emitter->ID;

	const bool bSelected = Emitter->ID == SelectedEmitterID;
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, Max, FEEditorStyle::Background, Rounding);
	DrawList->PushClipRect(Min, Max, true);
	if (Emitter->StartDelay > 0.0f)
		DrawList->AddRectFilled(ImVec2(TimeToX(0.0), Min.y), ImVec2(TimeToX(Emitter->StartDelay), Max.y), StartDelayColor);

	size_t LargestCount = 1;
	for (const FEParticleBurst& Burst : Bursts)
		LargestCount = std::max(LargestCount, Burst.Count);

	int BurstUnderMouse = -1;
	double CycleStartUnderMouse = 0.0;
	float DistanceToBurstUnderMouse = DistanceToGrabBurst;
	const double SecondsOfEmitterAtStart = FirstSecondOfTimeline - Emitter->StartDelay;
	const int FirstCycle = Emitter->bLooping ? std::max(0, static_cast<int>(std::floor(SecondsOfEmitterAtStart / Emitter->Duration))) : 0;
	const int LastCycle = Emitter->bLooping ? static_cast<int>(std::floor((SecondsOfEmitterAtStart + SecondsShownInTimeline) / Emitter->Duration)) : 0;
	for (int Cycle = FirstCycle; bCyclesAreWideEnoughToShow && Cycle <= LastCycle; Cycle++)
	{
		const double CycleStart = Emitter->StartDelay + Cycle * static_cast<double>(Emitter->Duration);
		DrawList->AddRectFilled(ImVec2(TimeToX(CycleStart), Min.y), ImVec2(TimeToX(CycleStart + Emitter->Duration) - 1.0f, Max.y), CycleColors[Cycle % 2]);
		for (int i = 0; i < static_cast<int>(Bursts.size()); i++)
		{
			// A burst that is not inside the duration never happens, it is shown before the end of the cycle, so it can be selected.
			const bool bInsideDuration = Bursts[i].Time >= 0.0f && Bursts[i].Time < Emitter->Duration;
			const float BarX = bInsideDuration ? TimeToX(CycleStart + Bursts[i].Time) : TimeToX(CycleStart + Emitter->Duration) - 4.0f;
			// A folded lane has no room for heights, a burst is a mark over its whole height.
			const float BarHeight = bFolded ? Size.y : std::max(5.0f, (Size.y - 4.0f) * static_cast<float>(Bursts[i].Count) / static_cast<float>(LargestCount));
			const float BarBottom = bFolded ? Max.y : Max.y - 2.0f;
			ImU32 BarColor = FEEditorStyle::TypeParticleEffect;
			if (!bInsideDuration)
			{
				BarColor = FEEditorStyle::Warning;
			}
			else if (bSelected && i == SelectedBurstIndex)
			{
				BarColor = FEEditorStyle::Accent;
			}

			DrawList->AddRectFilled(ImVec2(BarX - 2.0f, BarBottom - BarHeight), ImVec2(BarX + 3.0f, BarBottom), BarColor, bFolded ? 0.0f : 2.0f);
			if (bFolded)
				continue;

			if (bSelected && i == SelectedBurstIndex)
				DrawList->AddRect(ImVec2(BarX - 4.0f, BarBottom - BarHeight - 2.0f), ImVec2(BarX + 5.0f, BarBottom + 2.0f), FEEditorStyle::Text, 3.0f);

			if (bHovered && fabsf(Mouse.x - BarX) <= DistanceToBurstUnderMouse)
			{
				BurstUnderMouse = i;
				CycleStartUnderMouse = CycleStart;
				DistanceToBurstUnderMouse = fabsf(Mouse.x - BarX);
			}
		}
	}

	DrawList->PopClipRect();
	DrawList->AddRect(Min, Max, bSelected ? FEEditorStyle::Accent : FEEditorStyle::ButtonBorder, Rounding);
	if (bFolded)
		return false;

	// ***** Mouse: a click selects a burst, a drag moves it in its cycle, a double click adds a burst and a right click removes one. *****
	bool bChanged = false;
	if (BurstUnderMouse != -1 && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
	{
		SelectedBurstIndex = BurstUnderMouse;
		DraggedBurstIndex = BurstUnderMouse;
		CycleStartOfDraggedBurst = CycleStartUnderMouse;
	}

	if (bSelected && DraggedBurstIndex != -1 && DraggedBurstIndex < static_cast<int>(Bursts.size()) && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 1.0f))
	{
		Bursts[DraggedBurstIndex].Time = std::clamp(static_cast<float>(TimeUnderMouse - CycleStartOfDraggedBurst), 0.0f, LastTimeOfCycle);
		bChanged = true;
	}

	// The start delay and the time after the end of an emitter that is not looping have no cycle to add a burst to.
	const double SecondsOfEmitterUnderMouse = TimeUnderMouse - Emitter->StartDelay;
	const bool bCycleIsUnderMouse = bCyclesAreWideEnoughToShow && SecondsOfEmitterUnderMouse >= 0.0 && (Emitter->bLooping || SecondsOfEmitterUnderMouse < Emitter->Duration);
	if (bHovered && BurstUnderMouse == -1 && bCycleIsUnderMouse && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
	{
		FEParticleBurst NewBurst;
		NewBurst.Time = std::min(static_cast<float>(std::fmod(SecondsOfEmitterUnderMouse, static_cast<double>(Emitter->Duration))), LastTimeOfCycle);
		Bursts.push_back(NewBurst);
		SelectedBurstIndex = static_cast<int>(Bursts.size()) - 1;
		bChanged = true;
	}

	if (BurstUnderMouse != -1 && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
	{
		Bursts.erase(Bursts.begin() + BurstUnderMouse);
		DraggedBurstIndex = -1;
		bChanged = true;
	}
	else if (BurstUnderMouse != -1 && DraggedBurstIndex == -1)
	{
		const FEParticleBurst& Burst = Bursts[BurstUnderMouse];
		char BurstText[128];
		sprintf_s(BurstText, Burst.Time < Emitter->Duration ? "%zu particles at %.2f s" : "%zu particles at %.2f s, it never happens, its time is not inside the duration", Burst.Count, Burst.Time);
		ShowToolTipWithPadding(BurstText);
	}

	return bChanged;
}

void ParticleEffectEditorWindow::RenderEmitters(const ImVec2 Min, const float MaxHeight)
{
	FEParticleEffect* ParticleEffect = RESOURCE_MANAGER.GetParticleEffect(ParticleEffectID);
	FEParticleComponent& ParticleComponent = PreviewEntity->GetComponent<FEParticleComponent>();
	const float CardWidth = 300.0f;
	const float RowHeight = 40.0f;

	ImGui::SetCursorScreenPos(Min);
	ImGui::SetNextWindowSizeConstraints(ImVec2(CardWidth, 0.0f), ImVec2(CardWidth, MaxHeight));
	ImGui::BeginChild("##Emitters", ImVec2(CardWidth, 0.0f), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_AutoResizeY);
	const float Width = ImGui::GetContentRegionAvail().x;
	ImDrawList* DrawList = ImGui::GetWindowDrawList();

	ImVec2 RowMin = ImGui::GetCursorScreenPos();
	RenderTextAt(ImVec2(RowMin.x, RowMin.y + 2.0f), FEEditorStyle::Text, "Emitters", ImGui::GetFontSize());
	RowMin.y += 36.0f;

	for (size_t i = 0; i < ParticleEffect->GetEmitterCount(); i++)
	{
		const FEParticleEmitter* Emitter = ParticleEffect->GetEmitter(i);
		const ImVec2 RowMax = ImVec2(RowMin.x + Width, RowMin.y + RowHeight);
		ImGui::SetCursorScreenPos(RowMin);
		if (ImGui::InvisibleButton(("##Emitter" + std::to_string(i)).c_str(), ImVec2(Width, RowHeight)))
			SelectedEmitterID = Emitter->ID;

		if (Emitter->ID == SelectedEmitterID)
		{
			DrawList->AddRectFilled(RowMin, RowMax, FEEditorStyle::SelectedItem, 4.0f);
		}
		else if (ImGui::IsItemHovered())
		{
			DrawList->AddRectFilled(RowMin, RowMax, FEEditorStyle::CardHovered, 4.0f);
		}

		const size_t AliveParticleCount = ParticleComponent.GetAliveParticleCount(Emitter->ID);
		const std::string CountText = std::to_string(AliveParticleCount) + " / " + std::to_string(Emitter->MaxParticleCount);
		const float CountWidth = GetTextWidth(CountText, 14.0f);
		RenderTextAt(ImVec2(RowMin.x + 12.0f, RowMin.y + 8.0f), FEEditorStyle::Text, Emitter->Name, 18.0f, Width - 36.0f - CountWidth);
		RenderTextAt(ImVec2(RowMax.x - 12.0f - CountWidth, RowMin.y + 10.0f), FEEditorStyle::TextMuted, CountText, 14.0f);
		RenderPoolUsageBarAt(ImVec2(RowMin.x + 12.0f, RowMax.y - 8.0f), Width - 24.0f, AliveParticleCount, Emitter->MaxParticleCount);

		RowMin.y += RowHeight + 4.0f;
	}

	if (RenderButtonAt("##AddEmitter", "+ Add emitter", ImVec2(RowMin.x, RowMin.y + 4.0f), ImVec2(Width, 32.0f), SmallFontSize))
	{
		ParticleEffect->AddEmitter();
		SelectedEmitterID = ParticleEffect->GetEmitter(ParticleEffect->GetEmitterCount() - 1)->ID;
		PROJECT_MANAGER.GetCurrent()->SetModified(true);
	}

	ImGui::EndChild();
}

bool ParticleEffectEditorWindow::RenderSectionTitle(const char* Name, const float Width)
{
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6.0f);
	const ImVec2 Min = ImGui::GetCursorScreenPos();
	bool& bFolded = FoldedSections[Name];
	if (ImGui::InvisibleButton(Name, ImVec2(Width, SectionTitleHeight)))
		bFolded = !bFolded;

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	const float TextY = Min.y + (SectionTitleHeight - SmallFontSize) / 2.0f;
	DrawList->AddRectFilled(Min, ImVec2(Min.x + Width, Min.y + SectionTitleHeight), ImGui::IsItemHovered() ? FEEditorStyle::ButtonHovered : FEEditorStyle::Button, 4.0f);
	ImGui::RenderArrow(DrawList, ImVec2(Min.x + 8.0f, TextY), FEEditorStyle::TextMuted, bFolded ? ImGuiDir_Right : ImGuiDir_Down, 0.8f);
	RenderTextAt(ImVec2(Min.x + 30.0f, TextY), FEEditorStyle::Text, Name, SmallFontSize);
	return !bFolded;
}

bool ParticleEffectEditorWindow::RenderEmitterValues(FEParticleEmitter* Emitter, const float Width)
{
	const float LabelWidth = 136.0f;
	const float FieldsX = ImGui::GetCursorPosX() + LabelWidth;
	const float FieldsWidth = Width - LabelWidth;
	bool bChanged = false;

	ImGui::PushFont(nullptr, SmallFontSize);
	ImGui::PushStyleColor(ImGuiCol_FrameBg, FEEditorStyle::Background);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 6.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f, 8.0f));

	if (RenderSectionTitle("Emission", Width))
	{
		RenderValueLabel("Rate", FieldsX);
		ImGui::SetNextItemWidth(FieldsWidth);
		bChanged |= ImGui::DragFloat("##Rate", &Emitter->SpawnRate, 0.5f, 0.0f, 100000.0f, "%.1f per second", ImGuiSliderFlags_AlwaysClamp);

		RenderValueLabel("Max particles", FieldsX);
		int MaxParticleCount = static_cast<int>(Emitter->MaxParticleCount);
		ImGui::SetNextItemWidth(FieldsWidth);
		if (ImGui::DragInt("##MaxParticles", &MaxParticleCount, 5.0f, 1, 1000000, "%d", ImGuiSliderFlags_AlwaysClamp))
		{
			Emitter->MaxParticleCount = static_cast<size_t>(MaxParticleCount);
			bChanged = true;
		}

		RenderValueLabel("Start delay", FieldsX);
		ImGui::SetNextItemWidth(FieldsWidth);
		bChanged |= ImGui::DragFloat("##StartDelay", &Emitter->StartDelay, 0.01f, 0.0f, 1000.0f, "%.2f s", ImGuiSliderFlags_AlwaysClamp);

		RenderValueLabel("Duration", FieldsX);
		const float LoopingWidth = ImGui::GetFrameHeight() + 8.0f + GetTextWidth("Looping", SmallFontSize);
		ImGui::SetNextItemWidth(FieldsWidth - LoopingWidth - 10.0f);
		bChanged |= ImGui::DragFloat("##Duration", &Emitter->Duration, 0.01f, 0.05f, 1000.0f, "%.2f s", ImGuiSliderFlags_AlwaysClamp);
		ShowToolTipWithPadding("Length of one cycle. A looping emitter repeats its bursts in each cycle, an emitter that is not looping stops to emit at the end of it.");
		ImGui::SameLine(0.0f, 10.0f);
		bChanged |= ImGui::Checkbox("Looping", &Emitter->bLooping);

		RenderValueLabel("Local space", FieldsX);
		bChanged |= ImGui::Checkbox("##LocalSpace", &Emitter->bLocalSpace);
		ShowToolTipWithPadding("Particles move and turn together with their entity, like a flame on a torch. Without it they stay where they were emitted, like smoke behind a car.");

		bChanged |= RenderSelectedBurst(Emitter, FieldsX, FieldsWidth);
	}

	if (RenderSectionTitle("Shape", Width))
	{
		RenderValueLabel("Shape", FieldsX);
		const char* ShapeNames[4] = { "Point", "Sphere", "Box", "Disc" };
		int ShapeIndex = static_cast<int>(Emitter->EmissionShape);
		ImGui::SetNextItemWidth(FieldsWidth);
		if (ImGui::Combo("##Shape", &ShapeIndex, ShapeNames, 4))
		{
			Emitter->EmissionShape = static_cast<FEParticleEmissionShape>(ShapeIndex);
			bChanged = true;
		}

		if (Emitter->EmissionShape == FEParticleEmissionShape::Sphere || Emitter->EmissionShape == FEParticleEmissionShape::Disc)
		{
			RenderValueLabel("Radius", FieldsX);
			ImGui::SetNextItemWidth(FieldsWidth);
			if (ImGui::DragFloat("##ShapeRadius", &Emitter->ShapeRadius, 0.01f, 0.0f, 10000.0f, "%.2f m", ImGuiSliderFlags_AlwaysClamp))
			{
				Emitter->ShapeInnerRadius = std::min(Emitter->ShapeInnerRadius, Emitter->ShapeRadius);
				bChanged = true;
			}

			RenderValueLabel("Inner radius", FieldsX);
			ImGui::SetNextItemWidth(FieldsWidth);
			bChanged |= ImGui::DragFloat("##ShapeInnerRadius", &Emitter->ShapeInnerRadius, 0.01f, 0.0f, Emitter->ShapeRadius, "%.2f m", ImGuiSliderFlags_AlwaysClamp);
			ShowToolTipWithPadding(Emitter->EmissionShape == FEParticleEmissionShape::Disc ? "Nothing is emitted closer to the center than this. 0 is a full disc, the same value as the radius leaves only its edge." : "Nothing is emitted closer to the center than this. 0 is a full sphere, the same value as the radius leaves only its surface.");
		}
		else if (Emitter->EmissionShape == FEParticleEmissionShape::Box)
		{
			RenderValueLabel("Size", FieldsX);
			bChanged |= RenderVectorFields("ShapeBoxSize", Emitter->ShapeBoxSize, FieldsWidth, 0.01f, 0.0f);
		}

		if (Emitter->EmissionShape != FEParticleEmissionShape::Point)
		{
			RenderValueLabel("Outward", FieldsX);
			bChanged |= ImGui::Checkbox("##Outward", &Emitter->bVelocityAwayFromShapeCenter);
			ShowToolTipWithPadding(Emitter->EmissionShape == FEParticleEmissionShape::Disc ? "Particles move away from the center of the disc, the direction below only turns the disc" : "Particles move away from the center of the shape, the direction below is not used");
		}
	}

	if (RenderSectionTitle("Start values", Width))
	{
		RenderValueLabel("Lifetime", FieldsX);
		bChanged |= RenderRangeFields("Lifetime", Emitter->MinParticleLifetime, Emitter->MaxParticleLifetime, FieldsWidth, 0.01f, 0.01f, 1000.0f, "%.2f s");

		RenderValueLabel("Speed", FieldsX);
		bChanged |= RenderRangeFields("Speed", Emitter->MinStartSpeed, Emitter->MaxStartSpeed, FieldsWidth, 0.05f, -10000.0f, 10000.0f, "%.1f");

		// A disc is turned by the direction, a sphere and a box with velocity away from their center do not use it.
		const bool bShapeIsSphereOrBox = Emitter->EmissionShape == FEParticleEmissionShape::Sphere || Emitter->EmissionShape == FEParticleEmissionShape::Box;
		ImGui::BeginDisabled(bShapeIsSphereOrBox && Emitter->bVelocityAwayFromShapeCenter);
		RenderValueLabel("Direction", FieldsX);
		bChanged |= RenderVectorFields("Direction", Emitter->StartDirection, FieldsWidth, 0.01f);
		ImGui::EndDisabled();

		RenderValueLabel("Spread", FieldsX);
		ImGui::SetNextItemWidth(FieldsWidth);
		bChanged |= ImGui::DragFloat("##Spread", &Emitter->SpreadAngle, 0.5f, 0.0f, 180.0f, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);

		RenderValueLabel("Size", FieldsX);
		bChanged |= RenderRangeFields("Size", Emitter->MinStartSize, Emitter->MaxStartSize, FieldsWidth, 0.005f, 0.0f, 1000.0f, "%.2f m");

		// Stretched particles are turned along their velocity.
		ImGui::BeginDisabled(Emitter->StretchBySpeed > 0.0f);
		RenderValueLabel("Rotation", FieldsX);
		bChanged |= RenderRangeFields("Rotation", Emitter->MinStartRotation, Emitter->MaxStartRotation, FieldsWidth, 1.0f, -360.0f, 360.0f, "%.0f deg");

		RenderValueLabel("Spin", FieldsX);
		bChanged |= RenderRangeFields("Spin", Emitter->MinRotationSpeed, Emitter->MaxRotationSpeed, FieldsWidth, 1.0f, -3600.0f, 3600.0f, "%.0f deg/s");
		ImGui::EndDisabled();

		RenderValueLabel("Color", FieldsX);
		bChanged |= RenderColorRangeFields("Color", Emitter->RandomStartColorFrom, Emitter->RandomStartColorTo, FieldsWidth);
	}

	if (RenderSectionTitle("Forces", Width))
	{
		RenderValueLabel("Acceleration", FieldsX);
		bChanged |= RenderVectorFields("Acceleration", Emitter->Acceleration, FieldsWidth, 0.05f);

		RenderValueLabel("Drag", FieldsX);
		ImGui::SetNextItemWidth(FieldsWidth);
		bChanged |= ImGui::DragFloat("##Drag", &Emitter->Drag, 0.01f, 0.0f, 100.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
		ShowToolTipWithPadding("Slows particles down like air does. With a drag of 1 a particle keeps 37% of its speed after one second, with 5 less than 1%.");
		if (Emitter->Drag == 0.0f)
			RenderOffTextInLastField();

		RenderValueLabel("Noise", FieldsX);
		ImGui::SetNextItemWidth(FieldsWidth);
		bChanged |= ImGui::DragFloat("##NoiseStrength", &Emitter->NoiseStrength, 0.02f, 0.0f, 1000.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
		ShowToolTipWithPadding("Random acceleration of the particles, its type decides how they move. Use it together with drag, without drag particles become faster and faster.");
		if (Emitter->NoiseStrength == 0.0f)
		{
			RenderOffTextInLastField();
		}
		else
		{
			RenderValueLabel("Noise type", FieldsX);
			ImGui::SetNextItemWidth(FieldsWidth);
			bChanged |= RenderNoiseTypeList(Emitter->NoiseType);

			const bool bJitter = Emitter->NoiseType == FEParticleNoiseType::Jitter;
			if (!bJitter)
			{
				RenderValueLabel("Octaves", FieldsX);
				ImGui::SetNextItemWidth(FieldsWidth);
				bChanged |= ImGui::DragInt("##NoiseOctaves", &Emitter->NoiseOctaves, 0.05f, 1, 4, "%d", ImGuiSliderFlags_AlwaysClamp);
				ShowToolTipWithPadding("Each next octave adds swirls of half the size with the same strength, so the movement becomes rougher. Two octaves take two times more time to calculate.");
			}

			RenderValueLabel("Frequency", FieldsX);
			ImGui::SetNextItemWidth(FieldsWidth);
			bChanged |= ImGui::DragFloat("##NoiseFrequency", &Emitter->NoiseFrequency, 0.01f, 0.0f, 100.0f, bJitter ? "%.2f per second" : "%.2f per meter", ImGuiSliderFlags_AlwaysClamp);
			ShowToolTipWithPadding(bJitter ? "How many times per second a particle changes its direction. Fast shaking needs a much bigger noise strength to be visible."
										   : "How many times the noise changes its direction in one meter. A small value moves neighbours together in wide waves, with a big one each particle goes its own way.");

			if (!bJitter)
			{
				RenderValueLabel("Scroll speed", FieldsX);
				ImGui::SetNextItemWidth(FieldsWidth);
				bChanged |= ImGui::DragFloat("##NoiseScrollSpeed", &Emitter->NoiseScrollSpeed, 0.01f, 0.0f, 100.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
				ShowToolTipWithPadding("How fast the noise changes with time. With 0 particles that start at the same place always follow the same path.");
			}
		}
	}

	if (RenderSectionTitle("Over lifetime", Width))
		bChanged |= RenderOverLifetimeValues(Emitter, FieldsX, FieldsWidth);

	if (RenderSectionTitle("Rendering", Width))
		bChanged |= RenderRenderingValues(Emitter, FieldsX, FieldsWidth);

	ImGui::PopStyleVar(2);
	ImGui::PopStyleColor();
	ImGui::PopFont();
	return bChanged;
}

bool ParticleEffectEditorWindow::RenderSelectedBurst(FEParticleEmitter* Emitter, const float FieldsX, const float FieldsWidth)
{
	std::vector<FEParticleBurst>& Bursts = Emitter->Bursts;
	bool bChanged = false;

	if (!Bursts.empty())
	{
		SelectedBurstIndex = std::clamp(SelectedBurstIndex, 0, static_cast<int>(Bursts.size()) - 1);
		FEParticleBurst& Burst = Bursts[SelectedBurstIndex];
		const float FieldHeight = ImGui::GetFrameHeight();
		const float FieldWidth = floorf((FieldsWidth - FieldHeight - 12.0f) / 2.0f);
		RenderValueLabel("Selected burst", FieldsX);

		const bool bInsideDuration = Burst.Time >= 0.0f && Burst.Time < Emitter->Duration;
		ImGui::PushStyleColor(ImGuiCol_Text, bInsideDuration ? FEEditorStyle::Text : FEEditorStyle::Warning);
		ImGui::SetNextItemWidth(FieldWidth);
		bChanged |= ImGui::DragFloat("##BurstTime", &Burst.Time, 0.01f, 0.0f, 1000.0f, "at %.2f s", ImGuiSliderFlags_AlwaysClamp);
		ImGui::PopStyleColor();
		if (!bInsideDuration)
			ShowToolTipWithPadding("This burst never happens, its time is not inside the duration of the emitter");

		ImGui::SameLine(0.0f, 6.0f);
		int Count = static_cast<int>(Burst.Count);
		ImGui::SetNextItemWidth(FieldWidth);
		if (ImGui::DragInt("##BurstCount", &Count, 1.0f, 0, 1000000, "%d", ImGuiSliderFlags_AlwaysClamp))
		{
			Burst.Count = static_cast<size_t>(Count);
			bChanged = true;
		}
		ShowToolTipWithPadding("Number of particles of the burst");

		ImGui::SameLine(0.0f, 6.0f);
		const bool bRemove = RenderTrashButtonAt("##RemoveBurst", ImGui::GetCursorScreenPos(), FieldHeight);
		ShowToolTipWithPadding("Remove burst");
		if (bRemove)
		{
			Bursts.erase(Bursts.begin() + SelectedBurstIndex);
			DraggedBurstIndex = -1;
			bChanged = true;
		}
	}

	ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 8.0f);
	ImGui::PushFont(nullptr, TinyFontSize);
	ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextDisabled), Bursts.empty() ? "No bursts. Double click on the lane adds one." : "Double click on the lane adds, right click removes.");
	ImGui::PopFont();
	return bChanged;
}

bool ParticleEffectEditorWindow::BeginOverLifetimeEditorPopup(const char* ID, const char* Title, const float PreviewY)
{
	// Popup is next to its preview, but not lower than the settings.
	const ImVec2 SettingsMin = ImGui::GetWindowPos();
	const float LowestY = std::max(SettingsMin.y, SettingsMin.y + ImGui::GetWindowSize().y - HeightOfOverLifetimeEditorPopup);
	ImGui::SetNextWindowPos(ImVec2(SettingsMin.x - 12.0f, std::clamp(PreviewY - 80.0f, SettingsMin.y, LowestY)), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
	if (!ImGui::BeginPopup(ID))
		return false;

	HeightOfOverLifetimeEditorPopup = ImGui::GetWindowSize().y;
	ImGui::PushFont(nullptr, 20.0f);
	ImGui::TextUnformatted(Title);
	ImGui::PopFont();
	return true;
}

bool ParticleEffectEditorWindow::RenderOverLifetimeValues(FEParticleEmitter* Emitter, const float FieldsX, const float FieldsWidth)
{
	const ImVec2 ColorPreviewSize = ImVec2(FieldsWidth, 28.0f);
	const ImVec2 SizePreviewSize = ImVec2(FieldsWidth, 40.0f);
	const float EditorWidth = 640.0f;
	const char* EditorHint = "Double click adds a key, right click removes it.";
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	bool bChanged = false;

	// Each value is shown as a small picture, a click on it opens the editor in a popup.
	// Color and size over lifetime are multipliers of the start color and the start size, so the results are shown too.
	RenderValueLabel("Color", FieldsX);
	const ImVec2 ColorPreviewMin = ImGui::GetCursorScreenPos();
	if (ImGui::InvisibleButton("##ColorOverLifetime", ColorPreviewSize))
		ImGui::OpenPopup("##ColorOverLifetimeEditor");
	const bool bColorPreviewIsActive = ImGui::IsItemHovered() || ImGui::IsPopupOpen("##ColorOverLifetimeEditor");
	GradientEditorWidget::RenderPreview(Emitter->ColorOverLifetime, ColorPreviewMin, ColorPreviewSize, Emitter->RandomStartColorFrom, Emitter->RandomStartColorTo);
	DrawList->AddRect(ColorPreviewMin, ImVec2(ColorPreviewMin.x + ColorPreviewSize.x, ColorPreviewMin.y + ColorPreviewSize.y), bColorPreviewIsActive ? FEEditorStyle::Accent : FEEditorStyle::ButtonBorder, 3.0f);

	RenderValueLabel("Size", FieldsX);
	const ImVec2 SizePreviewMin = ImGui::GetCursorScreenPos();
	if (ImGui::InvisibleButton("##SizeOverLifetime", SizePreviewSize))
		ImGui::OpenPopup("##SizeOverLifetimeEditor");
	const bool bSizePreviewIsActive = ImGui::IsItemHovered() || ImGui::IsPopupOpen("##SizeOverLifetimeEditor");
	CurveEditorWidget::RenderPreview(Emitter->SizeOverLifetime, SizePreviewMin, SizePreviewSize);
	DrawList->AddRect(SizePreviewMin, ImVec2(SizePreviewMin.x + SizePreviewSize.x, SizePreviewMin.y + SizePreviewSize.y), bSizePreviewIsActive ? FEEditorStyle::Accent : FEEditorStyle::ButtonBorder, 3.0f);

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 16.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 8.0f);
	if (BeginOverLifetimeEditorPopup("##ColorOverLifetimeEditor", "Color over lifetime", ColorPreviewMin.y))
	{
		bChanged |= ColorOverLifetimeEditor.Render("##Gradient", Emitter->ColorOverLifetime, EditorWidth, "birth", "death", &Emitter->RandomStartColorFrom, &Emitter->RandomStartColorTo);
		bChanged |= ColorOverLifetimeEditor.RenderSelectedKeyFields(Emitter->ColorOverLifetime);
		ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextMuted), Emitter->RandomStartColorFrom == Emitter->RandomStartColorTo ? "Result is the gradient multiplied by the start color." : "Result is the gradient multiplied by both start colors.");
		ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextDisabled), "%s", EditorHint);
		ImGui::EndPopup();
	}

	if (BeginOverLifetimeEditorPopup("##SizeOverLifetimeEditor", "Size over lifetime", SizePreviewMin.y))
	{
		const std::string StartSizeText = GetSizeRangeText(Emitter->MinStartSize, Emitter->MaxStartSize);
		const char* ValueLineFormat = Emitter->MinStartSize == Emitter->MaxStartSize ? "%g = %.2f m" : "%g = up to %.2f m";
		bChanged |= SizeOverLifetimeEditor.Render("##Curve", Emitter->SizeOverLifetime, EditorWidth, 170.0f, "birth", "death", ValueLineFormat, Emitter->MaxStartSize);
		bChanged |= SizeOverLifetimeEditor.RenderSelectedKeyFields(Emitter->SizeOverLifetime, "Multiplier");
		if (SizeOverLifetimeEditor.GetSelectedKeyIndex() != -1)
		{
			const float Multiplier = Emitter->SizeOverLifetime.GetKey(SizeOverLifetimeEditor.GetSelectedKeyIndex()).Value;
			ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextMuted), "Size at this key: %.2f x start size %s = %s", Multiplier, StartSizeText.c_str(), GetSizeRangeText(Multiplier * Emitter->MinStartSize, Multiplier * Emitter->MaxStartSize).c_str());
		}
		else
		{
			ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextMuted), "Start size %s is multiplied by the curve.", StartSizeText.c_str());
		}

		ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextDisabled), "%s", EditorHint);
		ImGui::EndPopup();
	}

	ImGui::PopStyleVar(3);
	return bChanged;
}

bool ParticleEffectEditorWindow::RenderRenderingValues(FEParticleEmitter* Emitter, const float FieldsX, const float FieldsWidth)
{
	const float TextureSlotSize = 104.0f;
	const ImVec2 ButtonSize = ImVec2(96.0f, 30.0f);
	const float RightX = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
	FETexture* Texture = RESOURCE_MANAGER.GetTexture(Emitter->TextureID);
	bool bChanged = false;

	const ImVec2 SlotMin = ImVec2(ImGui::GetCursorScreenPos().x + 8.0f, ImGui::GetCursorScreenPos().y + 2.0f);
	ImGui::SetCursorScreenPos(SlotMin);
	bool bChangeTexture = ImGui::InvisibleButton("##TextureSlot", ImVec2(TextureSlotSize, TextureSlotSize));
	TextureTarget->StickToItem();
	RenderTextureOfParticlesAt(Texture, SlotMin, TextureSlotSize, ImGui::IsItemHovered() ? FEEditorStyle::Accent : FEEditorStyle::ButtonBorder);

	const float TextX = SlotMin.x + TextureSlotSize + 14.0f;
	const int CellCount = Emitter->FlipbookColumns * Emitter->FlipbookRows;
	std::string TextureFacts = Texture != nullptr ? std::to_string(Texture->GetWidth()) + " x " + std::to_string(Texture->GetHeight()) : "Particles are soft round dots";
	if (Texture != nullptr && CellCount > 1)
		TextureFacts += ", " + std::to_string(Emitter->GetFlipbookFrameCount()) + " frames";

	RenderTextAt(ImVec2(TextX, SlotMin.y + 2.0f), FEEditorStyle::TextMuted, "Texture", SmallFontSize);
	RenderTextAt(ImVec2(TextX, SlotMin.y + 24.0f), Texture != nullptr ? FEEditorStyle::Text : FEEditorStyle::TextDisabled, Texture != nullptr ? Texture->GetName() : "None", SmallFontSize, RightX - TextX);
	RenderTextAt(ImVec2(TextX, SlotMin.y + 46.0f), FEEditorStyle::TextDisabled, TextureFacts, TinyFontSize, RightX - TextX);

	const float ButtonY = SlotMin.y + TextureSlotSize - ButtonSize.y;
	bChangeTexture |= RenderButtonAt("##ChangeTexture", "Change...", ImVec2(TextX, ButtonY), ButtonSize, SmallFontSize);
	if (bChangeTexture)
	{
		ParticleEffectIDOfTextureSelection = ParticleEffectID;
		EmitterIDOfTextureSelection = Emitter->ID;
		SELECT_FEOBJECT_POPUP.Show(FE_TEXTURE, ChangeTextureCallback, Texture, GetTexturesForParticles());
	}

	if (Texture != nullptr && RenderButtonAt("##RemoveTexture", "Remove", ImVec2(TextX + ButtonSize.x + 6.0f, ButtonY), ButtonSize, SmallFontSize))
	{
		Emitter->TextureID = FEUUID();
		bChanged = true;
	}

	ImGui::SetCursorScreenPos(ImVec2(SlotMin.x - 8.0f, SlotMin.y + TextureSlotSize + 10.0f));
	ImGui::BeginDisabled(Texture == nullptr);
	RenderValueLabel("Flipbook", FieldsX);
	if (RenderFlipbookGridFields(Emitter->FlipbookColumns, Emitter->FlipbookRows, FieldsWidth))
	{
		Emitter->FlipbookEmptyCellCount = 0;
		bChanged = true;
	}
	ShowToolTipWithPadding("Columns and rows of animation frames in the texture. Frames go row by row from the left top corner, 1 x 1 is a texture without frames.");
	if (CellCount > 1)
	{
		RenderValueLabel("Frame count", FieldsX);
		int FrameCount = Emitter->GetFlipbookFrameCount();
		ImGui::SetNextItemWidth(FieldsWidth);
		if (ImGui::DragInt("##FlipbookFrameCount", &FrameCount, 0.1f, 1, CellCount, "%d", ImGuiSliderFlags_AlwaysClamp))
		{
			Emitter->FlipbookEmptyCellCount = CellCount - FrameCount;
			bChanged = true;
		}
		ShowToolTipWithPadding("Make it smaller if the last cells of the texture are empty.");

		RenderValueLabel("Flipbook mode", FieldsX);
		const char* FlipbookModeNames[3] = { "Play over lifetime", "One random frame", "Loop" };
		int FlipbookModeIndex = static_cast<int>(Emitter->FlipbookMode);
		ImGui::SetNextItemWidth(FieldsWidth);
		if (ImGui::Combo("##FlipbookMode", &FlipbookModeIndex, FlipbookModeNames, 3))
		{
			Emitter->FlipbookMode = static_cast<FEParticleFlipbookMode>(FlipbookModeIndex);
			bChanged = true;
		}

		if (Emitter->FlipbookMode == FEParticleFlipbookMode::Loop)
		{
			RenderValueLabel("Frame rate", FieldsX);
			ImGui::SetNextItemWidth(FieldsWidth);
			bChanged |= ImGui::DragFloat("##FlipbookFramesPerSecond", &Emitter->FlipbookFramesPerSecond, 0.1f, 0.0f, 240.0f, "%.1f per second", ImGuiSliderFlags_AlwaysClamp);
		}

		if (Emitter->FlipbookMode != FEParticleFlipbookMode::RandomFrame)
		{
			RenderValueLabel("Blend frames", FieldsX);
			bChanged |= ImGui::Checkbox("##BlendFlipbookFrames", &Emitter->bBlendFlipbookFrames);
			ShowToolTipWithPadding("Mixes each frame with the next one, so a flipbook with few frames plays smoothly.");
		}
	}
	ImGui::EndDisabled();

	RenderValueLabel("Blend mode", FieldsX);
	ImGui::SetNextItemWidth(FieldsWidth);
	bChanged |= RenderBlendModeList(Emitter->BlendMode);

	RenderValueLabel("Fade distance", FieldsX);
	ImGui::SetNextItemWidth(FieldsWidth);
	bChanged |= ImGui::DragFloat("##FadeDistanceToSceneGeometry", &Emitter->FadeDistanceToSceneGeometry, 0.01f, 0.0f, 1000.0f, "%.2f m", ImGuiSliderFlags_AlwaysClamp);
	ShowToolTipWithPadding("Particles fade out over this distance in front of scene geometry, so there is no hard line where they go into a surface. This view has no geometry, the fade is seen in a scene.");
	if (Emitter->FadeDistanceToSceneGeometry == 0.0f)
		RenderOffTextInLastField();

	RenderValueLabel("Camera fade", FieldsX);
	ImGui::SetNextItemWidth(FieldsWidth);
	bChanged |= ImGui::DragFloat("##FadeDistanceToCamera", &Emitter->FadeDistanceToCamera, 0.01f, 0.0f, 1000.0f, "%.2f m", ImGuiSliderFlags_AlwaysClamp);
	ShowToolTipWithPadding("Particles that are closer to the camera than this distance fade out. Without it a camera that flies through smoke is covered by single particles, and each of them disappears at once.");
	if (Emitter->FadeDistanceToCamera == 0.0f)
		RenderOffTextInLastField();

	RenderValueLabel("Stretch", FieldsX);
	ImGui::SetNextItemWidth(FieldsWidth);
	bChanged |= ImGui::DragFloat("##StretchBySpeed", &Emitter->StretchBySpeed, 0.001f, 0.0f, 10.0f, "%.3f s", ImGuiSliderFlags_AlwaysClamp);
	ShowToolTipWithPadding("Particles are drawn as streaks along their direction of movement, longer by the distance they fly in this time. Good for sparks and rain. Rotation and spin are not used then.");
	if (Emitter->StretchBySpeed == 0.0f)
		RenderOffTextInLastField();

	// Stretched particles always face the camera.
	ImGui::BeginDisabled(Emitter->StretchBySpeed > 0.0f);
	RenderValueLabel("Face camera", FieldsX);
	bChanged |= ImGui::Checkbox("##FaceCamera", &Emitter->bFaceCamera);
	ShowToolTipWithPadding("Pictures of particles turn to the camera, good for smoke, fire and sparks. Without it they keep one direction, like a portal in a doorway or a ring on the floor.");
	if (!Emitter->bFaceCamera)
	{
		RenderValueLabel("Facing", FieldsX);
		ImGui::BeginGroup();
		bChanged |= RenderVectorFields("FacingDirection", Emitter->FacingDirection, FieldsWidth, 0.01f);
		ImGui::EndGroup();
		ShowToolTipWithPadding("Direction in which the pictures look, relative to the entity. With 0, 0, 1 they stand upright, with 0, 1, 0 they lie on the floor.");
	}
	ImGui::EndDisabled();

	return bChanged;
}

bool ParticleEffectEditorWindow::SetTextureOfEmitter(const FEUUID& ParticleEffectID, const FEUUID& EmitterID, const FEObject* Texture)
{
	FEParticleEffect* ParticleEffect = RESOURCE_MANAGER.GetParticleEffect(ParticleEffectID);
	FEParticleEmitter* Emitter = ParticleEffect == nullptr ? nullptr : ParticleEffect->GetEmitterByID(EmitterID);
	if (Emitter == nullptr || Texture == nullptr || Texture->GetType() != FE_TEXTURE)
		return false;

	if (static_cast<const FETexture*>(Texture)->GetType() != FE_TEXTURE_TYPE::FE_TEXTURE_2D)
		return false;

	// "No texture" of the texture list removes the texture.
	Emitter->TextureID = Texture == RESOURCE_MANAGER.NoTexture ? FEUUID() : Texture->GetID();
	PROJECT_MANAGER.GetCurrent()->SetModified(true);
	return true;
}

void ParticleEffectEditorWindow::ChangeTextureCallback(const std::vector<FEObject*> SelectionsResult)
{
	if (SelectionsResult.size() == 1)
		SetTextureOfEmitter(ParticleEffectIDOfTextureSelection, EmitterIDOfTextureSelection, SelectionsResult[0]);
}

bool ParticleEffectEditorWindow::DragAndDropTextureCallback(FEObject* Object, void** Window)
{
	const ParticleEffectEditorWindow* WindowOfTarget = reinterpret_cast<ParticleEffectEditorWindow*>(Window);
	return SetTextureOfEmitter(WindowOfTarget->ParticleEffectID, WindowOfTarget->SelectedEmitterID, Object);
}

void ParticleEffectEditorWindow::RenderSettings(const ImVec2 RightTopCorner, const float MaxHeight)
{
	FEParticleEffect* ParticleEffect = RESOURCE_MANAGER.GetParticleEffect(ParticleEffectID);
	FEParticleEmitter* Emitter = ParticleEffect->GetEmitterByID(SelectedEmitterID);
	if (Emitter == nullptr)
		return;

	const float CardWidth = 430.0f;
	ImGui::SetCursorScreenPos(ImVec2(RightTopCorner.x - CardWidth, RightTopCorner.y));
	ImGui::SetNextWindowSizeConstraints(ImVec2(CardWidth, 0.0f), ImVec2(CardWidth, MaxHeight));
	ImGui::BeginChild("##Settings", ImVec2(CardWidth, 0.0f), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_AutoResizeY);
	const float Width = ImGui::GetContentRegionAvail().x;

	// A click on the header folds the settings.
	const ImVec2 HeaderMin = ImGui::GetCursorScreenPos();
	if (ImGui::InvisibleButton("##FoldSettings", ImVec2(Width, 30.0f)))
		bSettingsFolded = !bSettingsFolded;

	RenderTextAt(ImVec2(HeaderMin.x, HeaderMin.y + 4.0f), FEEditorStyle::Text, "Settings", ImGui::GetFontSize());
	const float NameX = HeaderMin.x + GetTextWidth("Settings  ", ImGui::GetFontSize());
	RenderTextAt(ImVec2(NameX, HeaderMin.y + 7.0f), FEEditorStyle::TextMuted, Emitter->Name, SmallFontSize, HeaderMin.x + Width - 34.0f - NameX);
	ImGui::RenderArrow(ImGui::GetWindowDrawList(), ImVec2(HeaderMin.x + Width - 22.0f, HeaderMin.y + 5.0f), FEEditorStyle::Text, bSettingsFolded ? ImGuiDir_Down : ImGuiDir_Up);

	if (!bSettingsFolded)
	{
		const ImVec2 NameMin = ImVec2(HeaderMin.x, HeaderMin.y + 42.0f);
		ImGui::SetCursorScreenPos(NameMin);
		ImGui::PushStyleColor(ImGuiCol_FrameBg, FEEditorStyle::Background);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 6.0f));
		ImGui::SetNextItemWidth(Width - ImGui::GetFrameHeight() - 8.0f);
		bool bChanged = ImGui::InputText("##EmitterName", &Emitter->Name);
		const float NameHeight = ImGui::GetFrameHeight();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();

		const bool bRemove = RenderTrashButtonAt("##RemoveEmitter", ImVec2(NameMin.x + Width - NameHeight, NameMin.y), NameHeight);
		ShowToolTipWithPadding("Remove emitter");

		ImGui::SetCursorScreenPos(ImVec2(NameMin.x, NameMin.y + NameHeight + 4.0f));
		bChanged |= RenderEmitterValues(Emitter, Width);
		if (bRemove)
			RemoveSelectedEmitter();

		if (bChanged || bRemove)
			PROJECT_MANAGER.GetCurrent()->SetModified(true);
	}

	ImGui::EndChild();
}

void ParticleEffectEditorWindow::RemoveSelectedEmitter()
{
	FEParticleEffect* ParticleEffect = RESOURCE_MANAGER.GetParticleEffect(ParticleEffectID);
	for (size_t i = 0; i < ParticleEffect->GetEmitterCount(); i++)
	{
		if (ParticleEffect->GetEmitter(i)->ID != SelectedEmitterID)
			continue;

		ParticleEffect->RemoveEmitter(i);
		// Emitter that took the place of the removed one becomes the selected one, after the last emitter it is the new last one.
		const size_t EmitterCount = ParticleEffect->GetEmitterCount();
		SelectedEmitterID = EmitterCount == 0 ? FEUUID() : ParticleEffect->GetEmitter(std::min(i, EmitterCount - 1))->ID;
		return;
	}
}

void ParticleEffectEditorWindow::Render()
{
	FEParticleEffect* ParticleEffect = RESOURCE_MANAGER.GetParticleEffect(ParticleEffectID);
	if (ParticleEffect == nullptr)
	{
		// Particle effect was deleted, window is deleted as if user closed it.
		bUserRequestedClose = true;
		return;
	}

	FEAssetViewWindow::Render();

	if (!IsVisible())
		return;

	PreviewEntity->GetComponent<FEParticleComponent>().SetPlaybackSpeed(bPaused ? 0.0f : PlaybackSpeed);
	ReplayFinishedEffect();
	// At the start, and when the selected emitter was removed by other code, the first emitter is selected.
	if (ParticleEffect->GetEmitterByID(SelectedEmitterID) == nullptr && ParticleEffect->GetEmitterCount() > 0)
		SelectedEmitterID = ParticleEffect->GetEmitter(0)->ID;

	const ImRect View = GetWindow()->ContentRegionRect;
	const float PlaybackStripHeight = GetPlaybackStripHeight(View.GetHeight());
	RenderPlaybackStrip(View, PlaybackStripHeight);
	RenderAxisIndicatorAndGridButton(ImVec2(View.Min.x, View.Max.y - OverlayMargin - PlaybackStripHeight));

	// Emitters and settings are cards over the top corners of the view, they end above the playback strip.
	const float MaxCardHeight = View.GetHeight() - OverlayMargin * 2.0f - PlaybackStripHeight - 10.0f;
	ImGui::PushStyleColor(ImGuiCol_ChildBg, OverlayColor);
	ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));
	RenderEmitters(ImVec2(View.Min.x + OverlayMargin, View.Min.y + OverlayMargin), MaxCardHeight);
	RenderSettings(ImVec2(View.Max.x - OverlayMargin, View.Min.y + OverlayMargin), MaxCardHeight);
	ImGui::PopStyleVar(2);
	ImGui::PopStyleColor();

	FEEditorSceneWindow::OnRenderEnd();
}