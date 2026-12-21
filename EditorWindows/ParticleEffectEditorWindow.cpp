#include "ParticleEffectEditorWindow.h"
#include "../FEEditor.h"

static const ImU32 OverlayColor = IM_COL32(0x16, 0x18, 0x1C, 235);
static const float OverlayMargin = 14.0f;
static const float PlaybackStripHeight = 54.0f;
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
	const float ListWidth = 470.0f;
	const ImVec2 RowSize = ImVec2(ListWidth - 16.0f, 78.0f);
	const ImVec2 PictureSize = ImVec2(124.0f, 70.0f);
	const BlendModeOfParticles& SelectedBlendMode = GetBlendModeOfParticles(BlendMode);
	const FEBlendMode PreviousBlendMode = BlendMode;
	const ImVec2 FieldMin = ImGui::GetCursorScreenPos();
	const float FieldHeight = ImGui::GetFrameHeight();

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 8.0f));
	ImGui::SetNextWindowSizeConstraints(ImVec2(ListWidth, 0.0f), ImVec2(ListWidth, FLT_MAX));
	if (ImGui::BeginCombo("##BlendMode", "", ImGuiComboFlags_HeightLargest))
	{
		ImDrawList* DrawList = ImGui::GetWindowDrawList();
		for (const BlendModeOfParticles& CurrentBlendMode : BlendModesOfParticles)
		{
			const ImVec2 Min = ImGui::GetCursorScreenPos();
			ImGui::PushID(CurrentBlendMode.Name);
			if (ImGui::Selectable("##BlendMode", &CurrentBlendMode == &SelectedBlendMode, 0, RowSize))
				BlendMode = CurrentBlendMode.Mode;
			ImGui::PopID();

			const ImVec2 PictureMin = ImVec2(Min.x + 4.0f, Min.y + 4.0f);
			DrawList->AddImageRounded(GetBlendModePicture(CurrentBlendMode.Mode)->GetTextureID(), PictureMin, ImVec2(PictureMin.x + PictureSize.x, PictureMin.y + PictureSize.y), ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), IM_COL32_WHITE, 3.0f);
			const float TextX = PictureMin.x + PictureSize.x + 12.0f;
			RenderTextAt(ImVec2(TextX, Min.y + 5.0f), FEEditorStyle::Text, CurrentBlendMode.Name, SmallFontSize);
			RenderTextAt(ImVec2(TextX, Min.y + 27.0f), FEEditorStyle::TextMuted, CurrentBlendMode.Effect, TinyFontSize);
			RenderTextAt(ImVec2(TextX, Min.y + 43.0f), FEEditorStyle::TextDisabled, CurrentBlendMode.Use, TinyFontSize);
			RenderTextAt(ImVec2(TextX, Min.y + 59.0f), FEEditorStyle::Accent, CurrentBlendMode.Formula, TinyFontSize);
		}

		ImGui::EndCombo();
	}

	ImGui::PopStyleVar();

	const float PictureHeight = FieldHeight - 6.0f;
	const float PictureWidth = floorf(PictureHeight * PictureSize.x / PictureSize.y);
	const ImVec2 PictureMin = ImVec2(FieldMin.x + 3.0f, FieldMin.y + 3.0f);
	ImGui::GetWindowDrawList()->AddImageRounded(GetBlendModePicture(SelectedBlendMode.Mode)->GetTextureID(), PictureMin, ImVec2(PictureMin.x + PictureWidth, PictureMin.y + PictureHeight), ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), IM_COL32_WHITE, 2.0f);
	RenderTextAt(ImVec2(PictureMin.x + PictureWidth + 8.0f, FieldMin.y + (FieldHeight - SmallFontSize) / 2.0f), FEEditorStyle::Text, SelectedBlendMode.Name, SmallFontSize);
	return BlendMode != PreviousBlendMode;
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

