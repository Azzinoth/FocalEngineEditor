#include "FEEditorSceneWindowManager.h"
#include "../../FEEditor.h"
#include "../ShadowMapWindow.h"
#include "../../SubSystems/ProjectManagement/FEProject.h"

FEEditorSceneWindowManager::FEEditorSceneWindowManager()
{
	ENGINE.AddOnViewportResizeCallback(OnViewportResize);
}

FEEditorSceneWindowManager::~FEEditorSceneWindowManager() {}

void FEEditorSceneWindowManager::CreateSceneWindow(const FEUUID& SceneID, FEProject* CurrentProject)
{
	FEScene* Scene = SCENE_MANAGER.GetSceneByID(SceneID);
	if (Scene == nullptr)
	{
		LOG.Add("FEEditorSceneWindowManager::CreateSceneWindow: Scene not found.", "EDITOR_SCENE_WINDOW_MANAGER", FE_LOG_ERROR);
		return;
	}

	if (CurrentProject == nullptr)
	{
		CurrentProject = PROJECT_MANAGER.GetCurrent();
		if (CurrentProject == nullptr)
		{
			LOG.Add("FEEditorSceneWindowManager::CreateSceneWindow: No project opened.", "EDITOR_SCENE_WINDOW_MANAGER", FE_LOG_ERROR);
			return;
		}
	}

	Scene->SetFlag(FESceneFlag::Active, true);
	Scene->SetFlag(FESceneFlag::Renderable, true);
	// If scene is not in game mode, then it should be flagged as in editor mode.
	if (!Scene->HasFlag(FESceneFlag::GameMode))
		Scene->SetFlag(FESceneFlag::EditorMode, true);

	FEEditorSceneWindow* NewSceneWindow = new FEEditorSceneWindow(Scene);
	// If it is in game mode, then editor camera is not needed.
	if (!Scene->HasFlag(FESceneFlag::GameMode))
		CurrentProject->InjectEditorCamera(Scene);

	RegisterSceneWindow(NewSceneWindow);
}

void FEEditorSceneWindowManager::RegisterSceneWindow(FEEditorSceneWindow* SceneWindow)
{
	if (SceneWindow == nullptr)
		return;

	SceneWindow->SetVisible(true);
	SceneWindows.push_back(SceneWindow);

	if (SeenScenesID.find(SceneWindow->SceneID) == SeenScenesID.end())
	{
		SeenScenesID[SceneWindow->SceneID] = true;
		SceneWindow->bShouldDockToCentralNode = true;
	}
}

void FEEditorSceneWindowManager::DeleteSceneAndCleanup(const FEUUID& SceneID)
{
	FEScene* SceneToDelete = SCENE_MANAGER.GetSceneByID(SceneID);
	if (SceneToDelete == nullptr)
	{
		LOG.Add("FEEditorSceneWindowManager::DeleteSceneAndCleanup: Scene to delete not found.", "EDITOR_SCENE_WINDOW_MANAGER", FE_LOG_ERROR);
		return;
	}

	FEEditorSceneWindow* SceneWindow = GetSceneWindow(SceneToDelete->GetID());
	if (SceneWindow != nullptr)
	{
		if (FocusedSceneID == SceneToDelete->GetID())
			FocusedSceneID = FEUUID();

		for (size_t i = 0; i < SceneWindows.size(); i++)
		{
			if (SceneWindows[i] == SceneWindow)
			{
				SceneWindows.erase(SceneWindows.begin() + i);
				delete SceneWindow;
				break;
			}
		}
	}

	SELECTED.ClearSceneData(SceneToDelete->GetID());
	GIZMO_MANAGER.ClearSceneData(SceneToDelete->GetID());

	SCENE_MANAGER.DeleteScene(SceneToDelete->GetID());
}

FEEditorSceneWindow* FEEditorSceneWindowManager::GetSceneWindow(const FEUUID& SceneID)
{
	for (size_t i = 0; i < SceneWindows.size(); i++)
	{
		if (SceneWindows[i]->SceneID == SceneID)
			return SceneWindows[i];
	}

	return nullptr;
}

std::vector<FEUUID> FEEditorSceneWindowManager::GetOpenedScenesIDs() const
{
	std::vector<FEUUID> OpenedScenesIDs;
	for (size_t i = 0; i < SceneWindows.size(); i++)
		OpenedScenesIDs.push_back(SceneWindows[i]->SceneID);

	return OpenedScenesIDs;
}

