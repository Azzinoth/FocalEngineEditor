#include "ShadowMapWindow.h"
#include "../FEEditor.h"

static constexpr ImU32 LightRayColor = IM_COL32(0xFF, 0xD1, 0x66, 255);
static constexpr ImU32 ShadowColor = IM_COL32(0xFF, 0x5A, 0x4F, 255);

static std::string FormatNumber(const char* Format, const float Number)
{
	char Text[64];
	snprintf(Text, sizeof(Text), Format, Number);
	return Text;
}

static std::string FormatLength(const float Meters)
{
	if (Meters < 0.01f)
		return FormatNumber("%.1f mm", Meters * 1000.0f);

	return Meters < 0.1f ? FormatNumber("%.1f cm", Meters * 100.0f) : FormatNumber("%.2f m", Meters);
}

static float GetLargestComponent(const glm::vec3& Vector)
{
	return std::max(fabsf(Vector.x), std::max(fabsf(Vector.y), fabsf(Vector.z)));
}

static glm::vec3 ToLineColor(const ImU32 Color)
{
	const ImVec4 Result = FEEditorStyle::ToVec4(Color);
	return glm::vec3(Result.x, Result.y, Result.z);
}

static void RenderPlate(ImDrawList* DrawList, const std::string& Text, const ImVec2 Center, const ImU32 SquareColor = 0)
{
	const float FontSize = 16.0f;
	const float SquareWidth = SquareColor != 0 ? 16.0f : 0.0f;
	const float Width = GetTextWidth(Text, FontSize) + SquareWidth + 12.0f;
	const ImVec2 Min = ImVec2(floorf(Center.x - Width / 2.0f), floorf(Center.y - 11.0f));
	DrawList->AddRectFilled(Min, ImVec2(Min.x + Width, Min.y + 22.0f), IM_COL32(0x16, 0x18, 0x1C, 215), 3.0f);
	if (SquareColor != 0)
		DrawList->AddRectFilled(ImVec2(Min.x + 6.0f, Min.y + 6.0f), ImVec2(Min.x + 16.0f, Min.y + 16.0f), SquareColor);

	DrawList->AddText(ImGui::GetFont(), FontSize, ImVec2(Min.x + 6.0f + SquareWidth, Min.y + 3.0f), IM_COL32_WHITE, Text.c_str());
}

static void RenderMarker(ImDrawList* DrawList, const ImVec2 Center, const ImU32 Color)
{
	for (const bool bOutline : { true, false })
	{
		const ImU32 LineColor = bOutline ? IM_COL32(0, 0, 0, 190) : Color;
		const float LineWidth = bOutline ? 4.5f : 2.0f;
		DrawList->AddCircle(Center, 7.0f, LineColor, 0, LineWidth);
		DrawList->AddLine(ImVec2(Center.x - 13.0f, Center.y), ImVec2(Center.x - 4.0f, Center.y), LineColor, LineWidth);
		DrawList->AddLine(ImVec2(Center.x + 4.0f, Center.y), ImVec2(Center.x + 13.0f, Center.y), LineColor, LineWidth);
		DrawList->AddLine(ImVec2(Center.x, Center.y - 13.0f), ImVec2(Center.x, Center.y - 4.0f), LineColor, LineWidth);
		DrawList->AddLine(ImVec2(Center.x, Center.y + 4.0f), ImVec2(Center.x, Center.y + 13.0f), LineColor, LineWidth);
	}
}

ShadowMapWindow::ShadowMapWindow()
{
	Flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoCollapse;
	bHaveCloseButton = true;
	SetCaption("Shadow map###ShadowMapWindow");
}

void ShadowMapWindow::Open(FEEntity* LightEntity)
{
	if (LightEntity == nullptr || !LightEntity->HasComponent<FELightComponent>())
		return;

	if (!IsVisible())
	{
		Size = ImVec2(700.0f, 830.0f);
		// In the corner, so the window does not cover the middle of the scene.
		Position = ImVec2(20.0f, std::max(40.0f, APPLICATION.GetMainWindow()->GetHeight() - Size.y - 20.0f));
	}

	SceneID = LightEntity->GetParentScene()->GetID();
	LightID = LightEntity->GetID();
	RENDERER.SetShadowMapDebugLight(LightEntity);

	ShadowMap = FEShadowMapDescription();
	PlaceUnderMouseInMap = PickedPlace();
	PlaceUnderMouseInScene = PickedPlace();
	KeptPlace = PickedPlace();
	bMovedWithKeys = false;
	CurrentPlace = PlaceInfo();
	SceneLines.clear();
	Zoom = 1.0f;

	SetCaption("Shadow map: " + LightEntity->GetName() + "###ShadowMapWindow");
	if (!IsVisible())
		Show();
}

FEEntity* ShadowMapWindow::GetLight() const
{
	FEScene* Scene = SCENE_MANAGER.GetSceneByID(SceneID);
	FEEntity* LightEntity = Scene == nullptr ? nullptr : Scene->GetEntity(LightID);
	return LightEntity != nullptr && LightEntity->HasComponent<FELightComponent>() ? LightEntity : nullptr;
}

void ShadowMapWindow::ReleaseResources()
{
	RENDERER.SetShadowMapDebugLight(nullptr);
	LightID = FEUUID();
	bPickInScene = false;

	delete MapPicture;
	MapPicture = nullptr;
	delete SceneColorsPicture;
	SceneColorsPicture = nullptr;
}

