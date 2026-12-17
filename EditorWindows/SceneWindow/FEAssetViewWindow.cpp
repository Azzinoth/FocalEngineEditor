#include "FEAssetViewWindow.h"
#include "../../FEEditor.h"

FEAssetViewWindow::FEAssetViewWindow(FEScene* Scene) : FEEditorSceneWindow(Scene)
{
	bSelfContained = false;
	// Asset is looked at, not edited: scene of the window never is the focused one and has no selection and gizmos.
	bSceneIsEditable = false;
}

FEScene* FEAssetViewWindow::CreateViewScene(const std::string& Name)
{
	FEScene* ViewScene = SCENE_MANAGER.CreateScene(Name, FEUUID(), FESceneFlag::Active | FESceneFlag::EditorMode | FESceneFlag::Renderable);
	RESOURCE_MANAGER.SetTag(ViewScene, EDITOR_RESOURCE_TAG);
	return ViewScene;
}

void FEAssetViewWindow::DeleteViewScene()
{
	FEProject* CurrentProject = PROJECT_MANAGER.GetCurrent();
	if (CurrentProject != nullptr)
		CurrentProject->SceneIDToEditorCameraID.erase(SceneID);

	DeleteSceneAndEditorData();
}

FEEntity* FEAssetViewWindow::InjectModelViewCamera()
{
	FEProject* CurrentProject = PROJECT_MANAGER.GetCurrent();
	if (CurrentProject->SceneIDToEditorCameraID.find(Scene->GetID()) != CurrentProject->SceneIDToEditorCameraID.end())
	{
		FEEntity* CameraEntity = Scene->GetEntity(CurrentProject->SceneIDToEditorCameraID[Scene->GetID()]);
		if (CameraEntity != nullptr)
		{
			LOG.Add("FEAssetViewWindow::InjectModelViewCamera: Editor camera already exists in scene " + Scene->GetName(), "FE_LOG_LOADING", FE_LOG_WARNING);
			return nullptr;
		}
		else
		{
			CurrentProject->SceneIDToEditorCameraID.erase(Scene->GetID());
		}
	}

	FEEntity* CameraEntity = nullptr;
	std::vector<FEPrefab*> CameraPrefab = RESOURCE_MANAGER.GetPrefabByName("Model view camera prefab");
	if (CameraPrefab.size() == 0)
	{
		LOG.Add("FEAssetViewWindow::InjectModelViewCamera: Camera prefab not found! Inserting camera manually.", "FE_LOG_LOADING", FE_LOG_WARNING);

		CameraEntity = Scene->CreateEntity("Model view camera");
		CameraEntity->AddComponent<FECameraComponent>();
	}
	else
	{
		FEPrefab* CameraPrefabToUse = CameraPrefab[0];
		std::vector<FEEntity*> AddedEntities = SCENE_MANAGER.InstantiatePrefab(CameraPrefabToUse, Scene, true);
		if (AddedEntities.empty())
		{
			LOG.Add("FEAssetViewWindow::InjectModelViewCamera: Camera prefab was not instantiated correctly. Inserting camera manually.", "FE_LOG_LOADING", FE_LOG_WARNING);

			CameraEntity = Scene->CreateEntity("Model view camera");
			CameraEntity->AddComponent<FECameraComponent>();
		}
		else
		{
			CameraEntity = AddedEntities[0];
		}

		if (CameraEntity == nullptr)
		{
			LOG.Add("FEAssetViewWindow::InjectModelViewCamera: Camera prefab was not instantiated correctly. Inserting camera manually.", "FE_LOG_LOADING", FE_LOG_WARNING);

			CameraEntity = Scene->CreateEntity("Model view camera");
			CameraEntity->AddComponent<FECameraComponent>();
		}
	}

	RESOURCE_MANAGER.SetTag(CameraEntity, EDITOR_RESOURCE_TAG);
	CameraEntity->GetComponent<FECameraComponent>().SetSSAOEnabled(false);
	CAMERA_SYSTEM.SetMainCamera(CameraEntity);

	CurrentProject->SceneIDToEditorCameraID[Scene->GetID()] = CameraEntity->GetID();

	return CameraEntity;
}