const std::vector<FEEditorSceneWindow*>& FEEditorSceneWindowManager::GetAllSceneWindows() const
{
	return SceneWindows;
}

bool FEEditorSceneWindowManager::SetFocusedScene(FEScene* NewSceneInFocus)
{
	if (NewSceneInFocus == nullptr)
	{
		FocusedSceneID = FEUUID();
		return true;
	}

	BeforeChangeOfFocusedScene(NewSceneInFocus);

	return SetFocusedScene(NewSceneInFocus->GetID());
}

bool FEEditorSceneWindowManager::SetFocusedScene(const FEUUID& NewSceneInFocusID)
{
	if (SCENE_MANAGER.GetSceneByID(NewSceneInFocusID) == nullptr)
	{
		LOG.Add("FEEditorSceneWindowManager::SetFocusedScene: Scene not found.", "EDITOR_SCENE_WINDOW_MANAGER", FE_LOG_ERROR);
		return false;
	}

	if (GetSceneWindow(NewSceneInFocusID) == nullptr)
	{
		LOG.Add("FEEditorSceneWindowManager::SetFocusedScene: Scene window not found.", "EDITOR_SCENE_WINDOW_MANAGER", FE_LOG_ERROR);
		return false;
	}

	FocusedSceneID = NewSceneInFocusID;
	return true;
}

FEScene* FEEditorSceneWindowManager::GetFocusedScene() const
{
	return SCENE_MANAGER.GetSceneByID(FocusedSceneID);
}

FEEditorSceneWindow* FEEditorSceneWindowManager::GetFocusedSceneWindow() const
{
	if (UNIQUE_ID.IsNull(FocusedSceneID))
		return nullptr;

	for (size_t i = 0; i < SceneWindows.size(); i++)
	{
		if (SceneWindows[i]->SceneID == FocusedSceneID)
			return SceneWindows[i];
	}

	return nullptr;
}

bool FEEditorSceneWindowManager::FocusSceneWindow(const FEUUID& SceneID)
{
	FEScene* Scene = SCENE_MANAGER.GetSceneByID(SceneID);
	FEEditorSceneWindow* SceneWindow = GetSceneWindow(SceneID);
	if (Scene == nullptr || SceneWindow == nullptr)
		return false;

	if (!SetFocusedScene(Scene))
		return false;

	SceneWindow->bFocusRequested = true;
	return true;
}

void FEEditorSceneWindowManager::MouseButtonCallback(int Button, int Action, int Mods)
{
	for (size_t i = 0; i < SceneWindows.size(); i++)
		SceneWindows[i]->bWindowHovered = false;

	FEEditorSceneWindow* Focused = GetFocusedSceneWindow();
	if (Focused == nullptr)
		return;

	FEScene* FocusedScene = Focused->GetScene();
	if (FocusedScene == nullptr)
		return;

	if (ImGui::GetCurrentContext()->HoveredWindow != nullptr && Focused->GetWindow() != nullptr)
		Focused->bWindowHovered = ImGui::GetCurrentContext()->HoveredWindow->Name == Focused->GetWindow()->Name;

	FEEntity* CurrentMainCamera = CAMERA_SYSTEM.GetMainCamera(FocusedScene);

	if (ImGui::GetIO().WantCaptureMouse && !Focused->bWindowHovered)
	{
		if (CurrentMainCamera != nullptr)
			CurrentMainCamera->GetComponent<FECameraComponent>().SetActive(false);

		return;
	}

	if (Button == GLFW_MOUSE_BUTTON_2 && Action == GLFW_PRESS)
	{
		if (CurrentMainCamera != nullptr)
			CurrentMainCamera->GetComponent<FECameraComponent>().SetActive(true);
	}
	else if (Button == GLFW_MOUSE_BUTTON_2 && Action == GLFW_RELEASE)
	{
		if (CurrentMainCamera != nullptr)
			CurrentMainCamera->GetComponent<FECameraComponent>().SetActive(false);
	}

	if (Button == GLFW_MOUSE_BUTTON_1 && Action == GLFW_PRESS && Focused->bWindowHovered)
	{
		bool bEditingTerrain = false;
		if (SELECTED.GetSelected(FocusedScene) != nullptr && SELECTED.GetSelected(FocusedScene)->HasComponent<FETerrainComponent>())
			bEditingTerrain = TERRAIN_SYSTEM.GetBrushMode() != FE_TERRAIN_BRUSH_NONE;

		if (!bEditingTerrain && !ShadowMapWindowObject.IsPickingInScene(FocusedScene))
		{
			FESelectionData* CurrentSelectionData = SELECTED.GetSceneData(FocusedScene->GetID());
			if (CurrentSelectionData != nullptr)
			{
				SELECTED.DetermineEntityUnderMouse(EDITOR.GetMouseX(), EDITOR.GetMouseY(), FocusedScene);
				CurrentSelectionData->CheckForSelectionisNeeded = true;
			}
		}
	}

	if (Button == GLFW_MOUSE_BUTTON_1 && Action == GLFW_RELEASE)
		GIZMO_MANAGER.DeactivateAllGizmo(FocusedScene);
}