std::string ShadowMapWindow::UpdateShadowMap(FEEntity* LightEntity)
{
	FELightComponent& LightComponent = LightEntity->GetComponent<FELightComponent>();
	const FEShadowMapDebugData& DebugData = RENDERER.GetShadowMapDebugData();

	ShadowMap = FEShadowMapDescription();
	ShadowMap.bDirectional = LightComponent.GetType() == FE_DIRECTIONAL_LIGHT;

	if (!LightComponent.IsLightEnabled())
		return "The light is not enabled";

	if (!LightComponent.IsCastShadows())
		return "\"Cast shadows\" is off for this light";

	if (DebugData.LastUpdateFrameIndex == 0)
		return ShadowMap.bDirectional ? "Not rendered, only one directional light in a scene has shadows" : "Not rendered yet, the camera does not see places that this light reaches";

	ShadowMap.LightDirection = LIGHT_SYSTEM.GetDirection(LightEntity);
	if (!ShadowMap.bDirectional)
	{
		ShadowMap.CubeDepth = DebugData.CubeShadowMapCopy;
		ShadowMap.PixelsInPart = ShadowMap.CubeDepth->GetWidth();
		std::copy(std::begin(DebugData.bRenderedSides), std::end(DebugData.bRenderedSides), ShadowMap.bRenderedParts);
		ShadowMap.LightPosition = DebugData.LightPosition;
		ShadowMap.NearPlane = DebugData.NearPlane;
		ShadowMap.FarPlane = DebugData.FarPlane;
		if (LightComponent.GetType() == FE_SPOT_LIGHT)
			ShadowMap.ConeCos = cosf(glm::radians(LightComponent.GetSpotAngleOuter()));
	}
	else
	{
		for (int i = 0; i < LightComponent.GetActiveCascades(); i++)
		{
			const FECascadeData& Cascade = LightComponent.GetCascadeData(i);
			if (Cascade.FrameBuffer == nullptr)
				continue;

			const glm::mat4 FromMapToLightView = glm::inverse(Cascade.ProjectionMatrix);
			ShadowMap.bRenderedParts[i] = true;
			ShadowMap.CascadeDepth[i] = Cascade.FrameBuffer->GetDepthAttachment();
			ShadowMap.PixelsInPart = ShadowMap.CascadeDepth[i]->GetWidth();
			ShadowMap.CascadeStart[i] = glm::vec3(FromMapToLightView * glm::vec4(-1.0f, -1.0f, -1.0f, 1.0f));
			ShadowMap.CascadeEnd[i] = glm::vec3(FromMapToLightView * glm::vec4(1.0f, 1.0f, 1.0f, 1.0f));
			ShadowMap.CascadeReach[i] = Cascade.Size;
			// View is the same for all cascades.
			ShadowMap.LightView = Cascade.ViewMatrix;
		}

		// The same border as in FE_PBR_FS_DEFERRED.glsl.
		ShadowMap.CascadeBorder = 2.0f * LightComponent.GetShadowBlurFactor() / ShadowMap.PixelsInPart;

		FEEntity* CameraEntity = CAMERA_SYSTEM.GetMainCamera(LightEntity->GetParentScene());
		if (DebugData.FrozenCascadesCameraPosition.w != 0.0f)
		{
			ShadowMap.CascadesCameraPosition = glm::vec3(DebugData.FrozenCascadesCameraPosition);
		}
		else if (CameraEntity != nullptr)
		{
			ShadowMap.CascadesCameraPosition = CameraEntity->GetComponent<FETransformComponent>().GetPosition(FE_WORLD_SPACE);
		}
	}

	DistanceRange = SHADOW_MAP_RENDERER.GetDistanceRange(ShadowMap);
	if (!ShadowMap.bDirectional)
		DistanceRange.x = 0.0f;

	return "";
}

void ShadowMapWindow::SetCascadesFrozen(const bool NewValue)
{
	RENDERER.SetShadowCascadesFrozen(NewValue);

	FEEntity* CameraEntity = CAMERA_SYSTEM.GetMainCamera(SCENE_MANAGER.GetSceneByID(SceneID));
	if (!NewValue || CameraEntity == nullptr)
		return;

	const FECameraComponent& Camera = CameraEntity->GetComponent<FECameraComponent>();
	const float LargestReach = *std::max_element(std::begin(ShadowMap.CascadeReach), std::end(ShadowMap.CascadeReach));
	const float Length = LargestReach * 0.5f;
	const float HalfHeight = Length * tanf(glm::radians(Camera.GetFOV()) / 2.0f);
	const glm::vec3 Up = Camera.GetUp() * HalfHeight;
	const glm::vec3 Right = Camera.GetRight() * HalfHeight * Camera.GetAspectRatio();
	const glm::vec3 Center = CameraEntity->GetComponent<FETransformComponent>().GetPosition(FE_WORLD_SPACE) + Camera.GetForward() * Length;
	FrozenCameraCorners[0] = Center - Right - Up;
	FrozenCameraCorners[1] = Center + Right - Up;
	FrozenCameraCorners[2] = Center + Right + Up;
	FrozenCameraCorners[3] = Center - Right + Up;
}

float ShadowMapWindow::ReadDepth(const int Part, const glm::vec3& PositionInPart) const
{
	FETexture* Texture = ShadowMap.CascadeDepth[Part % 4];
	glm::vec2 PositionInTexture = glm::vec2(PositionInPart);
	if (!ShadowMap.bDirectional)
	{
		// Sides of a cube texture are turned by 180 degrees, except +Y and -Y.
		Texture = ShadowMap.CubeDepth;
		if (Part / 2 != 1)
			PositionInTexture = 1.0f - PositionInTexture;
	}

	float Depth = 1.0f;
	const glm::ivec2 Pixel = glm::ivec2(PositionInTexture * static_cast<float>(ShadowMap.PixelsInPart));
	FE_GL_ERROR(glGetTextureSubImage(Texture->GetTextureID(), 0, Pixel.x, Pixel.y, ShadowMap.bDirectional ? 0 : Part, 1, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, sizeof(float), &Depth));
	return Depth;
}

glm::vec3 ShadowMapWindow::GetScenePosition(const int Part, const glm::vec3& PositionInPart) const
{
	if (ShadowMap.bDirectional)
	{
		const glm::vec3 PositionInLightView = glm::mix(ShadowMap.CascadeStart[Part], ShadowMap.CascadeEnd[Part], PositionInPart);
		return glm::vec3(glm::inverse(ShadowMap.LightView) * glm::vec4(PositionInLightView, 1.0f));
	}

	glm::vec3 Direction = glm::vec3(0.0f);
	const glm::vec2 CellCenter = FEEditorCubeTextureRenderer::GetUnfoldedPosition(FEEditorCubeTextureRenderer::GetSideDirection(Part));
	FEEditorCubeTextureRenderer::GetDirectionOfUnfoldedPosition(CellCenter + glm::vec2(PositionInPart.x - 0.5f, 0.5f - PositionInPart.y), Direction);

	const float Near = ShadowMap.NearPlane;
	const float Far = ShadowMap.FarPlane;
	const float DistanceAlongAxis = 2.0f * Near * Far / (Far + Near - (PositionInPart.z * 2.0f - 1.0f) * (Far - Near));
	return ShadowMap.LightPosition + Direction * DistanceAlongAxis;
}