void ParticleEffectEditorWindow::RenderPlaybackStrip(const ImRect View)
{
	FEParticleEffect* ParticleEffect = RESOURCE_MANAGER.GetParticleEffect(ParticleEffectID);
	FEParticleComponent& ParticleComponent = PreviewEntity->GetComponent<FEParticleComponent>();

	const ImVec2 Max = ImVec2(View.Max.x - OverlayMargin, View.Max.y - OverlayMargin);
	const ImVec2 Min = ImVec2(View.Min.x + OverlayMargin, Max.y - PlaybackStripHeight);
	ImGui::GetWindowDrawList()->AddRectFilled(Min, Max, OverlayColor, 8.0f);

	const float ButtonY = Min.y + 10.0f;
	if (RenderButtonAt("##Restart", "Restart", ImVec2(Min.x + 10.0f, ButtonY), ImVec2(84.0f, 34.0f), SmallFontSize))
		ParticleComponent.Restart();

	if (RenderButtonAt("##Pause", bPaused ? "Play" : "Pause", ImVec2(Min.x + 102.0f, ButtonY), ImVec2(72.0f, 34.0f), SmallFontSize, bPaused))
		bPaused = !bPaused;

	const float Speeds[4] = { 0.25f, 0.5f, 1.0f, 2.0f };
	const char* SpeedNames[4] = { "0.25x", "0.5x", "1x", "2x" };
	const ImDrawFlags SpeedCorners[4] = { ImDrawFlags_RoundCornersLeft, ImDrawFlags_RoundCornersNone, ImDrawFlags_RoundCornersNone, ImDrawFlags_RoundCornersRight };
	ImGui::PushFont(nullptr, SmallFontSize);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 9.0f));
	ImGui::SetCursorScreenPos(ImVec2(Min.x + 188.0f, ButtonY));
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

	size_t AliveParticleCount = 0;
	for (size_t i = 0; i < ParticleEffect->GetEmitterCount(); i++)
		AliveParticleCount += ParticleComponent.GetAliveParticleCount(ParticleEffect->GetEmitter(i)->ID);

	char TimeText[32] = {};
	sprintf_s(TimeText, "%.1f s", ParticleComponent.GetPlaybackTime());
	const std::string CountText = GetNumberWithSeparators(AliveParticleCount);
	const float TimeX = Max.x - 14.0f - GetTextWidth("Time 0000.0 s", SmallFontSize);
	const float CountX = TimeX - 26.0f - GetTextWidth("Particles " + CountText, SmallFontSize);
	// Numbers are not shown in a window that is too narrow for them.
	if (CountX < ControlsMaxX + 16.0f)
		return;

	const float TextY = Min.y + (PlaybackStripHeight - SmallFontSize) / 2.0f;
	RenderTextAt(ImVec2(CountX, TextY), FEEditorStyle::TextMuted, "Particles", SmallFontSize);
	RenderTextAt(ImVec2(CountX + GetTextWidth("Particles ", SmallFontSize), TextY), FEEditorStyle::Text, CountText, SmallFontSize);
	RenderTextAt(ImVec2(TimeX, TextY), FEEditorStyle::TextMuted, "Time", SmallFontSize);
	RenderTextAt(ImVec2(TimeX + GetTextWidth("Time ", SmallFontSize), TextY), FEEditorStyle::Text, TimeText, SmallFontSize);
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
			bChanged |= ImGui::DragFloat("##ShapeRadius", &Emitter->ShapeRadius, 0.01f, 0.0f, 10000.0f, "%.2f m", ImGuiSliderFlags_AlwaysClamp);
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
		bChanged |= RenderRangeFields("Speed", Emitter->MinStartSpeed, Emitter->MaxStartSpeed, FieldsWidth, 0.05f, 0.0f, 10000.0f, "%.1f");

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
		ImGui::SetNextItemWidth(FieldsWidth);
		bChanged |= ImGui::DragFloat("##Size", &Emitter->StartSize, 0.005f, 0.0f, 1000.0f, "%.2f m", ImGuiSliderFlags_AlwaysClamp);

		RenderValueLabel("Color", FieldsX);
		ImGui::SetNextItemWidth(FieldsWidth);
		bChanged |= ImGui::ColorEdit4("##Color", &Emitter->StartColor.x, ImGuiColorEditFlags_DisplayHex);
	}

	if (RenderSectionTitle("Forces", Width))
	{
		RenderValueLabel("Acceleration", FieldsX);
		bChanged |= RenderVectorFields("Acceleration", Emitter->Acceleration, FieldsWidth, 0.05f);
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
	GradientEditorWidget::RenderPreview(Emitter->ColorOverLifetime, ColorPreviewMin, ColorPreviewSize, Emitter->StartColor);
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
		bChanged |= ColorOverLifetimeEditor.Render("##Gradient", Emitter->ColorOverLifetime, EditorWidth, "birth", "death", &Emitter->StartColor);
		bChanged |= ColorOverLifetimeEditor.RenderSelectedKeyFields(Emitter->ColorOverLifetime);
		ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextMuted), "Result is the gradient multiplied by the start color.");
		ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextDisabled), "%s", EditorHint);
		ImGui::EndPopup();
	}

	if (BeginOverLifetimeEditorPopup("##SizeOverLifetimeEditor", "Size over lifetime", SizePreviewMin.y))
	{
		bChanged |= SizeOverLifetimeEditor.Render("##Curve", Emitter->SizeOverLifetime, EditorWidth, 170.0f, "birth", "death", "%g = %.2f m", Emitter->StartSize);
		bChanged |= SizeOverLifetimeEditor.RenderSelectedKeyFields(Emitter->SizeOverLifetime, "Multiplier");
		if (SizeOverLifetimeEditor.GetSelectedKeyIndex() != -1)
		{
			const float Multiplier = Emitter->SizeOverLifetime.GetKey(SizeOverLifetimeEditor.GetSelectedKeyIndex()).Value;
			ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextMuted), "Size at this key: %.2f x start size %.2f m = %.2f m", Multiplier, Emitter->StartSize, Multiplier * Emitter->StartSize);
		}
		else
		{
			ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextMuted), "Start size %.2f m is multiplied by the curve.", Emitter->StartSize);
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
	const std::string TextureFacts = Texture != nullptr ? std::to_string(Texture->GetWidth()) + " x " + std::to_string(Texture->GetHeight()) : "Particles are soft round dots";
	RenderTextAt(ImVec2(TextX, SlotMin.y + 2.0f), FEEditorStyle::TextMuted, "Texture", SmallFontSize);
	RenderTextAt(ImVec2(TextX, SlotMin.y + 24.0f), Texture != nullptr ? FEEditorStyle::Text : FEEditorStyle::TextDisabled, Texture != nullptr ? Texture->GetName() : "None", SmallFontSize, RightX - TextX);
	RenderTextAt(ImVec2(TextX, SlotMin.y + 46.0f), FEEditorStyle::TextDisabled, TextureFacts, TinyFontSize, RightX - TextX);

	const float ButtonY = SlotMin.y + TextureSlotSize - ButtonSize.y;
	bChangeTexture |= RenderButtonAt("##ChangeTexture", "Change...", ImVec2(TextX, ButtonY), ButtonSize, SmallFontSize);
	if (bChangeTexture)
	{
		ParticleEffectIDOfTextureSelection = ParticleEffectID;
		EmitterIDOfTextureSelection = Emitter->ID;
		SELECT_FEOBJECT_POPUP.Show(FE_TEXTURE, ChangeTextureCallback, Texture);
	}

	if (Texture != nullptr && RenderButtonAt("##RemoveTexture", "Remove", ImVec2(TextX + ButtonSize.x + 6.0f, ButtonY), ButtonSize, SmallFontSize))
	{
		Emitter->TextureID = FEUUID();
		bChanged = true;
	}

	ImGui::SetCursorScreenPos(ImVec2(SlotMin.x - 8.0f, SlotMin.y + TextureSlotSize + 10.0f));
	RenderValueLabel("Blend mode", FieldsX);
	ImGui::SetNextItemWidth(FieldsWidth);
	bChanged |= RenderBlendModeList(Emitter->BlendMode);

	RenderValueLabel("Fade distance", FieldsX);
	ImGui::SetNextItemWidth(FieldsWidth);
	bChanged |= ImGui::DragFloat("##FadeDistanceToSceneGeometry", &Emitter->FadeDistanceToSceneGeometry, 0.01f, 0.0f, 1000.0f, "%.2f m", ImGuiSliderFlags_AlwaysClamp);
	ShowToolTipWithPadding("Particles fade out over this distance in front of scene geometry, so there is no hard line where they go into a surface. This view has no geometry, the fade is seen in a scene.");
	if (Emitter->FadeDistanceToSceneGeometry == 0.0f)
		RenderTextAt(ImVec2(ImGui::GetItemRectMax().x - GetTextWidth("off", TinyFontSize) - 8.0f, ImGui::GetItemRectMin().y + (ImGui::GetItemRectSize().y - TinyFontSize) / 2.0f), FEEditorStyle::TextDisabled, "off", TinyFontSize);

	return bChanged;
}

bool ParticleEffectEditorWindow::SetTextureOfEmitter(const FEUUID& ParticleEffectID, const FEUUID& EmitterID, const FEObject* Texture)
{
	FEParticleEffect* ParticleEffect = RESOURCE_MANAGER.GetParticleEffect(ParticleEffectID);
	FEParticleEmitter* Emitter = ParticleEffect == nullptr ? nullptr : ParticleEffect->GetEmitterByID(EmitterID);
	if (Emitter == nullptr || Texture == nullptr || Texture->GetType() != FE_TEXTURE)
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
	// At the start, and when the selected emitter was removed by other code, the first emitter is selected.
	if (ParticleEffect->GetEmitterByID(SelectedEmitterID) == nullptr && ParticleEffect->GetEmitterCount() > 0)
		SelectedEmitterID = ParticleEffect->GetEmitter(0)->ID;

	const ImRect View = GetWindow()->ContentRegionRect;
	RenderPlaybackStrip(View);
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