void FEEditorSceneWindowManager::KeyButtonCallback(int Key, int Scancode, int Action, int Mods)
{
	FEEditorSceneWindow* Focused = GetFocusedSceneWindow();
	if (Focused == nullptr)
		return;

	FEScene* FocusedScene = Focused->GetScene();
	if (FocusedScene == nullptr)
		return;

	FESelectionData* CurrentSelectionData = SELECTED.GetSceneData(FocusedScene->GetID());
	if (!ImGui::GetIO().WantCaptureKeyboard && Key == GLFW_KEY_DELETE)
	{
		if (SELECTED.GetSelected(FocusedScene) != nullptr)
		{
			if (CurrentSelectionData->InstancedSubObjectIndexSelected != -1 && SELECTED.GetSelected(FocusedScene)->HasComponent<FEInstancedComponent>())
			{
				INSTANCED_RENDERING_SYSTEM.DeleteIndividualInstance(SELECTED.GetSelected(FocusedScene), CurrentSelectionData->InstancedSubObjectIndexSelected);
			}
			else
			{
				FocusedScene->DeleteEntity(SELECTED.GetSelected(FocusedScene));
			}

			SELECTED.Clear(FocusedScene);
			PROJECT_MANAGER.GetCurrent()->SetModified(true);
		}
	}

	if (!ImGui::GetIO().WantCaptureKeyboard && Mods == GLFW_MOD_CONTROL && Key == GLFW_KEY_C && Action == GLFW_RELEASE)
	{
		if (SELECTED.GetSelected(FocusedScene) != nullptr)
			EDITOR.SetSceneEntityIDInClipboard(SELECTED.GetSelected(FocusedScene)->GetID());
	}

	if (!ImGui::GetIO().WantCaptureKeyboard && (Key == GLFW_KEY_RIGHT_SHIFT || Key == GLFW_KEY_LEFT_SHIFT) && Action == GLFW_RELEASE)
	{
		FEGizmoSceneData* GizmoSceneData = GIZMO_MANAGER.GetSceneData(FocusedScene->GetID());
		int NewState = GizmoSceneData->GizmosState + 1;
		if (NewState > 2)
			NewState = 0;
		GIZMO_MANAGER.UpdateGizmoState(NewState, FocusedScene);
	}
}

void FEEditorSceneWindowManager::MouseMoveCallback(double Xpos, double Ypos, double LastXpos, double LastYpos)
{
	FEEditorSceneWindow* Focused = GetFocusedSceneWindow();
	if (Focused == nullptr)
		return;

	FEScene* FocusedScene = Focused->GetScene();
	if (FocusedScene == nullptr)
		return;

	if (SELECTED.GetSelected(FocusedScene) == nullptr)
		return;

	if (SELECTED.GetSelected(FocusedScene)->HasComponent<FETerrainComponent>())
	{
		if (TERRAIN_SYSTEM.GetBrushMode() != FE_TERRAIN_BRUSH_NONE)
			return;
	}

	GIZMO_MANAGER.MouseMove(LastXpos, LastYpos, Xpos, Ypos, FocusedScene);
}

void FEEditorSceneWindowManager::BeforeChangeOfFocusedScene(FEScene* NewSceneInFocus)
{
	if (!UNIQUE_ID.IsNull(FocusedSceneID) && NewSceneInFocus != GetFocusedScene())
	{
		SELECTED.Clear(GetFocusedScene());
		GIZMO_MANAGER.HideAllGizmo(GetFocusedScene());
	}
}

void FEEditorSceneWindowManager::Clear()
{
	for (size_t i = 0; i < SceneWindows.size(); i++)
		delete SceneWindows[i];
	SceneWindows.clear();
	SeenScenesID.clear();
	FocusedSceneID = FEUUID();
}