bool ShadowMapWindow::ReadPixel(const glm::vec2 PositionInCells, PlaceInfo& Info) const
{
	const float PixelsInPart = static_cast<float>(ShadowMap.PixelsInPart);
	const glm::vec2 Cell = glm::floor(PositionInCells);
	const glm::vec2 PixelCenter = (glm::floor(PositionInCells * PixelsInPart) + 0.5f) / PixelsInPart;
	if (ShadowMap.bDirectional)
	{
		if (Cell.x < 0.0f || Cell.x > 1.0f || Cell.y < 0.0f || Cell.y > 1.0f)
			return false;

		Info.Part = static_cast<int>(Cell.y) * 2 + static_cast<int>(Cell.x);
	}
	else
	{
		glm::vec3 Direction;
		if (!FEEditorCubeTextureRenderer::GetDirectionOfUnfoldedPosition(PixelCenter, Direction))
			return false;

		Info.Part = FEEditorCubeTextureRenderer::GetSideIndex(Direction);
	}

	Info.PixelCenterInCells = PixelCenter;
	Info.Pixel = glm::ivec2((PixelCenter - Cell) * PixelsInPart);
	if (!ShadowMap.bRenderedParts[Info.Part])
		return true;

	const glm::vec3 PositionInPart = glm::vec3(PixelCenter.x - Cell.x, 1.0f - (PixelCenter.y - Cell.y), 0.0f);
	Info.RayStart = GetScenePosition(Info.Part, PositionInPart);
	Info.RayEnd = GetScenePosition(Info.Part, PositionInPart + glm::vec3(0.0f, 0.0f, 1.0f));

	Info.Depth = ReadDepth(Info.Part, PositionInPart);
	Info.bHasSurface = Info.Depth < 1.0f;
	Info.SurfacePosition = Info.bHasSurface ? GetScenePosition(Info.Part, glm::vec3(PositionInPart.x, PositionInPart.y, Info.Depth)) : Info.RayEnd;
	Info.SurfaceDistance = glm::length(Info.SurfacePosition - (ShadowMap.bDirectional ? Info.RayStart : ShadowMap.LightPosition));

	Info.PixelSize = 2.0f * GetLargestComponent(Info.SurfacePosition - ShadowMap.LightPosition) / PixelsInPart;
	if (ShadowMap.bDirectional)
		Info.PixelSize = fabsf(ShadowMap.CascadeEnd[Info.Part].x - ShadowMap.CascadeStart[Info.Part].x) / PixelsInPart;

	return true;
}

ShadowMapWindow::PlaceInfo ShadowMapWindow::GetPlaceInfo(const PickedPlace& Place) const
{
	if (Place.bPicked && Place.bInScene)
		return GetScenePlaceInfo(Place);

	PlaceInfo Info;
	if (!Place.bPicked || !ReadPixel(Place.PositionInCells, Info))
	{
		Info.Result = "Move the mouse over the map, or use \"Pick in scene\"";
	}
	else if (!ShadowMap.bRenderedParts[Info.Part])
	{
		Info.Result = ShadowMap.bDirectional ? "This cascade is not used" : "Not rendered, the light cone does not touch this side";
	}
	else if (!Info.bHasSurface)
	{
		Info.Result = "Empty, the light does not hit anything here";
	}
	else if (!ShadowMap.bDirectional && glm::dot(glm::normalize(Info.RayEnd - Info.RayStart), ShadowMap.LightDirection) < ShadowMap.ConeCos)
	{
		Info.Result = "Outside of the light cone";
	}
	else
	{
		Info.Result = "The light hits a surface here";
	}

	return Info;
}

ShadowMapWindow::PlaceInfo ShadowMapWindow::GetScenePlaceInfo(const PickedPlace& Place) const
{
	PlaceInfo Info;
	Info.bInScene = true;
	Info.ScenePosition = Place.ScenePosition;

	FELightComponent& LightComponent = GetLight()->GetComponent<FELightComponent>();
	const float BlurFactor = LightComponent.GetShadowBlurFactor();
	// These are the same checks as in FE_PBR_FS_DEFERRED.glsl.
	bool bNothingIsCloser = true;
	glm::vec3 LightRay = glm::vec3(0.0f);
	if (ShadowMap.bDirectional)
	{
		const glm::vec3 PositionInLightView = glm::vec3(ShadowMap.LightView * glm::vec4(Place.ScenePosition, 1.0f));
		glm::vec3 PositionInCascade = glm::vec3(0.0f);
		for (int i = 0; i < 4 && Info.Part < 0; i++)
		{
			PositionInCascade = (PositionInLightView - ShadowMap.CascadeStart[i]) / (ShadowMap.CascadeEnd[i] - ShadowMap.CascadeStart[i]);
			const glm::vec3 Border = glm::vec3(ShadowMap.CascadeBorder, ShadowMap.CascadeBorder, 0.0f);
			const bool bInside = glm::all(glm::greaterThan(PositionInCascade, Border)) && glm::all(glm::lessThan(PositionInCascade, 1.0f - Border));
			if (bInside && glm::distance(Place.ScenePosition, ShadowMap.CascadesCameraPosition) <= ShadowMap.CascadeReach[i])
				ReadPixel(glm::vec2(i % 2 + PositionInCascade.x, i / 2 + 1.0f - PositionInCascade.y), Info);
		}

		if (Info.Part < 0)
		{
			Info.Result = "No shadow map here, too far from the camera";
			Info.SceneLabel = "no shadow map";
			return Info;
		}

		const glm::vec3 CascadeSize = glm::abs(ShadowMap.CascadeEnd[Info.Part] - ShadowMap.CascadeStart[Info.Part]);
		LightRay = glm::normalize(Info.RayEnd - Info.RayStart);
		Info.SceneDistance = PositionInCascade.z * CascadeSize.z;

		float Bias = LightComponent.GetShadowBias();
		if (!LightComponent.IsStaticShadowBias())
		{
			const float LightCos = glm::clamp(glm::dot(Place.SceneNormal, -LightRay), 0.1f, 1.0f);
			const float Slope = sqrtf(1.0f - LightCos * LightCos) / LightCos;
			const float PixelSize = std::max(CascadeSize.x, CascadeSize.y) / ShadowMap.PixelsInPart;
			Bias = LightComponent.GetShadowBiasVariableIntensity() * PixelSize * (1.3f * BlurFactor + 0.7f) * (Slope + 0.5f) / CascadeSize.z;
		}
		bNothingIsCloser = PositionInCascade.z - Bias <= Info.Depth;
	}
	else
	{
		const glm::vec3 LightToPlace = Place.ScenePosition - ShadowMap.LightPosition;
		Info.SceneDistance = glm::length(LightToPlace);
		LightRay = LightToPlace / Info.SceneDistance;

		// Point is moved away from the surface, otherwise the surface puts shadow on itself.
		const float PixelSize = 2.0f * Info.SceneDistance / ShadowMap.PixelsInPart;
		const glm::vec3 LightToMovedPlace = LightToPlace + Place.SceneNormal * PixelSize * (2.0f + BlurFactor * 0.5f);
		ReadPixel(FEEditorCubeTextureRenderer::GetUnfoldedPosition(LightToMovedPlace), Info);
		bNothingIsCloser = !Info.bHasSurface || GetLargestComponent(LightToMovedPlace) <= GetLargestComponent(Info.SurfacePosition - ShadowMap.LightPosition);
	}

	Info.SceneLabel = "no light";
	if (!ShadowMap.bDirectional && Info.SceneDistance >= ShadowMap.FarPlane)
	{
		Info.Result = "Too far, out of the range of the light";
	}
	else if (!ShadowMap.bDirectional && glm::dot(LightRay, ShadowMap.LightDirection) < ShadowMap.ConeCos)
	{
		Info.Result = "Outside of the light cone";
	}
	else if (glm::dot(Place.SceneNormal, LightRay) >= 0.0f)
	{
		Info.Result = "This surface is turned away from the light";
	}
	else if (bNothingIsCloser)
	{
		Info.bLit = true;
		Info.SceneLabel = "lit";
		Info.Result = "Lit, nothing is in between";
	}
	else
	{
		Info.SceneLabel = "in shadow";
		// Objects in front of a cascade are written with depth 0.
		Info.Result = "In shadow, something is " + std::string(Info.Depth > 0.0f ? "" : "more than ") + FormatLength(Info.SceneDistance - Info.SurfaceDistance) + " closer to the light";
	}

	return Info;
}

