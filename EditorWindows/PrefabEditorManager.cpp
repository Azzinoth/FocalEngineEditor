#include "PrefabEditorManager.h"
#include "SceneGraphWindow.h"
#include "../FEEditor.h"

FEPrefabSceneEditorWindow::FEPrefabSceneEditorWindow(FEScene* Scene) : FEAssetViewWindow(Scene)
{
	// Prefab is edited in its window.
	bSceneIsEditable = true;

	// Because by default camera is looking at 0,0,0 we need to place "empty" entity at 0,0,0.
	// To ensure that scene AABB would include some entity at 0,0,0.
	FEEntity* EmptyEntity = Scene->CreateEntity("Empty entity");

	FEAABB SceneAABB = Scene->GetSceneAABB([](FEEntity* Entity) -> bool {
		if (Entity->GetTag() == EDITOR_RESOURCE_TAG)
			return false;

		if (Entity->HasComponent<FESkyDomeComponent>())
			return false;

		if (Entity->HasComponent<FECameraComponent>())
			return false;

		return true;
	});

	Scene->DeleteEntity(EmptyEntity);

	InjectModelViewCamera();
	// We want to make sure that distance to model is at least 1.0
	SetViewCameraTarget(glm::vec3(0.0f), std::max(SceneAABB.GetLongestAxisLength() * 2.5f, 1.0f));
	AddViewSkyDome();

	FELightComponent& LightComponent = AddViewLight(glm::vec3(-40.0f, 10.0f, 0.0f), 4.3f)->GetComponent<FELightComponent>();
	// Camera is at its place already, so this AABB includes it.
	SceneAABB = Scene->GetSceneAABB([](FEEntity* Entity) -> bool {
		if (Entity->GetTag() == EDITOR_RESOURCE_TAG && !Entity->HasComponent<FECameraComponent>())
			return false;

		if (Entity->HasComponent<FESkyDomeComponent>())
			return false;

		return true;
	});
	LightComponent.SetShadowCoverage(SceneAABB.GetLongestAxisLength() * 2);
	LightComponent.SetCastShadows(true);

	ApplyButton = new ImGuiButton("Apply");
	ApplyButton->SetSize(ImVec2(140, 24));
	ApplyButton->SetDefaultColor(FEEditorStyle::ToVec4(FEEditorStyle::PrimaryButton));

	CloseButton = new ImGuiButton("Close");
	CloseButton->SetSize(ImVec2(140, 24));
	CloseButton->SetDefaultColor(FEEditorStyle::ToVec4(FEEditorStyle::DangerButton));

	AcceptedTypes.clear();
	AcceptedTypes.push_back(FE_GAMEMODEL);
	ToolTipTexts.clear();
	ToolTipTexts.push_back("Drop to add to scene");
	CurrentDragAndDropCallback = FEPrefabSceneEditorWindow::DragAndDropCallBack;
}

FEPrefabSceneEditorWindow::~FEPrefabSceneEditorWindow()
{
	delete CloseButton;
	DeleteViewScene();

	if (!PREFAB_EDITOR_MANAGER.bClearing)
	{
		auto WindowIterator = PREFAB_EDITOR_MANAGER.PrefabWindows.begin();
		while (WindowIterator != PREFAB_EDITOR_MANAGER.PrefabWindows.end())
		{
			if (WindowIterator->second == this)
			{
				PREFAB_EDITOR_MANAGER.PrefabWindows.erase(WindowIterator);
				break;
			}

			WindowIterator++;
		}
	}
}

void FEPrefabSceneEditorWindow::Render()
{
	FEAssetViewWindow::Render();

	if (!IsVisible())
		return;

	ApplyButton->SetSize(ImVec2(GetWindow()->ContentRegionRect.GetWidth() / 10.0f, GetWindow()->Rect().GetHeight() / 20.0f));
	ApplyButton->SetPosition(ImVec2(5.0f, GetWindow()->Rect().GetHeight() - ApplyButton->GetSize().y - 5.0f));
	ApplyButton->Render();
	if (ApplyButton->IsClicked())
	{
		PREFAB_EDITOR_MANAGER.ApplyModificationsToPrefabScene(this);
	}

	const ImRect Content = GetWindow()->ContentRegionRect;
	RenderAxisIndicatorAndGridButton(ImVec2(Content.Min.x, Content.Max.y - ApplyButton->GetSize().y));

	CloseButton->SetSize(ApplyButton->GetSize());
	CloseButton->SetPosition(ImVec2(GetWindow()->ContentRegionRect.GetWidth() - CloseButton->GetSize().x - 5.0f,
									GetWindow()->Rect().GetHeight() - CloseButton->GetSize().y - 5.0f));
	CloseButton->Render();
	if (CloseButton->IsClicked())
	{
		bUserRequestedClose = true;
		Close();
	}

	FEEditorSceneWindow::OnRenderEnd();
}

