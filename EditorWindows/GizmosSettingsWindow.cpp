#include "GizmosSettingsWindow.h"
#include "../FEEditor.h"

GizmosSettingsWindow::GizmosSettingsWindow()
{
	Flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground;
	BorderSize = 0.0f;
	Padding = glm::vec2(0.0f);
}

void GizmosSettingsWindow::Show()
{
	const std::string TemporaryCaption = "##GizmosSettingsWindow";
	strcpy_s(Caption, TemporaryCaption.size() + 1, TemporaryCaption.c_str());
	FEImGuiWindow::Show();
}

// Icons are drawn with shapes, so they take any color. Center should be on a pixel border.
static void RenderGizmoIcon(ImDrawList* DrawList, const int GizmoState, const ImVec2 Center, const ImU32 Color)
{
	const float HalfSize = 8.0f;
	const float LineThickness = 2.0f;

	if (GizmoState == TRANSFORM_GIZMOS)
	{
		const float HalfThickness = LineThickness / 2.0f;
		const float ArrowHalfWidth = 4.0f;
		DrawList->AddRectFilled(ImVec2(Center.x - HalfSize, Center.y - HalfThickness), ImVec2(Center.x + HalfSize, Center.y + HalfThickness), Color);
		DrawList->AddRectFilled(ImVec2(Center.x - HalfThickness, Center.y - HalfSize), ImVec2(Center.x + HalfThickness, Center.y + HalfSize), Color);

		const ImVec2 Directions[] = { ImVec2(1.0f, 0.0f), ImVec2(0.0f, 1.0f), ImVec2(-1.0f, 0.0f), ImVec2(0.0f, -1.0f) };
		for (const ImVec2& Direction : Directions)
		{
			const ImVec2 Side = ImVec2(-Direction.y, Direction.x);
			const ImVec2 Tip = ImVec2(Center.x + Direction.x * (HalfSize + 3.0f), Center.y + Direction.y * (HalfSize + 3.0f));
			const ImVec2 Base = ImVec2(Center.x + Direction.x * (HalfSize - 1.0f), Center.y + Direction.y * (HalfSize - 1.0f));
			DrawList->AddTriangleFilled(Tip, ImVec2(Base.x + Side.x * ArrowHalfWidth, Base.y + Side.y * ArrowHalfWidth), ImVec2(Base.x - Side.x * ArrowHalfWidth, Base.y - Side.y * ArrowHalfWidth), Color);
		}
	}
	else if (GizmoState == SCALE_GIZMOS)
	{
		const float Extent = HalfSize + 1.0f;
		const float SmallBoxSize = 7.0f;
		const ImU32 OutlineColor = (Color & ~IM_COL32_A_MASK) | (static_cast<ImU32>(96) << IM_COL32_A_SHIFT);
		DrawList->AddRect(ImVec2(Center.x - Extent, Center.y - Extent), ImVec2(Center.x + Extent, Center.y + Extent), OutlineColor, 1.0f);
		DrawList->AddRectFilled(ImVec2(Center.x - Extent, Center.y + Extent - SmallBoxSize), ImVec2(Center.x - Extent + SmallBoxSize, Center.y + Extent), Color, 1.0f);

		const ImVec2 Tip = ImVec2(Center.x + Extent, Center.y - Extent);
		DrawList->PathLineTo(ImVec2(Center.x - Extent + SmallBoxSize + 1.5f, Center.y + Extent - SmallBoxSize - 1.5f));
		DrawList->PathLineTo(ImVec2(Tip.x - 3.0f, Tip.y + 3.0f));
		DrawList->PathStroke(Color, ImDrawFlags_None, LineThickness);
		DrawList->AddTriangleFilled(Tip, ImVec2(Tip.x, Tip.y + 6.5f), ImVec2(Tip.x - 6.5f, Tip.y), Color);
	}
	else if (GizmoState == ROTATE_GIZMOS)
	{
		DrawList->PathArcTo(Center, HalfSize, 0.15f * IM_PI, 1.5f * IM_PI, 24);
		DrawList->PathStroke(Color, ImDrawFlags_None, LineThickness);
		DrawList->AddTriangleFilled(ImVec2(Center.x + 5.5f, Center.y - HalfSize), ImVec2(Center.x, Center.y - HalfSize + 4.0f), ImVec2(Center.x, Center.y - HalfSize - 4.0f), Color);
		DrawList->AddCircleFilled(Center, 1.8f, Color);
	}
}

static const float SpacingBetweenButtons = 10.0f;

static float GetGridButtonWidth()
{
	return ceilf(38.0f + ImGui::CalcTextSize("Grid").x + 12.0f);
}

static float GetSceneIconsButtonWidth()
{
	const float SidePadding = 12.0f;
	const float IconSize = 20.0f;
	const float IconToNameSpacing = 6.0f;
	const float NameToArrowSpacing = 8.0f;
	const float ArrowWidth = 9.0f;
	return ceilf(SidePadding + IconSize + IconToNameSpacing + ImGui::CalcTextSize("Icons").x + NameToArrowSpacing + ArrowWidth + SidePadding);
}

