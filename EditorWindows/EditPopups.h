#pragma once

#include "SelectPopups.h"

class EditMaterialWindow : public FEImGuiWindow
{
	friend class FEEditor;

	SINGLETON_PRIVATE_PART(EditMaterialWindow)

	ImGuiButton* CancelButton;
	ImGuiImageButton* IconButton = nullptr;
	int TextureCount = 0;

	std::vector<std::string> Channels = { "r", "g", "b", "a" };
	int TextureFromListUnderMouse = -1;
	FETexture* TemporaryContainer = nullptr;
	int TextureDestination = -1;

	static FEMaterial* ObjectToWorkWith;

	// ************** Node area **************
	static VisNodeSys::NodeArea* MaterialNodeArea;

	static ImVec2 WindowPosition;
	static ImVec2 NodeGridRelativePosition;
	static ImVec2 MousePositionWhenContextMenuWasOpened;

	static FETexture* TextureForNewNode;
	static void NodeSystemMainContextMenu();
	static void TextureNodeCreationCallback(std::vector<FEObject*> SelectionsResult);
	static void TextureNodeCallback(VisNodeSys::Node* Node, VisNodeSys::NODE_EVENT EventWithNode);
	// ************** Node area END **************
	
	// ************** Drag&Drop **************
	struct NodeAreaTargetCallbackInfo
	{
		FETexture* Texture;
	};
	NodeAreaTargetCallbackInfo DragAndDropCallbackInfo;
	DragAndDropTarget* NodeAreaTarget;

	FEEditorTextureCreatingNode* TextureNode = nullptr;

	static bool DragAndDropNodeAreaTargetCallback(FEObject* Object, void** CallbackInfo);
	// ************** Drag&Drop END **************

	// ************** Scene **************
	FEScene* PreviewScene;
	FEGameModel* PreviewGameModel;
	FEEntity* PreviewEntity;
	FEEntity* PreviewCameraEntity;
	FEEntity* PreviewLightEntity;

	bool bWindowHovered = false;
	bool bCameraOutputHovered = false;
	static void MouseButtonCallback(const int Button, const int Action, int Mods);
	// ************** Scene END **************

	void Stop();

	FEEntity* InjectModelViewCamera(FEScene* Scene);
public:
	SINGLETON_PUBLIC_PART(EditMaterialWindow)

	void Show(FEMaterial* Material);
	void Render() override;
	void Close();
};

#define EDITOR_MATERIAL_WINDOW EditMaterialWindow::GetInstance()