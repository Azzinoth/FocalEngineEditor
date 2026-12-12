#pragma once

#include "SceneWindow/FEAssetViewWindow.h"
#include "../SubSystems/NodeSystem/CustomNodes/FEEditorStandardNodes.h"

class MaterialEditorWindow : public FEAssetViewWindow
{
	FEUUID MaterialID;

	// ************** Node area **************
	VisNodeSys::NodeArea* MaterialNodeArea = nullptr;
	bool bNodeAreaIsBeingDeleted = false;
	bool bAllNodesShouldBePutInView = true;
	ImVec2 MousePositionWhenContextMenuWasOpened = ImVec2(0.0f, 0.0f);

	void CreateNodeArea(FEMaterial* Material);
	void AddNodeAtScreenPosition(VisNodeSys::Node* NewNode, ImVec2 ScreenPosition);
	void OnNodeEvent(VisNodeSys::Node* Node, VisNodeSys::NODE_EVENT EventWithNode);
	void RenderNodeAreaContextMenu();
	void RenderNodeArea(ImRect Area);

	// Selection of a texture is one for the editor, so only one window can wait for it.
	static MaterialEditorWindow* WindowThatWaitsForTextureSelection;
	static void TextureNodeCreationCallback(std::vector<FEObject*> SelectionsResult);
	// ************** Node area END **************

	// ************** Drag&Drop **************
	DragAndDropTarget* NodeAreaTarget = nullptr;
	static bool DragAndDropNodeAreaTargetCallback(FEObject* Object, void** Window);
	// ************** Drag&Drop END **************

	// ************** View **************
	FEGameModel* PreviewGameModel = nullptr;
	FEEntity* PreviewEntity = nullptr;
	int PreviewMeshIndex = 0;
	bool bCameraShouldBePlacedForPreviewMesh = true;
	bool bViewIsSmallPictureOverNodeArea = false;

	void SetPreviewMesh(int NewPreviewMeshIndex);
	void RenderViewToolbar(ImRect Area);
	void RenderView(ImRect Area);
	// ************** View END **************

	~MaterialEditorWindow();
public:
	MaterialEditorWindow(FEMaterial* Material);
	static void Open(FEMaterial* Material);
	void Render() override;
};