static void RenderSceneIconsSettingsButton(const float Height)
{
	const float Width = GetSceneIconsButtonWidth();
	const ImVec2 Min = ImGui::GetCursorScreenPos();
	const ImVec2 Max = ImVec2(Min.x + Width, Min.y + Height);
	const bool bListIsOpen = ImGui::IsPopupOpen("##SceneIconsList");
	if (ImGui::InvisibleButton("##SceneIconsButton", ImVec2(Width, Height)))
		ImGui::OpenPopup("##SceneIconsList");
	const bool bHovered = ImGui::IsItemHovered();

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
	ShowToolTip("Icons of lights, cameras and particles in the scene");
	ImGui::PopStyleVar();

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, Max, bHovered ? FEEditorStyle::ButtonHovered : FEEditorStyle::Button, 4.0f);
	DrawList->AddRect(Min, Max, bListIsOpen ? FEEditorStyle::Accent : FEEditorStyle::ButtonBorder, 4.0f);

	const float CenterY = floorf(Min.y + Height / 2.0f);
	const ImVec2 EyeMin = ImVec2(Min.x + 12.0f, CenterY - 10.0f);
	DrawList->AddImage(SCENE_GRAPH_WINDOW.GetVisibilityIcon(SCENE_ICON_MANAGER.bShowIcons)->GetTextureID(), EyeMin, ImVec2(EyeMin.x + 20.0f, EyeMin.y + 20.0f), ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
					   SCENE_ICON_MANAGER.bShowIcons ? FEEditorStyle::Text : FEEditorStyle::TextDisabled);
	DrawList->AddText(ImVec2(EyeMin.x + 20.0f + 6.0f, Min.y + (Height - ImGui::GetFontSize()) / 2.0f), FEEditorStyle::Text, "Icons");
	const ImVec2 ArrowCenter = ImVec2(Max.x - 12.0f - 4.5f, CenterY + 1.0f);
	DrawList->AddTriangleFilled(ImVec2(ArrowCenter.x - 4.5f, ArrowCenter.y - 3.0f), ImVec2(ArrowCenter.x + 4.5f, ArrowCenter.y - 3.0f), ImVec2(ArrowCenter.x, ArrowCenter.y + 3.0f), FEEditorStyle::TextMuted);

	ImGui::SetNextWindowPos(ImVec2(Min.x, Max.y + 4.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 8.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.0f);
	if (ImGui::BeginPopup("##SceneIconsList"))
	{
		bool bSettingsChanged = ImGui::Checkbox("Show icons", &SCENE_ICON_MANAGER.bShowIcons);
		ImGui::Separator();

		ImGui::BeginDisabled(!SCENE_ICON_MANAGER.bShowIcons);
		for (size_t i = 0; i < SCENE_ICON_MANAGER.Groups.size(); i++)
		{
			FEEditorSceneIconManager::IconGroup& Group = SCENE_ICON_MANAGER.Groups[i];
			bSettingsChanged |= ImGui::Checkbox(("##" + Group.Name).c_str(), &Group.bShown);
			ImGui::SameLine();

			const float GroupIconSize = 22.0f;
			const ImVec2 GroupIconMin = ImVec2(ImGui::GetCursorScreenPos().x, floorf(ImGui::GetCursorScreenPos().y + (ImGui::GetFrameHeight() - GroupIconSize) / 2.0f));
			FETexture* GroupIcon = SCENE_GRAPH_WINDOW.GetComponentIcon(*Group.ComponentType);
			if (GroupIcon != nullptr)
			{
				ImGui::GetWindowDrawList()->AddImage(GroupIcon->GetTextureID(), GroupIconMin, ImVec2(GroupIconMin.x + GroupIconSize, GroupIconMin.y + GroupIconSize), ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
													 SCENE_ICON_MANAGER.bShowIcons && Group.bShown ? FEEditorStyle::GetComponentColor(*Group.ComponentType) : FEEditorStyle::TextDisabled);
			}

			ImGui::Dummy(ImVec2(GroupIconSize, ImGui::GetFrameHeight()));
			ImGui::SameLine();
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(Group.Name.c_str());
		}

		ImGui::Separator();
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("Size");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(170.0f);
		ImGui::SliderFloat("##SceneIconSize", &SCENE_ICON_MANAGER.IconSizeInPixels, FEEditorSceneIconManager::MinIconSizeInPixels, FEEditorSceneIconManager::MaxIconSizeInPixels, "%.0f px", ImGuiSliderFlags_AlwaysClamp);
		// Size is saved when the slider is released, not on every step of a drag.
		bSettingsChanged |= ImGui::IsItemDeactivatedAfterEdit();
		bSettingsChanged |= ImGui::Checkbox("Always on top", &SCENE_ICON_MANAGER.bIconsAreOnTop);
		ImGui::EndDisabled();

		if (bSettingsChanged)
			SCENE_ICON_MANAGER.SaveSettings();

		ImGui::EndPopup();
	}

	ImGui::PopStyleVar(3);
	ImGui::SameLine(0.0f, SpacingBetweenButtons);
}

