#pragma once

#include "../../FEDearImguiWrapper/FEDearImguiWrapper.h"
#include "../../FEEditorDragAndDropManager.h"
#include <functional>

class FEEditorSceneWindow : public FEImGuiWindow
{
	friend class FEEditor;
	friend class FEEditorSceneWindowManager;
private:
	static bool DragAndDropCallBack(FEObject* Object, void** UserData);
protected:
	FEEditorSceneWindow(FEScene* Scene);
	~FEEditorSceneWindow();

	void DeleteSceneAndEditorData();

	 FEScene* Scene = nullptr;
	 FEUUID SceneID;
	 DragAndDropTarget* SceneWindowTarget = nullptr;
	 
	 bool bShouldDockToCentralNode = false;
	 bool bJustAdded = true;
	 bool bFocusRequested = false;
	 bool bWindowHovered = false;

	 bool bSelfContained = true;
	 bool bSceneIsEditable = true;

	 std::vector<FE_OBJECT_TYPE> AcceptedTypes;
	 std::vector<std::string> ToolTipTexts;
	 std::function<bool(FEObject* , void**)> CurrentDragAndDropCallback;
public:
	void Show();
	void Render() override;
	void OnRenderEnd() override;

	glm::vec2 GetSize() const;
	void SetSize(glm::vec2 NewSize);

	FEScene* GetScene() const;
};