void ShadowMapWindow::RenderToolbar()
{
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 6.0f));

	const char* ViewTypeNames[] = { "Shapes", "Distance", "Raw depth" };
	const char* ViewTypeToolTips[] = { "Surfaces as the light sees them, closer ones are brighter", "From red for near surfaces to blue for far ones", "Numbers of the shadow map as they are, from 0 (black) to 1 (white)" };
	const ImDrawFlags RoundFlags[] = { ImDrawFlags_RoundCornersLeft, ImDrawFlags_RoundCornersNone, ImDrawFlags_RoundCornersRight };
	for (int i = 0; i < 3; i++)
	{
		if (i > 0)
			ImGui::SameLine(0.0f, 0.0f);

		if (RenderSwitchButton(ViewTypeNames[i], static_cast<int>(ViewType) == i, RoundFlags[i]))
			ViewType = static_cast<FEShadowMapViewType>(i);
		ShowToolTip(ViewTypeToolTips[i]);
	}

	ImGui::SameLine(0.0f, 20.0f);
	if (ImGui::Button("Fit"))
	{
		Zoom = 1.0f;
		CenterInCells = FEEditorShadowMapRenderer::GetSizeInCells(ShadowMap.bDirectional) / 2.0f;
	}
	ShowToolTip("Show the whole map. Mouse wheel zooms the map, drag moves it, arrow keys move the picked place by one pixel.");

	ImGui::SameLine(0.0f, 20.0f);
	if (RenderSwitchButton("Pick in scene", bPickInScene, ImDrawFlags_RoundCornersAll))
		bPickInScene = !bPickInScene;
	ShowToolTip("When it is on, a click in the scene shows this place in the map instead of selecting an object.");

	ImGui::Checkbox("Area", &bShowArea);
	ShowToolTip(ShadowMap.bDirectional ? "Show the box of the cascade in the scene, or of all cascades when they are frozen" : "Show what the side of the map covers in the scene, and the cone of a spot light");

	ImGui::SameLine(0.0f, 20.0f);
	ImGui::Checkbox("Colors in scene", &bShowSceneColors);
	ShowToolTip(ShadowMap.bDirectional ? "Surfaces get the color of the cascade that they use" : "Surfaces get the color of the side that they use");

	if (ShadowMap.bDirectional)
	{
		ImGui::SameLine(0.0f, 20.0f);
		bool bFrozen = RENDERER.GetShadowMapDebugData().bFreezeCascades;
		if (ImGui::Checkbox("Freeze cascades", &bFrozen))
			SetCascadesFrozen(bFrozen);
		ShowToolTip("Cascades stay in place, so you can move the camera away and look at them");
	}

	ImGui::PopStyleVar();
	ImGui::Dummy(ImVec2(0.0f, 2.0f));
}