void GizmosSettingsWindow::Render()
{
	if (!IsVisible())
		return;

	FEScene* CurrentScene = EDITOR.GetFocusedScene();
	if (CurrentScene == nullptr)
		return;

	FEGizmoSceneData* GizmoSceneData = GIZMO_MANAGER.GetSceneData(CurrentScene->GetID());
	if (GizmoSceneData == nullptr)
		return;

	struct GizmoMode
	{
		int State;
		const char* Name;
		const char* ToolTip;
	};

	const GizmoMode Modes[] = {
		{ TRANSFORM_GIZMOS, "Move", "Translate objects. key = shift" },
		{ SCALE_GIZMOS, "Scale", "Scale objects. key = shift" },
		{ ROTATE_GIZMOS, "Rotate", "Rotate objects. key = shift" }
	};
	const int ModeCount = 3;

	const float Height = 34.0f;
	const float IconAreaSize = 22.0f;
	const float SidePadding = 12.0f;
	const float IconToNameSpacing = 6.0f;

	float Widths[ModeCount] = {};
	float TotalWidth = 0.0f;
	for (int i = 0; i < ModeCount; i++)
	{
		Widths[i] = ceilf(SidePadding + IconAreaSize + IconToNameSpacing + ImGui::CalcTextSize(Modes[i].Name).x + SidePadding + 2.0f);
		TotalWidth += Widths[i];
	}
	Size = ImVec2(GetGridButtonWidth() + SpacingBetweenButtons + GetSceneIconsButtonWidth() + SpacingBetweenButtons + TotalWidth, Height);

	// Top right corner of the window of focused scene, below its tab.
	FEEditorSceneWindow* SceneWindow = EDITOR_SCENE_WINDOW_MANAGER.GetSceneWindow(CurrentScene->GetID());
	if (SceneWindow != nullptr && SceneWindow->GetWindow() != nullptr)
	{
		// Tab of the scene is behind another tab.
		if (SceneWindow->GetWindow()->Hidden)
			return;

		const ImRect SceneArea = SceneWindow->GetWindow()->InnerRect;
		Position = ImVec2(floorf(SceneArea.Max.x - Size.x - 10.0f), floorf(SceneArea.Min.y + 10.0f));
		ImGui::SetNextWindowPos(Position);
	}

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	FEImGuiWindow::Render();

	GRID_MANAGER.RenderGridButton("Grid", ImGui::GetCursorScreenPos(), ImVec2(GetGridButtonWidth(), Height));
	ImGui::SameLine(0.0f, SpacingBetweenButtons);
	RenderSceneIconsSettingsButton(Height);

	int ClickedState = -1;
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	for (int i = 0; i < ModeCount; i++)
	{
		const bool bSelected = GizmoSceneData->GizmosState == Modes[i].State;
		ImDrawFlags RoundFlags = ImDrawFlags_RoundCornersNone;
		if (i == 0)
		{
			RoundFlags = ImDrawFlags_RoundCornersLeft;
		}
		else if (i == ModeCount - 1)
		{
			RoundFlags = ImDrawFlags_RoundCornersRight;
		}

		const ImVec2 Min = ImGui::GetCursorScreenPos();
		const ImVec2 Max = ImVec2(Min.x + Widths[i], Min.y + Height);
		if (ImGui::InvisibleButton(Modes[i].Name, ImVec2(Widths[i], Height)))
			ClickedState = Modes[i].State;
		const bool bHovered = ImGui::IsItemHovered();
		ShowToolTip(Modes[i].ToolTip);

		ImU32 Fill = bHovered ? FEEditorStyle::ButtonHovered : FEEditorStyle::Button;
		if (bSelected)
			Fill = FEEditorStyle::Accent;

		const ImU32 ContentColor = bSelected ? FEEditorStyle::TextOnAccent : FEEditorStyle::Text;
		DrawList->AddRectFilled(Min, Max, Fill, 4.0f, RoundFlags);
		if (!bSelected)
			DrawList->AddRect(Min, Max, FEEditorStyle::ButtonBorder, 4.0f, 1.0f, RoundFlags);

		RenderGizmoIcon(DrawList, Modes[i].State, ImVec2(floorf(Min.x + SidePadding + IconAreaSize / 2.0f), floorf(Min.y + Height / 2.0f)), ContentColor);
		DrawList->AddText(ImVec2(Min.x + SidePadding + IconAreaSize + IconToNameSpacing, Min.y + (Height - ImGui::GetFontSize()) / 2.0f), ContentColor, Modes[i].Name);

		if (i < ModeCount - 1)
			ImGui::SameLine(0.0f, 0.0f);
	}

	FEImGuiWindow::OnRenderEnd();
	ImGui::PopStyleVar(2);

	if (ClickedState != -1 && ClickedState != GizmoSceneData->GizmosState)
		GIZMO_MANAGER.UpdateGizmoState(ClickedState, CurrentScene);
}
