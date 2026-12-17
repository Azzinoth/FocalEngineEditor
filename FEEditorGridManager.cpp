#include "FEEditorGridManager.h"
#include "FEEditor.h"
#include "FEEditorResourceIDs.h"

FEEditorGridManager::FEEditorGridManager() {}

FEEditorGridManager::~FEEditorGridManager() {}

void FEEditorGridManager::InitializeResources()
{
	GridShader = RESOURCE_MANAGER.CreateShader("FEEditorGridShader", RESOURCE_MANAGER.LoadGLSL("Resources//Materials//FE_EditorGrid_VS.glsl").c_str(),
																	 RESOURCE_MANAGER.LoadGLSL("Resources//Materials//FE_EditorGrid_FS.glsl").c_str(),
																	 nullptr,
																	 nullptr,
																	 nullptr,
																	 nullptr,
																	 FEEditorResourceIDs::EditorGridShader);
	RESOURCE_MANAGER.SetTag(GridShader, EDITOR_RESOURCE_TAG);

	FEMaterial* GridMaterial = RESOURCE_MANAGER.CreateMaterial("EditorGrid_Material");
	GridMaterial->Shader = GridShader;
	RESOURCE_MANAGER.SetTag(GridMaterial, EDITOR_RESOURCE_TAG);

	GridGameModel = RESOURCE_MANAGER.CreateGameModel(RESOURCE_MANAGER.GetMesh(FEEngineResourceIDs::PlaneMesh), GridMaterial, "EditorGrid_GameModel");
	RESOURCE_MANAGER.SetTag(GridGameModel, EDITOR_RESOURCE_TAG);

	const Json::Value Settings = EDITOR.GetSettingsSection("Grid");
	if (Settings.isObject())
		bShowGrid = Settings.get("ShowGrid", bShowGrid).asBool();
}

FEEntity* FEEditorGridManager::CreateGridEntity(FEScene* Scene)
{
	FEEntity* NewEntity = Scene->CreateEntity("EditorGrid");
	RESOURCE_MANAGER.SetTag(NewEntity, EDITOR_RESOURCE_TAG);
	// Shader does not use the transform. Scale is tiny, so the grid is never picked by a click in the scene.
	NewEntity->GetComponent<FETransformComponent>().SetScale(glm::vec3(0.0001f));

	NewEntity->AddComponent<FEGameModelComponent>(GridGameModel);
	FEGameModelComponent& GameModelComponent = NewEntity->GetComponent<FEGameModelComponent>();
	GameModelComponent.SetCastShadows(false);
	GameModelComponent.SetReceivingShadows(false);
	// FE_FIX_ME: Grid is rendered after particles and volumes, and they do not write depth, so its lines are drawn on top of them.
	// When materials will have a transparent blend mode with its own render pass, grid should use it and be rendered before particles.
	GameModelComponent.SetIsPostprocessApplied(false);
	return NewEntity;
}

void FEEditorGridManager::Update()
{
	auto SceneIterator = SceneIDToGridEntityID.begin();
	while (SceneIterator != SceneIDToGridEntityID.end())
	{
		if (SCENE_MANAGER.GetSceneByID(SceneIterator->first) == nullptr)
		{
			SceneIterator = SceneIDToGridEntityID.erase(SceneIterator);
		}
		else
		{
			SceneIterator++;
		}
	}

	const std::vector<FEEditorSceneWindow*>& SceneWindows = EDITOR_SCENE_WINDOW_MANAGER.GetAllSceneWindows();
	for (size_t i = 0; i < SceneWindows.size(); i++)
	{
		FEScene* Scene = SceneWindows[i]->GetScene();
		if (Scene == nullptr || !Scene->HasFlag(FESceneFlag::EditorMode))
			continue;

		if (Scene->GetEntity(SceneIDToGridEntityID[Scene->GetID()]) == nullptr)
			SceneIDToGridEntityID[Scene->GetID()] = CreateGridEntity(Scene)->GetID();

		SetGridHiddenInScene(Scene, false);
	}
}

void FEEditorGridManager::SetGridHiddenInScene(FEScene* Scene, const bool bHidden)
{
	auto SceneIterator = SceneIDToGridEntityID.find(Scene->GetID());
	if (SceneIterator == SceneIDToGridEntityID.end())
		return;

	FEEntity* GridEntity = Scene->GetEntity(SceneIterator->second);
	if (GridEntity != nullptr)
		GridEntity->SetComponentVisible(ComponentVisibilityType::GAME_MODEL, bShowGrid && !bHidden);
}