void ShadowMapWindow::RenderMap(const ImVec2 CanvasSize, const std::string& Message)
{
	const ImVec2 Min = ImGui::GetCursorScreenPos();
	const ImVec2 Max = ImVec2(Min.x + CanvasSize.x, Min.y + CanvasSize.y);
	const ImVec2 Center = ImVec2((Min.x + Max.x) / 2.0f, (Min.y + Max.y) / 2.0f);
	ImGui::InvisibleButton("##ShadowMapCanvas", CanvasSize);

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, Max, FEEditorStyle::Background);
	PlaceUnderMouseInMap = PickedPlace();
	if (!Message.empty())
	{
		RenderTextAt(ImVec2(Center.x - GetTextWidth(Message, 16.0f) / 2.0f, Center.y - 8.0f), FEEditorStyle::TextMuted, Message, 16.0f);
		DrawList->AddRect(Min, Max, FEEditorStyle::CardBorder);
		return;
	}

	const glm::vec2 SizeInCells = FEEditorShadowMapRenderer::GetSizeInCells(ShadowMap.bDirectional);
	if (Zoom == 1.0f)
		CenterInCells = SizeInCells / 2.0f;

	const float FitCellSize = std::min(CanvasSize.x / SizeInCells.x, CanvasSize.y / SizeInCells.y);
	const glm::vec2 MouseFromCenter = glm::vec2(ImGui::GetMousePos().x - Center.x, ImGui::GetMousePos().y - Center.y);
	const glm::vec2 MouseInCells = CenterInCells + MouseFromCenter / (FitCellSize * Zoom);
	if (ImGui::IsItemHovered())
	{
		PlaceUnderMouseInMap.bPicked = true;
		PlaceUnderMouseInMap.PositionInCells = MouseInCells;

		if (ImGui::GetIO().MouseWheel != 0.0f)
		{
			// Place under the mouse stays there.
			Zoom = glm::clamp(Zoom * powf(1.2f, ImGui::GetIO().MouseWheel), 1.0f, MaximumZoom);
			CenterInCells = MouseInCells - MouseFromCenter / (FitCellSize * Zoom);
		}
	}

	if (ImGui::GetIO().MouseDelta.x != 0.0f || ImGui::GetIO().MouseDelta.y != 0.0f)
		bMovedWithKeys = false;

	if (ImGui::IsWindowFocused() && CurrentPlace.Part >= 0)
	{
		glm::vec2 PixelOffset = glm::vec2(0.0f);
		PixelOffset.x += ImGui::IsKeyPressed(ImGuiKey_RightArrow) - ImGui::IsKeyPressed(ImGuiKey_LeftArrow);
		PixelOffset.y += ImGui::IsKeyPressed(ImGuiKey_DownArrow) - ImGui::IsKeyPressed(ImGuiKey_UpArrow);
		if (PixelOffset != glm::vec2(0.0f))
		{
			bMovedWithKeys = true;
			KeptPlace = PickedPlace();
			KeptPlace.bPicked = true;
			KeptPlace.PositionInCells = CurrentPlace.PixelCenterInCells + PixelOffset / static_cast<float>(ShadowMap.PixelsInPart);
		}
	}

	const float CellSize = FitCellSize * Zoom;
	if (ImGui::IsItemActive())
		CenterInCells -= glm::vec2(ImGui::GetIO().MouseDelta.x, ImGui::GetIO().MouseDelta.y) / CellSize;

	const float MaximumClickMovement = 4.0f;
	if (ImGui::IsItemDeactivated() && ImGui::GetIO().MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] < MaximumClickMovement * MaximumClickMovement)
		KeptPlace = PlaceUnderMouseInMap;

	CenterInCells = glm::clamp(CenterInCells, glm::vec2(0.0f), SizeInCells);

	const int Width = static_cast<int>(CanvasSize.x);
	const int Height = static_cast<int>(CanvasSize.y);
	if (MapPicture == nullptr || MapPicture->GetWidth() != Width || MapPicture->GetHeight() != Height)
	{
		delete MapPicture;
		MapPicture = FEEditorCubeTextureRenderer::CreatePicture(Width, Height);
	}
	SHADOW_MAP_RENDERER.RenderMap(ShadowMap, ViewType, DistanceRange, CenterInCells, CellSize, MapPicture);

	DrawList->PushClipRect(Min, Max, true);
	DrawList->AddImage(MapPicture->GetColorAttachment()->GetTextureID(), Min, Max, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));

	const auto GetPositionOnScreen = [&](const glm::vec2 PositionInCells) {
		const glm::vec2 FromCenter = (PositionInCells - CenterInCells) * CellSize;
		return ImVec2(Center.x + FromCenter.x, Center.y + FromCenter.y);
	};

	const int PartCount = ShadowMap.bDirectional ? 4 : 6;
	for (int i = 0; i < PartCount; i++)
	{
		glm::vec2 Cell = glm::vec2(i % 2, i / 2);
		std::string Name = "Cascade " + std::to_string(i + 1);
		if (ShadowMap.bRenderedParts[i] && ShadowMap.bDirectional)
			Name += FormatNumber(", up to %.1f m", ShadowMap.CascadeReach[i]);

		if (!ShadowMap.bDirectional)
		{
			Cell = FEEditorCubeTextureRenderer::GetUnfoldedPosition(FEEditorCubeTextureRenderer::GetSideDirection(i)) - 0.5f;
			Name = FEEditorCubeTextureRenderer::GetSideName(i);
		}

		const ImVec2 CellMin = GetPositionOnScreen(Cell);
		const ImVec2 CellMax = GetPositionOnScreen(Cell + 1.0f);
		DrawList->AddRect(CellMin, CellMax, IM_COL32(0, 0, 0, 150));
		if (!ShadowMap.bRenderedParts[i])
			RenderPlate(DrawList, ShadowMap.bDirectional ? "Not used" : "Not rendered", ImVec2((CellMin.x + CellMax.x) / 2.0f, (CellMin.y + CellMax.y) / 2.0f));

		// Name stays visible when only the lower part of the cell is on the screen.
		if (CellMax.y > Min.y + 30.0f)
			RenderPlate(DrawList, Name, ImVec2((CellMin.x + CellMax.x) / 2.0f, std::max(CellMin.y, Min.y) + 15.0f), FEEditorShadowMapRenderer::GetPartColor(ShadowMap.bDirectional, i));
	}

	if (CurrentPlace.Part >= 0)
	{
		const glm::vec2 Cell = glm::floor(CurrentPlace.PixelCenterInCells);
		DrawList->AddRect(GetPositionOnScreen(Cell), GetPositionOnScreen(Cell + 1.0f), FEEditorShadowMapRenderer::GetPartColor(ShadowMap.bDirectional, CurrentPlace.Part), 0.0f, 2.5f);

		ImU32 MarkerColor = CurrentPlace.bInScene && !CurrentPlace.bLit ? ShadowColor : LightRayColor;
		if (ViewType == FEShadowMapViewType::Distance)
			MarkerColor = IM_COL32_WHITE;

		const float HalfPixel = 0.5f / ShadowMap.PixelsInPart;
		if (HalfPixel * CellSize > 5.0f)
		{
			const ImVec2 PixelMin = GetPositionOnScreen(CurrentPlace.PixelCenterInCells - HalfPixel);
			const ImVec2 PixelMax = GetPositionOnScreen(CurrentPlace.PixelCenterInCells + HalfPixel);
			DrawList->AddRect(PixelMin, PixelMax, IM_COL32(0, 0, 0, 190), 0.0f, 5.0f);
			DrawList->AddRect(PixelMin, PixelMax, MarkerColor, 0.0f, 2.0f);
		}
		else
		{
			RenderMarker(DrawList, GetPositionOnScreen(CurrentPlace.PixelCenterInCells), MarkerColor);
		}
	}

	const bool bUpdated = ENGINE.GetCurrentFrameIndex() - RENDERER.GetShadowMapDebugData().LastUpdateFrameIndex <= 1;
	if (!bUpdated)
	{
		const std::string Text = "Not updated, the camera does not see places that this light reaches";
		RenderPlate(DrawList, Text, ImVec2(Center.x, Max.y - 17.0f), FEEditorStyle::Warning);
	}

	DrawList->PopClipRect();
	DrawList->AddRect(Min, Max, FEEditorStyle::CardBorder);
}