bool FEPrefabSceneEditorWindow::DragAndDropCallBack(FEObject* Object, void** UserData)
{
	if (EDITOR.GetFocusedScene() == nullptr)
		return false;

	if (CAMERA_SYSTEM.GetMainCamera(EDITOR.GetFocusedScene()) == nullptr)
		return false;

	if (UserData == nullptr)
		return false;

	FEEditorSceneWindow* EditorSceneWindow = reinterpret_cast<FEEditorSceneWindow*>(UserData);
	if (EditorSceneWindow->GetScene() == nullptr)
		return false;

	if (Object->GetType() == FE_GAMEMODEL)
	{
		FEGameModel* GameModel = RESOURCE_MANAGER.GetGameModel(Object->GetID());

		FETransformComponent& CameraTransformComponent = CAMERA_SYSTEM.GetMainCamera(EDITOR.GetFocusedScene())->GetComponent<FETransformComponent>();
		FECameraComponent& CameraComponent = CAMERA_SYSTEM.GetMainCamera(EDITOR.GetFocusedScene())->GetComponent<FECameraComponent>();

		FEEntity* Entity = EditorSceneWindow->GetScene()->CreateEntity(Object->GetName());
		Entity->AddComponent<FEGameModelComponent>(GameModel);

		SELECTED.SetSelected(Entity);
		PROJECT_MANAGER.GetCurrent()->SetModified(true);

		return true;

	}

	return false;
}

FEPrefabEditorManager::FEPrefabEditorManager()
{
	
}

FEPrefabEditorManager::~FEPrefabEditorManager()
{
	Clear();
}

void FEPrefabEditorManager::Clear()
{
	bClearing = true;

	auto WindowIterator = PrefabWindows.begin();
	while (WindowIterator != PrefabWindows.end())
	{
		delete WindowIterator->second;
		WindowIterator = PrefabWindows.erase(WindowIterator);
	}

	PrefabWindows.clear();
	bClearing = false;
}

void FEPrefabEditorManager::PrepareEditWinow(FEPrefab* Prefab)
{
	if (Prefab->GetScene() == nullptr)
		return;

	// We don't want to open the same prefab scene twice
	if (IsPrefabWindowOpen(Prefab))
		return;

	FEScene* CurrentPrefabScene = SCENE_MANAGER.DuplicateScene(Prefab->GetScene(), "Scene: " + Prefab->GetName(), nullptr, FESceneFlag::Active | FESceneFlag::EditorMode | FESceneFlag::Renderable);
	RESOURCE_MANAGER.SetTag(CurrentPrefabScene, EDITOR_RESOURCE_TAG);

	PrefabWindows[Prefab] = new FEPrefabSceneEditorWindow(CurrentPrefabScene);
	EDITOR.RegisterEditorSceneWindow(PrefabWindows[Prefab]);
}

void FEPrefabEditorManager::CloseWindow(FEPrefab* Prefab)
{
	if (IsPrefabWindowOpen(Prefab))
		PrefabWindows[Prefab]->bUserRequestedClose = true;
}

void FEPrefabEditorManager::ApplyModificationsToPrefabScene(FEPrefabSceneEditorWindow* Window)
{
	FEPrefab* Prefab = nullptr;

	auto WindowIterator = PrefabWindows.begin();
	while (WindowIterator != PrefabWindows.end())
	{
		if (WindowIterator->second == Window)
		{
			Prefab = WindowIterator->first;
			break;
		}

		WindowIterator++;
	}

	if (Prefab == nullptr)
		return;

	FEScene* ModifiedScene = Window->GetScene();
	Prefab->GetScene()->Clear();

	SCENE_MANAGER.ImportSceneAsNode(ModifiedScene, Prefab->GetScene(), Prefab->GetScene()->SceneGraph.GetRoot(), [](FEEntity* EntityToCheck) {
		return !(EntityToCheck->GetTag() == EDITOR_RESOURCE_TAG);
	});

	Prefab->SetDirtyFlag(true);
	PREVIEW_MANAGER.GetPrefabPreview(Prefab->GetID());
}

bool FEPrefabEditorManager::IsPrefabWindowOpen(FEPrefab* Prefab)
{
	return PrefabWindows.find(Prefab) != PrefabWindows.end();
}

bool FEPrefabEditorManager::IsEditorWindowIsPrefabWindow(FEEditorSceneWindow* Window)
{
	auto WindowIterator = PrefabWindows.begin();
	while (WindowIterator != PrefabWindows.end())
	{
		if (WindowIterator->second == Window)
			return true;

		WindowIterator++;
	}

	return false;
}

FEPrefab* FEPrefabEditorManager::GetPrefabFromEditorWindow(FEEditorSceneWindow* Window)
{
	auto WindowIterator = PrefabWindows.begin();
	while (WindowIterator != PrefabWindows.end())
	{
		if (WindowIterator->second == Window)
			return WindowIterator->first;

		WindowIterator++;
	}

	return nullptr;
}