#pragma once

#include "ProjectWasModifiedPopUp.h"
#include "TreeView.h"
#include "FocalEngineBackend.h"

class FEEditorSceneGraphWindow
{
    friend class FEEditor;
    SINGLETON_PRIVATE_PART(FEEditorSceneGraphWindow)

    bool bVisible = true;

	FETexture* GameModelSceneGraphIcon = nullptr;
    FETexture* EntityIcon = nullptr;
    FETexture* InstancedEntityIcon = nullptr;
    FETexture* PrefabSceneGraphIcon = nullptr;
    FETexture* DirectionalLightIcon = nullptr;
    FETexture* SpotLightIcon = nullptr;
	FETexture* SkyDomeIcon = nullptr;
    FETexture* PointLightIcon = nullptr;
    FETexture* TerrainIcon = nullptr;
    FETexture* CameraIcon = nullptr;
	FETexture* LineIcon = nullptr;
	FETexture* VirtualUIIcon = nullptr;
	FETexture* PointCloudIcon = nullptr;
	FETexture* NativeScriptIcon = nullptr;
	FETexture* VolumeIcon = nullptr;
	FETexture* ParticleIcon = nullptr;
	FETexture* TagIcon = nullptr;

    FETexture* VisibilityOnIcon = nullptr;
    FETexture* VisibilityOffIcon = nullptr;

	bool bLastFrameWasInvisible = true;

    // Drag and drop
    std::unordered_map <int64_t, DragAndDropTarget*> SceneNodeDragAndDropTargets;
    DragAndDropTarget* GetSceneNodeDragAndDropTarget(FENaiveSceneGraphNode* NodeToFind);

    bool bSceneNodeTargetsDirty = true;
    static bool SceneNodeDragAndDropCallback(FEObject* Object, void** SceneNodeTarget)
    {
        if (Object == nullptr || SceneNodeTarget == nullptr ||  Object->GetType() != FE_SCENE_GRAPH_NODE)
			return false;
		
        FENaiveSceneGraphNode* NodeTarget = reinterpret_cast<FENaiveSceneGraphNode*>(SceneNodeTarget);
		FENaiveSceneGraphNode* SceneEntity = reinterpret_cast<FENaiveSceneGraphNode*>(Object);

        FEScene* CurrentScene = SceneEntity->GetEntity()->GetParentScene();
        return CurrentScene->SceneGraph.MoveNode(SceneEntity->GetID(), NodeTarget->GetID());
    }

    // Rendering and initialization.
    void Render();
    void Clear();
    void InitializeResources();

    SceneGraphUI::TreeView* SceneGraphUI = nullptr;
	FESceneGraphBackend* SceneGraphBackend = nullptr;
	FEUUID LastFrameRootNodeID;
	FEUUID LastFrameSelectedEntityID;
    static void OnNodeClicked(SceneGraphUI::NodeHandle Node, ImGuiMouseButton_ MouseButton);
    static bool IsSelected(SceneGraphUI::NodeHandle Node);
    static std::string GetDisplayedName(SceneGraphUI::NodeHandle Node);
	static void OnNodeHovered(SceneGraphUI::NodeHandle Node);
	static void AfterNodeRender(SceneGraphUI::NodeHandle Node);
    static void ContextMenuRenderingFunction(SceneGraphUI::NodeHandle Node);
	static void RenameNodeFunction(SceneGraphUI::NodeHandle Node, std::string NewName);

    SceneGraphUI::NodeWidget TagIndicator;
    SceneGraphUI::NodeWidget CameraComponentIndicator;
    SceneGraphUI::NodeWidget LightComponentIndicator;
    SceneGraphUI::NodeWidget GameModelComponentIndicator;
    SceneGraphUI::NodeWidget TerrainComponentIndicator;
    SceneGraphUI::NodeWidget InstancedEntityComponentIndicator;
    SceneGraphUI::NodeWidget PrefabSceneGraphIndicator;
    SceneGraphUI::NodeWidget SkyDomeComponentIndicator;
    SceneGraphUI::NodeWidget LineComponentIndicator;
    SceneGraphUI::NodeWidget VirtualUIComponentIndicator;
    SceneGraphUI::NodeWidget PointCloudComponentIndicator;
    SceneGraphUI::NodeWidget NativeScriptComponentIndicator;
    SceneGraphUI::NodeWidget VolumeComponentIndicator;
    SceneGraphUI::NodeWidget ParticleComponentIndicator;

    SceneGraphUI::NodeWidget VisibilityToggleWidget;
public:
    SINGLETON_PUBLIC_PART(FEEditorSceneGraphWindow)

    SceneGraphUI::TreeView* GetSceneGraphUI() const;
    FETexture* GetComponentIcon(const std::type_info& ComponentType) const;
    FETexture* GetLightIcon(FE_LIGHT_TYPE LightType) const;
    FETexture* GetVisibilityIcon(bool bVisible) const;
};

#define SCENE_GRAPH_WINDOW FEEditorSceneGraphWindow::GetInstance()