void FEAssetViewWindow::SetViewCameraTarget(glm::vec3 Target, const float Distance)
{
	FEEntity* ViewCamera = CAMERA_SYSTEM.GetMainCamera(Scene);
	if (ViewCamera == nullptr || !ViewCamera->HasComponent<FENativeScriptComponent>())
		return;

	// Camera starts at the height of the target. At the height of the grid the whole grid would be seen as one line, so the camera is a little higher.
	if (abs(Target.y) < Distance * 0.04f)
		Target.y = Distance * 0.04f;

	FENativeScriptComponent& CameraScript = ViewCamera->GetComponent<FENativeScriptComponent>();
	CameraScript.SetVariableValue("TargetPosition", Target);
	CameraScript.SetVariableValue("DistanceToModel", Distance);
	// One step of the mouse wheel is about a tenth of the start distance, for an asset of any size. Divisor is odd, so distance never is exactly zero.
	CameraScript.SetVariableValue("MouseWheelSensitivity", Distance / 21.0f);
	CAMERA_SYSTEM.IndividualUpdate(ViewCamera, 0.0);
}

FEEntity* FEAssetViewWindow::AddViewLight(const glm::vec3& Rotation, const float Intensity)
{
	FEEntity* LightEntity = Scene->CreateEntity("Asset view light");
	RESOURCE_MANAGER.SetTag(LightEntity, EDITOR_RESOURCE_TAG);
	LightEntity->AddComponent<FELightComponent>(FE_DIRECTIONAL_LIGHT);
	LightEntity->GetComponent<FETransformComponent>().SetRotation(Rotation);
	LightEntity->GetComponent<FELightComponent>().SetIntensity(Intensity);
	return LightEntity;
}

void FEAssetViewWindow::AddViewSkyDome()
{
	FEEntity* SkyDomeEntity = Scene->CreateEntity("Asset view sky dome");
	RESOURCE_MANAGER.SetTag(SkyDomeEntity, EDITOR_RESOURCE_TAG);
	SkyDomeEntity->GetComponent<FETransformComponent>().SetScale(glm::vec3(100.0f));
	SkyDomeEntity->AddComponent<FESkyDomeComponent>();
}

void FEAssetViewWindow::RenderAxisIndicatorAndGridButton(const ImVec2 LeftBottomCorner)
{
	const float Margin = 14.0f;
	const float Radius = FEEditorGridManager::AxisIndicatorRadius;
	GRID_MANAGER.RenderAxisIndicator(Scene, ImVec2(LeftBottomCorner.x + Margin + Radius, LeftBottomCorner.y - Margin - Radius));

	// Window of an editable scene has the button in its toolbar.
	const ImVec2 ButtonSize = ImVec2(34.0f, 34.0f);
	if (!bSceneIsEditable)
		GRID_MANAGER.RenderGridButton(nullptr, ImVec2(LeftBottomCorner.x + Margin + Radius * 2.0f + 8.0f, LeftBottomCorner.y - Margin - ButtonSize.y), ButtonSize);
}

void FEAssetViewWindow::ShowToolTipWithPadding(const char* Text)
{
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
	ShowToolTip(Text);
	ImGui::PopStyleVar();
}

void FEAssetViewWindow::SetFloatingSizeAndPositionAtStart()
{
	if (!bJustAdded || !bFloatingAtStart)
		return;

	const ImGuiViewport* EditorViewport = ImGui::GetMainViewport();
	Size = ImVec2(EditorViewport->Size.x * FloatingSize, EditorViewport->Size.y * FloatingSize);
	Position = ImVec2(EditorViewport->Pos.x + (EditorViewport->Size.x - Size.x) / 2.0f, EditorViewport->Pos.y + (EditorViewport->Size.y - Size.y) / 2.0f);
	bWasClosedLastFrame = true;
	bShouldDockToCentralNode = false;
	bFocusRequested = true;
	bJustAdded = false;
}

void FEAssetViewWindow::Render()
{
	SetFloatingSizeAndPositionAtStart();
	FEEditorSceneWindow::Render();

	if (!IsVisible() || Scene == nullptr || bSceneIsEditable)
		return;

	// Scene that is not editable never is the focused one, so its camera is not turned by scene window manager.
	FEEntity* ViewCamera = CAMERA_SYSTEM.GetMainCamera(Scene);
	if (ViewCamera != nullptr)
		ViewCamera->GetComponent<FECameraComponent>().SetActive(ImGui::IsWindowHovered() && ImGui::IsMouseDown(ImGuiMouseButton_Right));
}