void ShadowMapWindow::RenderLegend()
{
	std::vector<ImU32> Colors = { IM_COL32_WHITE, IM_COL32(0x33, 0x33, 0x33, 255) };
	if (ViewType == FEShadowMapViewType::Distance)
	{
		Colors = { IM_COL32(0xA0, 0x11, 0x01, 255), IM_COL32(0xF6, 0x6C, 0x19, 255), IM_COL32(0xE1, 0xDD, 0x37, 255), IM_COL32(0x64, 0xFD, 0x6A, 255),
				   IM_COL32(0x1A, 0xC7, 0xC2, 255), IM_COL32(0x46, 0x86, 0xFB, 255), IM_COL32(0x30, 0x12, 0x3B, 255) };
	}
	else if (ViewType == FEShadowMapViewType::RawDepth)
	{
		Colors = { IM_COL32_BLACK, IM_COL32_WHITE };
	}

	// Distance from a directional light has no meaning for the user.
	const bool bNumbers = !ShadowMap.bDirectional && ViewType != FEShadowMapViewType::RawDepth;
	const std::string NearText = bNumbers ? "0 m" : "near";
	const std::string FarText = bNumbers ? FormatNumber("%.1f m", DistanceRange.y) : "far";

	const float FontSize = 16.0f;
	const float Spacing = 10.0f;
	const ImVec2 Min = ImGui::GetCursorScreenPos();
	const float Width = ImGui::GetContentRegionAvail().x;
	const float FarTextX = Min.x + Width - GetTextWidth(FarText, FontSize);
	RenderTextAt(Min, FEEditorStyle::TextMuted, NearText, FontSize);
	RenderTextAt(ImVec2(FarTextX, Min.y), FEEditorStyle::TextMuted, FarText, FontSize);

	const float BarStart = Min.x + GetTextWidth(NearText, FontSize) + Spacing;
	const float ColorWidth = (FarTextX - Spacing - BarStart) / (Colors.size() - 1);
	for (size_t i = 0; i + 1 < Colors.size(); i++)
	{
		ImGui::GetWindowDrawList()->AddRectFilledMultiColor(ImVec2(BarStart + ColorWidth * i, Min.y + 3.0f), ImVec2(BarStart + ColorWidth * (i + 1), Min.y + FontSize - 3.0f),
															Colors[i], Colors[i + 1], Colors[i + 1], Colors[i]);
	}

	ImGui::Dummy(ImVec2(Width, FontSize + 4.0f));
}

void ShadowMapWindow::RenderFacts()
{
	const float LabelWidth = 118.0f;
	ImU32 ResultColor = FEEditorStyle::Text;
	if (CurrentPlace.bInScene && CurrentPlace.Part >= 0)
		ResultColor = CurrentPlace.bLit ? LightRayColor : ShadowColor;

	ImGui::PushStyleColor(ImGuiCol_Text, ResultColor);
	TextureViewWindow::RenderFactRow("Result", CurrentPlace.Result, LabelWidth);
	ImGui::PopStyleColor();

	std::string PartName = "-";
	std::string PixelText = "-";
	std::string PixelSizeText = "-";
	std::string DistanceInMapText = "-";
	if (CurrentPlace.Part >= 0)
	{
		PartName = ShadowMap.bDirectional ? std::to_string(CurrentPlace.Part + 1) : FEEditorCubeTextureRenderer::GetSideName(CurrentPlace.Part);
		PixelText = std::to_string(CurrentPlace.Pixel.x) + ", " + std::to_string(CurrentPlace.Pixel.y);
		if (ShadowMap.bRenderedParts[CurrentPlace.Part])
		{
			PixelSizeText = FormatLength(CurrentPlace.PixelSize);
			DistanceInMapText = CurrentPlace.bHasSurface ? FormatLength(CurrentPlace.SurfaceDistance) : "empty";
		}
	}

	std::string PositionText = "-";
	if (CurrentPlace.bInScene || CurrentPlace.bHasSurface)
	{
		const glm::vec3 PlacePosition = CurrentPlace.bInScene ? CurrentPlace.ScenePosition : CurrentPlace.SurfacePosition;
		PositionText = FormatNumber("%.2f, ", PlacePosition.x) + FormatNumber("%.2f, ", PlacePosition.y) + FormatNumber("%.2f", PlacePosition.z);
	}

	const char* DistanceStart = ShadowMap.bDirectional ? "From the start of the cascade" : "From the light";
	if (ImGui::BeginTable("##ShadowMapFacts", 2, ImGuiTableFlags_NoSavedSettings))
	{
		ImGui::TableNextColumn();
		TextureViewWindow::RenderFactRow(ShadowMap.bDirectional ? "Cascade" : "Side", PartName, LabelWidth);
		TextureViewWindow::RenderFactRow("Pixel", PixelText, LabelWidth, "From the left top corner");
		TextureViewWindow::RenderFactRow("Pixel size", PixelSizeText, LabelWidth, "How much of the surface one pixel of the map covers");
		ImGui::TableNextColumn();
		TextureViewWindow::RenderFactRow("In the map", DistanceInMapText, LabelWidth, std::string(DistanceStart) + " to the first surface");
		TextureViewWindow::RenderFactRow("This place", CurrentPlace.bInScene && CurrentPlace.Part >= 0 ? FormatLength(CurrentPlace.SceneDistance) : "-", LabelWidth, std::string(DistanceStart) + " to the place that was picked in the scene");
		TextureViewWindow::RenderFactRow("Position", PositionText, LabelWidth);
		ImGui::EndTable();
	}
}

void ShadowMapWindow::AddPyramidLines(const glm::vec3& Top, const glm::vec3 (&Corners)[4], const ImU32 Color, const float Width)
{
	for (int i = 0; i < 4; i++)
	{
		SceneLines.push_back(FELine(Top, Corners[i], ToLineColor(Color), Width));
		SceneLines.push_back(FELine(Corners[i], Corners[(i + 1) % 4], ToLineColor(Color), Width));
	}
}