void FEEditorGridManager::RenderGridButton(const char* Name, const ImVec2 Min, const ImVec2 Size)
{
	ImGui::SetCursorScreenPos(Min);
	if (ImGui::InvisibleButton("##GridButton", Size))
	{
		bShowGrid = !bShowGrid;
		Json::Value Settings;
		Settings["ShowGrid"] = bShowGrid;
		EDITOR.SaveSettingsSection("Grid", Settings);
	}
	const bool bHovered = ImGui::IsItemHovered();

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
	ShowToolTip(bShowGrid ? "Hide the grid" : "Show the grid");
	ImGui::PopStyleVar();

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	const ImVec2 Max = ImVec2(Min.x + Size.x, Min.y + Size.y);
	if (bShowGrid)
	{
		DrawList->AddRectFilled(Min, Max, bHovered ? FEEditorStyle::AccentHovered : FEEditorStyle::Accent, 4.0f);
	}
	else
	{
		DrawList->AddRectFilled(Min, Max, bHovered ? FEEditorStyle::ButtonHovered : FEEditorStyle::Button, 4.0f);
		DrawList->AddRect(Min, Max, FEEditorStyle::ButtonBorder, 4.0f);
	}

	const ImU32 Color = bShowGrid ? FEEditorStyle::TextOnAccent : FEEditorStyle::Text;
	const ImVec2 IconCenter = ImVec2(floorf(Name == nullptr ? Min.x + Size.x / 2.0f : Min.x + 22.0f), floorf(Min.y + Size.y / 2.0f));
	for (int i = -1; i <= 1; i++)
	{
		const float Offset = static_cast<float>(i) * 6.0f;
		DrawList->AddRectFilled(ImVec2(IconCenter.x + Offset - 0.75f, IconCenter.y - 9.0f), ImVec2(IconCenter.x + Offset + 0.75f, IconCenter.y + 9.0f), Color);
		DrawList->AddRectFilled(ImVec2(IconCenter.x - 9.0f, IconCenter.y + Offset - 0.75f), ImVec2(IconCenter.x + 9.0f, IconCenter.y + Offset + 0.75f), Color);
	}

	if (Name != nullptr)
		DrawList->AddText(ImVec2(Min.x + 38.0f, Min.y + (Size.y - ImGui::GetFontSize()) / 2.0f), Color, Name);
}

void FEEditorGridManager::RenderAxisIndicator(FEScene* Scene, const ImVec2 Center) const
{
	FEEntity* CameraEntity = CAMERA_SYSTEM.GetMainCamera(Scene);
	if (CameraEntity == nullptr)
		return;

	struct AxisEnd
	{
		glm::vec3 DirectionInView;
		ImU32 Color;
		// Negative end of an axis has no name.
		const char* Name;
	};

	const glm::mat3 ViewRotation = glm::mat3(CameraEntity->GetComponent<FECameraComponent>().GetViewMatrix());
	std::vector<AxisEnd> Ends = {
		{ ViewRotation[0], FEEditorStyle::AxisX, "X" }, { -ViewRotation[0], FEEditorStyle::AxisX, nullptr },
		{ ViewRotation[1], FEEditorStyle::AxisY, "Y" }, { -ViewRotation[1], FEEditorStyle::AxisY, nullptr },
		{ ViewRotation[2], FEEditorStyle::AxisZ, "Z" }, { -ViewRotation[2], FEEditorStyle::AxisZ, nullptr }
	};
	// Ends that are closer to the camera are drawn over the others.
	std::sort(Ends.begin(), Ends.end(), [](const AxisEnd& First, const AxisEnd& Second) { return First.DirectionInView.z < Second.DirectionInView.z; });

	const float AxisLength = 32.0f;
	const float NameFontSize = 15.0f;
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddCircleFilled(Center, AxisIndicatorRadius, IM_COL32(0x16, 0x18, 0x1C, 150));
	for (const AxisEnd& End : Ends)
	{
		const ImVec2 Tip = ImVec2(Center.x + End.DirectionInView.x * AxisLength, Center.y - End.DirectionInView.y * AxisLength);
		if (End.Name == nullptr)
		{
			DrawList->AddCircleFilled(Tip, 5.0f, FEEditorStyle::Panel);
			DrawList->AddCircle(Tip, 5.0f, End.Color);
			continue;
		}

		DrawList->AddLine(Center, Tip, End.Color, 2.5f);
		DrawList->AddCircleFilled(Tip, 9.0f, End.Color);
		RenderTextAt(ImVec2(Tip.x - GetTextWidth(End.Name, NameFontSize) / 2.0f, Tip.y - NameFontSize / 2.0f), FEEditorStyle::Background, End.Name, NameFontSize);
	}
}