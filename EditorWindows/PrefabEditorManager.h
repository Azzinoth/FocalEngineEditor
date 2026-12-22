#pragma once

#include "CombineChannelsToTexturePopUp.h"
#include "SceneWindow/FEAssetViewWindow.h"

class FEPrefabSceneEditorWindow : public FEAssetViewWindow
{
	friend class FEPrefabEditorManager;

	~FEPrefabSceneEditorWindow();

	ImGuiButton* CloseButton = nullptr;
	ImGuiButton* ApplyButton = nullptr;

	static bool DragAndDropCallBack(FEObject* Object, void** UserData);
public:
	FEPrefabSceneEditorWindow(FEScene* Scene);
	void Render() override;
};

class FEPrefabEditorManager
{
	friend class FEEditor;
	friend class FEPrefabSceneEditorWindow;

	SINGLETON_PRIVATE_PART(FEPrefabEditorManager)

	std::unordered_map<FEPrefab*, FEPrefabSceneEditorWindow*> PrefabWindows;
	bool bClearing = false;

	void ApplyModificationsToPrefabScene(FEPrefabSceneEditorWindow* Window);
public:
	SINGLETON_PUBLIC_PART(FEPrefabEditorManager)

	void PrepareEditWinow(FEPrefab* Prefab);
	void CloseWindow(FEPrefab* Prefab);
	void Clear();

	bool IsPrefabWindowOpen(FEPrefab* Prefab);
	bool IsEditorWindowIsPrefabWindow(FEEditorSceneWindow* Window);

	FEPrefab* GetPrefabFromEditorWindow(FEEditorSceneWindow* Window);
};

#define PREFAB_EDITOR_MANAGER FEPrefabEditorManager::GetInstance()