void ShadowMapWindow::UpdateSceneLines()
{
	const float ThinLine = 0.15f;
	const float NormalLine = 0.25f;
	const float ThickLine = 0.35f;

	SceneLines.clear();
	if (bShowArea && ShadowMap.bDirectional)
	{
		const bool bFrozen = RENDERER.GetShadowMapDebugData().bFreezeCascades;
		for (int i = 0; i < 4; i++)
		{
			if (!ShadowMap.bRenderedParts[i] || (!bFrozen && i != CurrentPlace.Part))
				continue;

			// Corners that differ in one bit are connected.
			const auto GetCorner = [&](const int Corner) { return GetScenePosition(i, glm::vec3(Corner & 1, (Corner >> 1) & 1, (Corner >> 2) & 1)); };
			for (int Corner = 0; Corner < 8; Corner++)
			{
				for (int Bit = 1; Bit < 8; Bit *= 2)
				{
					if ((Corner & Bit) == 0)
						SceneLines.push_back(FELine(GetCorner(Corner), GetCorner(Corner | Bit), ToLineColor(FEEditorShadowMapRenderer::GetPartColor(true, i)), i == CurrentPlace.Part ? NormalLine : ThinLine));
				}
			}
		}

		if (bFrozen)
			AddPyramidLines(ShadowMap.CascadesCameraPosition, FrozenCameraCorners, IM_COL32_WHITE, ThinLine);
	}
	else if (bShowArea)
	{
		if (CurrentPlace.Part >= 0)
		{
			const glm::vec3 SideDirection = FEEditorCubeTextureRenderer::GetSideDirection(CurrentPlace.Part);
			const glm::vec3 FirstAxis = glm::vec3(SideDirection.y, SideDirection.z, SideDirection.x);
			const glm::vec3 SecondAxis = glm::vec3(SideDirection.z, SideDirection.x, SideDirection.y);
			const float Length = ShadowMap.FarPlane * 0.25f;
			const glm::vec3 Corners[4] = { ShadowMap.LightPosition + (SideDirection - FirstAxis - SecondAxis) * Length, ShadowMap.LightPosition + (SideDirection + FirstAxis - SecondAxis) * Length,
										   ShadowMap.LightPosition + (SideDirection + FirstAxis + SecondAxis) * Length, ShadowMap.LightPosition + (SideDirection - FirstAxis + SecondAxis) * Length };
			AddPyramidLines(ShadowMap.LightPosition, Corners, FEEditorShadowMapRenderer::GetPartColor(false, CurrentPlace.Part), NormalLine);
		}

		if (ShadowMap.ConeCos >= -1.0f)
		{
			const glm::vec3 Front = ShadowMap.LightDirection;
			const glm::vec3 Right = glm::normalize(glm::cross(Front, fabsf(Front.y) < 0.99f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f)));
			const glm::vec3 Up = glm::cross(Right, Front);
			const float Radius = ShadowMap.FarPlane * sqrtf(1.0f - ShadowMap.ConeCos * ShadowMap.ConeCos);
			const int PointCount = 48;
			const auto GetPointOfCircle = [&](const int Index) {
				const float Angle = glm::two_pi<float>() * Index / PointCount;
				return ShadowMap.LightPosition + Front * ShadowMap.FarPlane * ShadowMap.ConeCos + (Right * cosf(Angle) + Up * sinf(Angle)) * Radius;
			};

			const glm::vec3 ConeColor = glm::vec3(0.79f, 0.86f, 1.0f);
			for (int i = 0; i < PointCount; i++)
			{
				SceneLines.push_back(FELine(GetPointOfCircle(i), GetPointOfCircle(i + 1), ConeColor, ThinLine));
				if (i % (PointCount / 4) == 0)
					SceneLines.push_back(FELine(ShadowMap.LightPosition, GetPointOfCircle(i), ConeColor, ThinLine));
			}
		}
	}

	if (CurrentPlace.Part >= 0 && ShadowMap.bRenderedParts[CurrentPlace.Part])
	{
		const bool bSurfaceIsInFront = CurrentPlace.bInScene && !CurrentPlace.bLit && CurrentPlace.bHasSurface && CurrentPlace.SurfaceDistance < CurrentPlace.SceneDistance;
		const glm::vec3 RayEnd = CurrentPlace.bInScene && !bSurfaceIsInFront ? CurrentPlace.ScenePosition : CurrentPlace.SurfacePosition;
		glm::vec3 RayStart = CurrentPlace.RayStart;
		// Cascades start very far away.
		const float LongestRay = 40.0f;
		if (glm::distance(RayStart, RayEnd) > LongestRay && ShadowMap.bDirectional)
			RayStart = RayEnd + glm::normalize(RayStart - RayEnd) * LongestRay;

		SceneLines.push_back(FELine(RayStart, RayEnd, ToLineColor(LightRayColor), ThickLine));
		if (bSurfaceIsInFront)
			SceneLines.push_back(FELine(CurrentPlace.SurfacePosition, CurrentPlace.ScenePosition, ToLineColor(ShadowColor), ThickLine));
	}

	for (const FELine& Line : SceneLines)
		RENDERER.DebugDrawLine(Line);
}

void ShadowMapWindow::Render()
{
	FEEntity* LightEntity = GetLight();
	if (LightEntity == nullptr || GetUserRequestedClose())
		SetVisible(false);

	if (!IsVisible())
	{
		ReleaseResources();
		return;
	}

	FEImGuiWindow::Render();

	const std::string Message = UpdateShadowMap(LightEntity);
	RenderToolbar();

	const float FactsHeight = ImGui::GetFrameHeightWithSpacing() * 4.0f + 34.0f;
	const ImVec2 ContentArea = ImGui::GetContentRegionAvail();
	RenderMap(ImVec2(floorf(std::max(64.0f, ContentArea.x)), floorf(std::max(64.0f, ContentArea.y - FactsHeight))), Message);

	PickedPlace Place = KeptPlace;
	if (PlaceUnderMouseInMap.bPicked && !bMovedWithKeys)
	{
		Place = PlaceUnderMouseInMap;
	}
	else if (PlaceUnderMouseInScene.bPicked)
	{
		Place = PlaceUnderMouseInScene;
	}
	PlaceUnderMouseInScene = PickedPlace();

	CurrentPlace = PlaceInfo();
	SceneLines.clear();
	if (Message.empty())
	{
		CurrentPlace = GetPlaceInfo(Place);
		UpdateSceneLines();
	}

	RenderLegend();
	RenderFacts();

	FEImGuiWindow::OnRenderEnd();
}