void FEEditorSceneWindowManager::RemoveUserClosedWindows()
{
	// Closing a game mode window stops game mode, that deletes the window together with its scene.
	for (size_t i = 0; i < SceneWindows.size(); i++)
	{
		FEScene* WindowScene = SceneWindows[i]->GetScene();
		if (SceneWindows[i]->GetUserRequestedClose() && WindowScene != nullptr && WindowScene->HasFlag(FESceneFlag::GameMode))
		{
			EDITOR.SetGameMode(false);
			break;
		}
	}

	for (size_t i = 0; i < SceneWindows.size(); i++)
	{
		if (!SceneWindows[i]->GetUserRequestedClose())
			continue;

		if (FocusedSceneID == SceneWindows[i]->SceneID)
		{
			FocusedSceneID = FEUUID();
			for (size_t j = 0; j < SceneWindows.size(); j++)
			{
				if (SceneWindows[j] != SceneWindows[i])
				{
					SetFocusedScene(SceneWindows[j]->SceneID);
					break;
				}
			}
		}

		const FEUUID ClosedSceneID = SceneWindows[i]->SceneID;
		delete SceneWindows[i];
		SceneWindows.erase(SceneWindows.begin() + i);
		i--;

		FEScene* ClosedScene = SCENE_MANAGER.GetSceneByID(ClosedSceneID);
		if (ClosedScene != nullptr)
		{
			ClosedScene->SetFlag(FESceneFlag::Renderable, false);
			ClosedScene->SetFlag(FESceneFlag::EditorMode, false);
		}
	}
}

void FEEditorSceneWindowManager::Update()
{
	RemoveUserClosedWindows();

	const auto& SceneWindows = GetAllSceneWindows();
	for (size_t i = 0; i < SceneWindows.size(); i++)
	{
		FEScene* WindowScene = SceneWindows[i]->GetScene();
		if (WindowScene == nullptr || WindowScene != GetFocusedScene())
			continue;

		FESelectionData* SelectionData = SELECTED.GetSceneData(WindowScene->GetID());
		const bool bSceneWasClicked = SelectionData != nullptr && SelectionData->CheckForSelectionisNeeded;

		const int ObjectIndex = SELECTED.GetIndexOfObjectUnderMouse(EDITOR.GetMouseX(), EDITOR.GetMouseY(), WindowScene);
		if (ObjectIndex >= 0 && GIZMO_MANAGER.WasSelected(ObjectIndex, WindowScene))
			continue;

		FEEntity* OwnerOfClickedIcon = bSceneWasClicked ? SCENE_ICON_MANAGER.GetOwnerOfIconUnderMouse(WindowScene) : nullptr;
		if (OwnerOfClickedIcon != nullptr)
		{
			SELECTED.SetSelected(OwnerOfClickedIcon);
		}
		else if (ObjectIndex >= 0)
		{
			SELECTED.SetSelectedByIndex(ObjectIndex, WindowScene);
		}
	}
}

void FEEditorSceneWindowManager::OnViewportResize(FEUUID ViewportID)
{
	if (PROJECT_MANAGER.GetCurrent() == nullptr)
		return;

	auto SceneWindows = EDITOR_SCENE_WINDOW_MANAGER.GetAllSceneWindows();
	for (size_t i = 0; i < SceneWindows.size(); i++)
	{
		FEProject* CurrentProject = PROJECT_MANAGER.GetCurrent();
		if (CurrentProject == nullptr)
			return;

		FEScene* WindowScene = SceneWindows[i]->GetScene();
		if (WindowScene == nullptr)
			continue;

		FEEntity* CameraEntity = nullptr;
		if (WindowScene->HasFlag(FESceneFlag::EditorMode))
		{
			FEUUID EditorCameraID = CurrentProject->GetEditorCameraIDBySceneID(WindowScene->GetID());
			CameraEntity = WindowScene->GetEntity(EditorCameraID);
		}
		else if (WindowScene->HasFlag(FESceneFlag::GameMode))
		{
			CameraEntity = CAMERA_SYSTEM.GetMainCamera(WindowScene);
		}

		if (CameraEntity == nullptr)
			continue;

		FECameraComponent& CameraComponent = CameraEntity->GetComponent<FECameraComponent>();
		if (CameraComponent.GetViewport()->GetID() == ViewportID)
		{
			SELECTED.UpdateResources(WindowScene);
		}
	}
}