bool ShadowMapWindow::IsPickingInScene(FEScene* Scene) const
{
	return IsVisible() && bPickInScene && Scene != nullptr && Scene->GetID() == SceneID;
}

void ShadowMapWindow::RenderSceneOverlay(FEScene* Scene, const ImRect& View)
{
	if (!IsVisible() || Scene->GetID() != SceneID || ShadowMap.PixelsInPart == 0)
		return;

	FEEntity* CameraEntity = CAMERA_SYSTEM.GetMainCamera(Scene);
	FECameraRenderingData* CameraData = CameraEntity == nullptr ? nullptr : RENDERER.GetCameraRenderingData(CameraEntity);
	if (CameraData == nullptr || CameraData->GBuffer == nullptr)
		return;

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->PushClipRect(View.Min, View.Max, true);
	if (bShowSceneColors)
	{
		const int Width = static_cast<int>(View.GetWidth());
		const int Height = static_cast<int>(View.GetHeight());
		if (SceneColorsPicture == nullptr || SceneColorsPicture->GetWidth() != Width || SceneColorsPicture->GetHeight() != Height)
		{
			delete SceneColorsPicture;
			SceneColorsPicture = FEEditorCubeTextureRenderer::CreatePicture(Width, Height);
		}

		SHADOW_MAP_RENDERER.RenderSceneColors(ShadowMap, CameraEntity, SceneColorsPicture);
		DrawList->AddImage(SceneColorsPicture->GetColorAttachment()->GetTextureID(), View.Min, View.Max, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
	}

	FECameraComponent& Camera = CameraEntity->GetComponent<FECameraComponent>();
	const glm::mat4 FromSceneToClip = Camera.GetProjectionMatrix() * Camera.GetViewMatrix();
	const auto GetPositionOnScreen = [&](const glm::vec4& PositionInClip) {
		return ImVec2(View.Min.x + (PositionInClip.x / PositionInClip.w * 0.5f + 0.5f) * View.GetWidth(), View.Min.y + (0.5f - PositionInClip.y / PositionInClip.w * 0.5f) * View.GetHeight());
	};

	// Renderer draws only visible parts of lines, here parts behind objects are drawn too, but they are thin.
	for (const FELine& Line : SceneLines)
	{
		glm::vec4 Start = FromSceneToClip * glm::vec4(Line.StartPoint, 1.0f);
		glm::vec4 End = FromSceneToClip * glm::vec4(Line.EndPoint, 1.0f);
		const float Near = Camera.GetNearPlane();
		if (Start.w < Near && End.w < Near)
			continue;

		if (Start.w < Near)
		{
			Start = glm::mix(Start, End, (Near - Start.w) / (End.w - Start.w));
		}
		else if (End.w < Near)
		{
			End = glm::mix(End, Start, (Near - End.w) / (Start.w - End.w));
		}

		DrawList->AddLine(GetPositionOnScreen(Start), GetPositionOnScreen(End), ImGui::ColorConvertFloat4ToU32(ImVec4(Line.Color.x, Line.Color.y, Line.Color.z, 0.45f)));
	}

	const auto RenderSceneMarker = [&](const glm::vec3& ScenePosition, const ImU32 Color, const std::string& Text, const float TextOffset) {
		const glm::vec4 PositionInClip = FromSceneToClip * glm::vec4(ScenePosition, 1.0f);
		if (PositionInClip.w < Camera.GetNearPlane())
			return;

		const ImVec2 PositionOnScreen = GetPositionOnScreen(PositionInClip);
		RenderMarker(DrawList, PositionOnScreen, Color);
		if (!Text.empty())
			RenderPlate(DrawList, Text, ImVec2(PositionOnScreen.x, PositionOnScreen.y + TextOffset));
	};

	if (CurrentPlace.bHasSurface && !CurrentPlace.bLit)
		RenderSceneMarker(CurrentPlace.SurfacePosition, LightRayColor, ShadowMap.bDirectional ? "" : FormatLength(CurrentPlace.SurfaceDistance), -27.0f);

	if (CurrentPlace.bInScene)
		RenderSceneMarker(CurrentPlace.ScenePosition, CurrentPlace.bLit ? LightRayColor : ShadowColor, CurrentPlace.SceneLabel, 27.0f);

	DrawList->PopClipRect();

	if (!bPickInScene || !ImGui::IsWindowHovered() || !View.Contains(ImGui::GetMousePos()))
		return;

	const glm::vec2 MouseInView = glm::vec2(ImGui::GetMousePos().x - View.Min.x, ImGui::GetMousePos().y - View.Min.y) / glm::vec2(View.GetWidth(), View.GetHeight());
	FEGBuffer* GBuffer = CameraData->GBuffer;
	const int PixelX = static_cast<int>(MouseInView.x * GBuffer->Positions->GetWidth());
	const int PixelY = GBuffer->Positions->GetHeight() - 1 - static_cast<int>(MouseInView.y * GBuffer->Positions->GetHeight());

	float Depth = 1.0f;
	FE_GL_ERROR(glGetTextureSubImage(GBuffer->GFrameBuffer->GetDepthAttachment()->GetTextureID(), 0, PixelX, PixelY, 0, 1, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, sizeof(float), &Depth));
	PlaceUnderMouseInScene.bPicked = Depth < 1.0f;
	PlaceUnderMouseInScene.bInScene = true;
	FE_GL_ERROR(glGetTextureSubImage(GBuffer->Positions->GetTextureID(), 0, PixelX, PixelY, 0, 1, 1, 1, GL_RGB, GL_FLOAT, sizeof(glm::vec3), &PlaceUnderMouseInScene.ScenePosition.x));
	FE_GL_ERROR(glGetTextureSubImage(GBuffer->Normals->GetTextureID(), 0, PixelX, PixelY, 0, 1, 1, 1, GL_RGB, GL_FLOAT, sizeof(glm::vec3), &PlaceUnderMouseInScene.SceneNormal.x));

	if (PlaceUnderMouseInScene.bPicked && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
		KeptPlace = PlaceUnderMouseInScene;
}