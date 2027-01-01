#include "SceneGraphWindow.h"
#include "../FEEditor.h"
using namespace SceneGraphUI;

static bool HasTag(FEEntity* Entity)
{
	return Entity != nullptr && Entity->HasComponent<FETagComponent>() && !Entity->GetComponent<FETagComponent>().GetTag().empty();
}

FEEditorSceneGraphWindow::FEEditorSceneGraphWindow()
{
	SceneGraphBackend = new FESceneGraphBackend();
	SceneGraphUI = new TreeView(SceneGraphBackend);
	SceneGraphUI->SetBackgroundColor(FEEditorStyle::ToVec4(FEEditorStyle::Background));
	SceneGraphUI->SetNodeBackgroundColors(FEEditorStyle::ToVec4(FEEditorStyle::Panel), FEEditorStyle::ToVec4(FEEditorStyle::Card));
	SceneGraphUI->SetConnectorLineColor(FEEditorStyle::ToVec4(FEEditorStyle::ButtonBorder));
	SceneGraphUI->SetSelectedNodeConnectorLineColor(FEEditorStyle::ToVec4(FEEditorStyle::Accent));
	SceneGraphUI->AddHiddenEntityTag(EDITOR_RESOURCE_TAG);

	SceneGraphUI->AddOnNodeClickedCallback(FEEditorSceneGraphWindow::OnNodeClicked);
	SceneGraphUI->SetNodeSelectionPredicate(FEEditorSceneGraphWindow::IsSelected);
	SceneGraphUI->SetNodeDisplayNameProvider(FEEditorSceneGraphWindow::GetDisplayedName);
	SceneGraphUI->AddOnNodeHoveredCallback(FEEditorSceneGraphWindow::OnNodeHovered);
	SceneGraphUI->AddAfterNodeRenderCallback(FEEditorSceneGraphWindow::AfterNodeRender);
	SceneGraphUI->SetContextMenuRenderingFunction(FEEditorSceneGraphWindow::ContextMenuRenderingFunction);
	SceneGraphUI->SetRenameNodeFunction(FEEditorSceneGraphWindow::RenameNodeFunction);
}

void FEEditorSceneGraphWindow::InitializeResources()
{
	GameModelSceneGraphIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/GameModelSceneGraphIcon.png", "GameModelSceneGraphIcon");
	RESOURCE_MANAGER.SetTag(GameModelSceneGraphIcon, EDITOR_RESOURCE_TAG);

	EntityIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/entitySceneBrowserIcon.png", "entitySceneBrowserIcon");
	RESOURCE_MANAGER.SetTag(EntityIcon, EDITOR_RESOURCE_TAG);
	InstancedEntityIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/InstancedEntitySceneGraphIcon.png", "InstancedEntitySceneGraphIcon");
	RESOURCE_MANAGER.SetTag(InstancedEntityIcon, EDITOR_RESOURCE_TAG);

	DirectionalLightIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/DirectionalLightSceneGraphIcon.png", "DirectionalLightSceneGraphIcon");
	RESOURCE_MANAGER.SetTag(DirectionalLightIcon, EDITOR_RESOURCE_TAG);
	SpotLightIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/SpotLightSceneGraphIcon.png", "SpotLightSceneGraphIcon");
	RESOURCE_MANAGER.SetTag(SpotLightIcon, EDITOR_RESOURCE_TAG);
	PointLightIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/PointLightSceneGraphIcon.png", "PointLightSceneGraphIcon");
	RESOURCE_MANAGER.SetTag(PointLightIcon, EDITOR_RESOURCE_TAG);

	TerrainIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/TerrainSceneGraphIcon.png", "TerrainSceneGraphIcon.png");
	RESOURCE_MANAGER.SetTag(TerrainIcon, EDITOR_RESOURCE_TAG);

	CameraIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/CameraSceneGraphIcon.png", "CameraSceneGraphIcon");
	RESOURCE_MANAGER.SetTag(CameraIcon, EDITOR_RESOURCE_TAG);

	PrefabSceneGraphIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/PrefabSceneGraphIcon.png", "PrefabSceneGraphIcon");
	RESOURCE_MANAGER.SetTag(PrefabSceneGraphIcon, EDITOR_RESOURCE_TAG);

	SkyDomeIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/SkyDomeSceneGraphIcon.png", "SkyDomeSceneGraphIcon");
	RESOURCE_MANAGER.SetTag(SkyDomeIcon, EDITOR_RESOURCE_TAG);

	LineIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/LineSceneGraphIcon.png", "LineSceneGraphIcon");
	RESOURCE_MANAGER.SetTag(LineIcon, EDITOR_RESOURCE_TAG);

	VirtualUIIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/VirtualUISceneGraphIcon.png", "VirtualUISceneGraphIcon");
	RESOURCE_MANAGER.SetTag(VirtualUIIcon, EDITOR_RESOURCE_TAG);

	PointCloudIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/PointCloudSceneGraphIcon.png", "PointCloudSceneGraphIcon");
	RESOURCE_MANAGER.SetTag(PointCloudIcon, EDITOR_RESOURCE_TAG);

	NativeScriptIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/NativeScriptSceneGraphIcon.png", "NativeScriptSceneGraphIcon");
	RESOURCE_MANAGER.SetTag(NativeScriptIcon, EDITOR_RESOURCE_TAG);

	VolumeIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/VolumetricSceneGraphIcon.png", "VolumetricSceneGraphIcon");
	RESOURCE_MANAGER.SetTag(VolumeIcon, EDITOR_RESOURCE_TAG);

	ParticleIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/ParticleSceneGraphIcon.png", "ParticleSceneGraphIcon");
	RESOURCE_MANAGER.SetTag(ParticleIcon, EDITOR_RESOURCE_TAG);

	TagIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/TagSceneGraphIcon.png", "TagSceneGraphIcon");
	RESOURCE_MANAGER.SetTag(TagIcon, EDITOR_RESOURCE_TAG);

	VisibilityOnIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/VisibilityOn.png", "VisibilityOnIcon");
	RESOURCE_MANAGER.SetTag(VisibilityOnIcon, EDITOR_RESOURCE_TAG);
	VisibilityOffIcon = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/VisibilityOff.png", "VisibilityOffIcon");
	RESOURCE_MANAGER.SetTag(VisibilityOffIcon, EDITOR_RESOURCE_TAG);

	// The tag icon is the first widget of a row, RenderTagToolTip relies on that.
	TagIndicator.Icon = TagIcon->GetTextureID();
	TagIndicator.bIsInteractive = false;
	TagIndicator.bIsVisibleByDefault = false;
	TagIndicator.IconColor = FEEditorStyle::ToVec4(FEEditorStyle::TextMuted);
	TagIndicator.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		return HasTag(Node.As<FENaiveSceneGraphNode>()->GetEntity());
	};
	SceneGraphUI->AddNodeWidget(TagIndicator);

	CameraComponentIndicator.Icon = CameraIcon->GetTextureID();
	CameraComponentIndicator.bIsInteractive = false;
	// FE_TO_DO_MAYBE: Maybe after clicking it should focus on camera component in component list or something similar.
	//CameraComponentIndicator.OnClickCallback = [](FENaiveSceneGraphNode* Node) {};
	CameraComponentIndicator.bIsVisibleByDefault = false;
	CameraComponentIndicator.TooltipText = "Camera component";
	CameraComponentIndicator.IconColor = FEEditorStyle::ToVec4(FEEditorStyle::GetComponentColor(typeid(FECameraComponent)));

	CameraComponentIndicator.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		if (CurrentEntity->HasComponent<FECameraComponent>())
			return true;

		return false;
	};
	SceneGraphUI->AddNodeWidget(CameraComponentIndicator);

	LightComponentIndicator.Icon = 0;
	LightComponentIndicator.bIsInteractive = false;
	// FE_TO_DO_MAYBE: Maybe after clicking it should focus on camera component in component list or something similar.
	//CameraComponentIndicator.OnClickCallback = [](FENaiveSceneGraphNode* Node) {};
	LightComponentIndicator.bIsVisibleByDefault = false;
	LightComponentIndicator.TooltipText = "Light component";
	LightComponentIndicator.IconColor = FEEditorStyle::ToVec4(FEEditorStyle::GetComponentColor(typeid(FELightComponent)));

	LightComponentIndicator.IsVisiblePredicate = [this](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		if (CurrentEntity->HasComponent<FELightComponent>())
			return true;

		return false;
	};

	LightComponentIndicator.DynamicIconProvider = [this](SceneGraphUI::NodeHandle Node) -> ImTextureID {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return 0;

		if (!CurrentEntity->HasComponent<FELightComponent>())
			return 0;

		FETexture* LightIcon = GetLightIcon(CurrentEntity->GetComponent<FELightComponent>().GetType());
		return LightIcon == nullptr ? 0 : LightIcon->GetTextureID();
	};
	SceneGraphUI->AddNodeWidget(LightComponentIndicator);

	GameModelComponentIndicator.Icon = GameModelSceneGraphIcon->GetTextureID();
	GameModelComponentIndicator.bIsInteractive = false;
	GameModelComponentIndicator.bIsVisibleByDefault = false;
	GameModelComponentIndicator.TooltipText = "Game model component";
	GameModelComponentIndicator.IconColor = FEEditorStyle::ToVec4(FEEditorStyle::GetComponentColor(typeid(FEGameModelComponent)));

	GameModelComponentIndicator.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		if (CurrentEntity->HasComponent<FEGameModelComponent>())
			return true;

		return false;
	};
	SceneGraphUI->AddNodeWidget(GameModelComponentIndicator);

	TerrainComponentIndicator.Icon = TerrainIcon->GetTextureID();
	TerrainComponentIndicator.bIsInteractive = false;
	TerrainComponentIndicator.bIsVisibleByDefault = false;
	TerrainComponentIndicator.TooltipText = "Terrain component";
	TerrainComponentIndicator.IconColor = FEEditorStyle::ToVec4(FEEditorStyle::GetComponentColor(typeid(FETerrainComponent)));

	TerrainComponentIndicator.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		if (CurrentEntity->HasComponent<FETerrainComponent>())
			return true;

		return false;
	};
	SceneGraphUI->AddNodeWidget(TerrainComponentIndicator);

	InstancedEntityComponentIndicator.Icon = InstancedEntityIcon->GetTextureID();
	InstancedEntityComponentIndicator.bIsInteractive = false;
	InstancedEntityComponentIndicator.bIsVisibleByDefault = false;
	InstancedEntityComponentIndicator.TooltipText = "Instanced entity component";
	InstancedEntityComponentIndicator.IconColor = FEEditorStyle::ToVec4(FEEditorStyle::GetComponentColor(typeid(FEInstancedComponent)));

	InstancedEntityComponentIndicator.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		if (CurrentEntity->HasComponent<FEInstancedComponent>())
			return true;

		return false;
	};
	SceneGraphUI->AddNodeWidget(InstancedEntityComponentIndicator);

	PrefabSceneGraphIndicator.Icon = PrefabSceneGraphIcon->GetTextureID();
	PrefabSceneGraphIndicator.bIsInteractive = false;
	PrefabSceneGraphIndicator.bIsVisibleByDefault = false;
	PrefabSceneGraphIndicator.TooltipText = "Prefab Instance component";
	PrefabSceneGraphIndicator.IconColor = FEEditorStyle::ToVec4(FEEditorStyle::GetComponentColor(typeid(FEPrefabInstanceComponent)));

	PrefabSceneGraphIndicator.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		if (CurrentEntity->HasComponent<FEPrefabInstanceComponent>())
			return true;

		return false;
	};
	SceneGraphUI->AddNodeWidget(PrefabSceneGraphIndicator);

	SkyDomeComponentIndicator.Icon = SkyDomeIcon->GetTextureID();
	SkyDomeComponentIndicator.IconColor = FEEditorStyle::ToVec4(FEEditorStyle::GetComponentColor(typeid(FESkyDomeComponent)));
	SkyDomeComponentIndicator.bIsInteractive = false;
	SkyDomeComponentIndicator.bIsVisibleByDefault = false;
	SkyDomeComponentIndicator.TooltipText = "Sky dome component";

	SkyDomeComponentIndicator.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		if (CurrentEntity->HasComponent<FESkyDomeComponent>())
			return true;

		return false;
	};
	SceneGraphUI->AddNodeWidget(SkyDomeComponentIndicator);

	LineComponentIndicator.Icon = LineIcon->GetTextureID();
	LineComponentIndicator.bIsInteractive = false;
	LineComponentIndicator.bIsVisibleByDefault = false;
	LineComponentIndicator.TooltipText = "Line component";

	LineComponentIndicator.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		if (CurrentEntity->HasComponent<FELineComponent>())
			return true;

		return false;
	};
	SceneGraphUI->AddNodeWidget(LineComponentIndicator);

	VirtualUIComponentIndicator.Icon = VirtualUIIcon->GetTextureID();
	VirtualUIComponentIndicator.bIsInteractive = false;
	VirtualUIComponentIndicator.bIsVisibleByDefault = false;
	VirtualUIComponentIndicator.TooltipText = "Virtual UI component";
	VirtualUIComponentIndicator.IconColor = FEEditorStyle::ToVec4(FEEditorStyle::GetComponentColor(typeid(FEVirtualUIComponent)));

	VirtualUIComponentIndicator.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		if (CurrentEntity->HasComponent<FEVirtualUIComponent>())
			return true;

		return false;
	};
	SceneGraphUI->AddNodeWidget(VirtualUIComponentIndicator);

	PointCloudComponentIndicator.Icon = PointCloudIcon->GetTextureID();
	PointCloudComponentIndicator.bIsInteractive = false;
	PointCloudComponentIndicator.bIsVisibleByDefault = false;
	PointCloudComponentIndicator.TooltipText = "Point cloud component";
	PointCloudComponentIndicator.IconColor = FEEditorStyle::ToVec4(FEEditorStyle::GetComponentColor(typeid(FEPointCloudComponent)));

	PointCloudComponentIndicator.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		if (CurrentEntity->HasComponent<FEPointCloudComponent>())
			return true;

		return false;
	};
	SceneGraphUI->AddNodeWidget(PointCloudComponentIndicator);

	NativeScriptComponentIndicator.Icon = NativeScriptIcon->GetTextureID();
	NativeScriptComponentIndicator.bIsInteractive = false;
	NativeScriptComponentIndicator.bIsVisibleByDefault = false;
	NativeScriptComponentIndicator.TooltipText = "Native script component";
	NativeScriptComponentIndicator.IconColor = FEEditorStyle::ToVec4(FEEditorStyle::GetComponentColor(typeid(FENativeScriptComponent)));

	NativeScriptComponentIndicator.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		if (CurrentEntity->HasComponent<FENativeScriptComponent>())
			return true;

		return false;
	};
	SceneGraphUI->AddNodeWidget(NativeScriptComponentIndicator);

	VolumeComponentIndicator.Icon = VolumeIcon->GetTextureID();
	VolumeComponentIndicator.bIsInteractive = false;
	VolumeComponentIndicator.bIsVisibleByDefault = false;
	VolumeComponentIndicator.TooltipText = "Volumetric component";
	VolumeComponentIndicator.IconColor = FEEditorStyle::ToVec4(FEEditorStyle::GetComponentColor(typeid(FEVolumeComponent)));

	VolumeComponentIndicator.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		if (CurrentEntity->HasComponent<FEVolumeComponent>())
			return true;

		return false;
	};
	SceneGraphUI->AddNodeWidget(VolumeComponentIndicator);

	ParticleComponentIndicator.Icon = ParticleIcon->GetTextureID();
	ParticleComponentIndicator.bIsInteractive = false;
	ParticleComponentIndicator.bIsVisibleByDefault = false;
	ParticleComponentIndicator.TooltipText = "Particle component";
	ParticleComponentIndicator.IconColor = FEEditorStyle::ToVec4(FEEditorStyle::GetComponentColor(typeid(FEParticleComponent)));

	ParticleComponentIndicator.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		if (CurrentEntity->HasComponent<FEParticleComponent>())
			return true;

		return false;
	};
	SceneGraphUI->AddNodeWidget(ParticleComponentIndicator);

	VisibilityToggleWidget.Icon = VisibilityOnIcon->GetTextureID();
	VisibilityToggleWidget.DynamicIconProvider = [this](SceneGraphUI::NodeHandle Node) -> ImTextureID {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return 0;

		bool bIsVisible = CurrentEntity->IsVisible();
		return bIsVisible ? VisibilityOnIcon->GetTextureID() : VisibilityOffIcon->GetTextureID();
	};

	VisibilityToggleWidget.bIsInteractive = true;
	VisibilityToggleWidget.OnClickCallback = [](SceneGraphUI::NodeHandle Node) {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return;

		bool bIsVisible = CurrentEntity->IsVisible();
		CurrentEntity->SetVisible(!bIsVisible);
	};
	VisibilityToggleWidget.bIsVisibleByDefault = true;
	VisibilityToggleWidget.IsVisiblePredicate = [](SceneGraphUI::NodeHandle Node) -> bool {
		FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
		if (CurrentEntity == nullptr)
			return false;

		return true;
	};
	VisibilityToggleWidget.TooltipText = "Show/Hide";

	SceneGraphUI->AddNodeWidget(VisibilityToggleWidget);
}

void FEEditorSceneGraphWindow::Clear()
{
	bLastFrameWasInvisible = true;
}

static void CreateInstancedEntityCallback(const std::vector<FEObject*> SelectionsResult)
{
	if (EDITOR.GetFocusedScene() == nullptr)
		return;

	if (SelectionsResult.size() == 1 && SelectionsResult[0]->GetType() == FE_PREFAB)
	{
		FEGameModel* SelectedGameModel = RESOURCE_MANAGER.GetGameModel(SelectionsResult[0]->GetID());
		if (SelectedGameModel == nullptr)
			return;

		FETransformComponent& CameraTransformComponent = CAMERA_SYSTEM.GetMainCamera(EDITOR.GetFocusedScene())->GetComponent<FETransformComponent>();
		FECameraComponent& CameraComponent = CAMERA_SYSTEM.GetMainCamera(EDITOR.GetFocusedScene())->GetComponent<FECameraComponent>();
		FEEntity* Entity = EDITOR.GetFocusedScene()->CreateEntity();
		Entity->GetComponent<FETransformComponent>().SetPosition(CameraTransformComponent.GetPosition(FE_WORLD_SPACE) + CameraComponent.GetForward() * 10.0f);
		Entity->AddComponent<FEGameModelComponent>(SelectedGameModel);
		Entity->AddComponent<FEInstancedComponent>();
		SELECTED.SetSelected(Entity);

		PROJECT_MANAGER.GetCurrent()->SetModified(true);
	}
}

static void CreateEntityCallback(const std::vector<FEObject*> SelectionsResult)
{
	if (EDITOR.GetFocusedScene() == nullptr)
		return;

	if (SelectionsResult.size() == 1 && SelectionsResult[0]->GetType() == FE_PREFAB)
	{
		FEPrefab* SelectedPrefab = RESOURCE_MANAGER.GetPrefab(SelectionsResult[0]->GetID());
		if (SelectedPrefab == nullptr)
			return;

		FETransformComponent& CameraTransformComponent = CAMERA_SYSTEM.GetMainCamera(EDITOR.GetFocusedScene())->GetComponent<FETransformComponent>();
		FECameraComponent& CameraComponent = CAMERA_SYSTEM.GetMainCamera(EDITOR.GetFocusedScene())->GetComponent<FECameraComponent>();
		FEEntity* Entity = EDITOR.GetFocusedScene()->CreateEntity();
		Entity->GetComponent<FETransformComponent>().SetPosition(CameraTransformComponent.GetPosition(FE_WORLD_SPACE) + CameraComponent.GetForward() * 10.0f);
		SELECTED.SetSelected(Entity);

		PROJECT_MANAGER.GetCurrent()->SetModified(true);
	}
}

DragAndDropTarget* FEEditorSceneGraphWindow::GetSceneNodeDragAndDropTarget(FENaiveSceneGraphNode* NodeToFind)
{
	FEUUID NewNodeID = NodeToFind->GetID();
	int64_t UniqueID = static_cast<int64_t>(std::hash<FEUUID>{}(NewNodeID));

	if (SceneNodeDragAndDropTargets.find(UniqueID) == SceneNodeDragAndDropTargets.end())
	{
		SceneNodeDragAndDropTargets[UniqueID] = DRAG_AND_DROP_MANAGER.AddTarget(std::vector<FE_OBJECT_TYPE> { FE_SCENE_GRAPH_NODE },
			SceneNodeDragAndDropCallback, reinterpret_cast<void**>(NodeToFind),
			std::vector<std::string> { "Drop to move under this entity" });
	}

	return SceneNodeDragAndDropTargets[UniqueID];
}

void FEEditorSceneGraphWindow::Render()
{
	if (!bVisible)
	{
		bLastFrameWasInvisible = true;
		return;
	}

	FEScene* CurrentScene = EDITOR.GetFocusedScene();
	if (CurrentScene == nullptr)
	{
		bLastFrameWasInvisible = true;
		return;
	}

	if (EDITOR.IsDebugWindowVisible())
	{
		if (ImGui::Button("ExpandAll"))
		{
			SceneGraphUI->ExpandAllNodes();
		}

		if (ImGui::Button("CollapseAll"))
		{
			SceneGraphUI->CollapseAllNodes();
		}
	}

	// TreeView's built-in ExpandToNode only runs from IsNodeSelected, which is not called on nodes hidden under a collapsed ancestor.
	// So when selection changes from outside the tree (e.g. scene window pick), we expand the path and scroll to the node here before TreeView iterates.
	// Clicks inside the tree update LastFrameSelectedEntityID in OnNodeClicked, so they do not scroll the tree.
	FEEntity* CurrentlySelected = SELECTED.GetSelected(CurrentScene);
	FEUUID CurrentSelectedID = CurrentlySelected == nullptr ? FEUUID() : CurrentlySelected->GetID();
	if (CurrentSelectedID != LastFrameSelectedEntityID)
	{
		LastFrameSelectedEntityID = CurrentSelectedID;
		if (CurrentlySelected != nullptr)
		{
			FENaiveSceneGraphNode* SelectedNode = CurrentScene->SceneGraph.GetNodeByEntityID(CurrentlySelected->GetID());
			if (SelectedNode != nullptr)
				SceneGraphUI->ScrollToNode(SceneGraphUI::NodeHandle(SelectedNode, SceneGraphBackend));
		}
	}

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(15, 15));
	if (ImGui::Begin("Scene Graph", nullptr, ImGuiWindowFlags_None))
	{
		SceneGraphBackend->SetSceneID(CurrentScene->GetID());
		// Rows of the tree have their own background, so selected one needs stronger color than in other windows.
		ImGui::PushStyleColor(ImGuiCol_Header, FEEditorStyle::SelectedItem);
		SceneGraphUI->Render(SceneGraphUI::NodeHandle(CurrentScene->SceneGraph.GetRoot(), SceneGraphBackend));
		ImGui::PopStyleColor();
		if (LastFrameRootNodeID != CurrentScene->SceneGraph.GetRoot()->GetID())
		{
			LastFrameRootNodeID = CurrentScene->SceneGraph.GetRoot()->GetID();
			SceneGraphUI->SetNodeExpanded(SceneGraphUI::NodeHandle(CurrentScene->SceneGraph.GetRoot(), SceneGraphBackend), true);
		}
	}
	ImGui::End();
	ImGui::PopStyleVar();
}

void FEEditorSceneGraphWindow::OnNodeClicked(SceneGraphUI::NodeHandle Node, ImGuiMouseButton_ MouseButton)
{
	if (MouseButton != ImGuiMouseButton_Left)
		return;

	FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
	if (CurrentEntity == nullptr)
		return;

	SELECTED.SetSelected(CurrentEntity);
	SCENE_GRAPH_WINDOW.LastFrameSelectedEntityID = CurrentEntity->GetID();
}

bool FEEditorSceneGraphWindow::IsSelected(SceneGraphUI::NodeHandle Node)
{
	FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
	if (CurrentEntity == nullptr)
		return false;

	if (SELECTED.GetSelected(EDITOR.GetFocusedScene()) != nullptr && CurrentEntity != nullptr)
	{
		if (SELECTED.GetSelected(EDITOR.GetFocusedScene())->GetID() == CurrentEntity->GetID())
			return true;
	}

	return false;
}

std::string FEEditorSceneGraphWindow::GetDisplayedName(SceneGraphUI::NodeHandle Node)
{
	size_t Depth = Node.As<FENaiveSceneGraphNode>()->GetDepth();

	FEEntity* CurrentEntity = Node.As<FENaiveSceneGraphNode>()->GetEntity();
	std::string DisplayedName = CurrentEntity == nullptr ? Node.As<FENaiveSceneGraphNode>()->GetName() : CurrentEntity->GetName();

	if (CurrentEntity == nullptr && Depth == 0)
	{
		FEScene* ParentScene = EDITOR.GetFocusedScene();
		if (ParentScene != nullptr)
			DisplayedName = ParentScene->GetName();
	}

	return DisplayedName;
}

void FEEditorSceneGraphWindow::OnNodeHovered(SceneGraphUI::NodeHandle Node)
{
	FENaiveSceneGraphNode* NaiveNode = Node.As<FENaiveSceneGraphNode>();
	if (!DRAG_AND_DROP_MANAGER.ObjectIsDraged())
	{
		if (ImGui::IsMouseDragging(0))
			DRAG_AND_DROP_MANAGER.SetObjectToDrag(NaiveNode, nullptr, ImVec2(), ImVec2());
	}
}

// A widget has one tooltip text for all rows, so the tag of a row is shown here. The name of the row is the last item, the tag icon is right after it.
static void RenderTagToolTip(FEEntity* Entity)
{
	if (!HasTag(Entity) || !ImGui::IsWindowHovered())
		return;

	// Widgets of a row are 0.9 of its height.
	const float IconSize = ImGui::GetItemRectSize().y * 0.9f;
	const ImVec2 IconMin = ImVec2(ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x, ImGui::GetItemRectMin().y);
	const ImVec2 IconMax = ImVec2(IconMin.x + IconSize, ImGui::GetItemRectMax().y);
	if (!ImGui::IsMouseHoveringRect(IconMin, IconMax))
		return;

	ImGui::PushFont(nullptr, SCENE_GRAPH_WINDOW.GetSceneGraphUI()->GetFontSize() / 2.0f);
	ImGui::SetTooltip("Tag: %s", Entity->GetComponent<FETagComponent>().GetTag().c_str());
	ImGui::PopFont();
}

void FEEditorSceneGraphWindow::AfterNodeRender(SceneGraphUI::NodeHandle Node)
{
	FENaiveSceneGraphNode* NaiveNode = Node.As<FENaiveSceneGraphNode>();
	SCENE_GRAPH_WINDOW.GetSceneNodeDragAndDropTarget(NaiveNode)->StickToItem();
	RenderTagToolTip(NaiveNode->GetEntity());
}

void FEEditorSceneGraphWindow::ContextMenuRenderingFunction(SceneGraphUI::NodeHandle Node)
{
	FENaiveSceneGraphNode* NaiveNode = Node.As<FENaiveSceneGraphNode>();
	FEScene* CurrentScene = EDITOR.GetFocusedScene();
	if (CurrentScene == nullptr)
		return;

	if (NaiveNode == nullptr)
	{
		if (ImGui::BeginMenu("Add"))
		{
			if (ImGui::MenuItem("Empty entity"))
			{
				CurrentScene->CreateEntity("Unnamed entity");
			}

			ImGui::EndMenu();
		}
	}
	else
	{
		FEEntity* HoveredEntity = NaiveNode->GetEntity();
		if (HoveredEntity != nullptr)
		{
			if (ImGui::MenuItem("Rename"))
			{
				SCENE_GRAPH_WINDOW.SceneGraphUI->SetNodeForRenaming(Node);
			}

			if (ImGui::MenuItem("Delete"))
			{
				if (SELECTED.GetSelected(CurrentScene) == HoveredEntity)
					SELECTED.Clear(CurrentScene);

				CurrentScene->DeleteEntity(HoveredEntity);
			}
		}
	}
}

TreeView* FEEditorSceneGraphWindow::GetSceneGraphUI() const
{
	return SceneGraphUI;
}

FETexture* FEEditorSceneGraphWindow::GetLightIcon(const FE_LIGHT_TYPE LightType) const
{
	if (LightType == FE_DIRECTIONAL_LIGHT)
		return DirectionalLightIcon;

	if (LightType == FE_SPOT_LIGHT)
		return SpotLightIcon;

	if (LightType == FE_POINT_LIGHT)
		return PointLightIcon;

	return nullptr;
}

FETexture* FEEditorSceneGraphWindow::GetVisibilityIcon(const bool bVisible) const
{
	return bVisible ? VisibilityOnIcon : VisibilityOffIcon;
}

FETexture* FEEditorSceneGraphWindow::GetComponentIcon(const std::type_info& ComponentType) const
{
	if (ComponentType == typeid(FECameraComponent))
		return CameraIcon;

	if (ComponentType == typeid(FELightComponent))
		return PointLightIcon;

	if (ComponentType == typeid(FEGameModelComponent))
		return GameModelSceneGraphIcon;

	if (ComponentType == typeid(FEPointCloudComponent))
		return PointCloudIcon;

	if (ComponentType == typeid(FEInstancedComponent))
		return InstancedEntityIcon;

	if (ComponentType == typeid(FETerrainComponent))
		return TerrainIcon;

	if (ComponentType == typeid(FEVirtualUIComponent))
		return VirtualUIIcon;

	if (ComponentType == typeid(FENativeScriptComponent))
		return NativeScriptIcon;

	if (ComponentType == typeid(FEVolumeComponent))
		return VolumeIcon;

	if (ComponentType == typeid(FEParticleComponent))
		return ParticleIcon;

	if (ComponentType == typeid(FELineComponent))
		return LineIcon;

	if (ComponentType == typeid(FESkyDomeComponent))
		return SkyDomeIcon;

	if (ComponentType == typeid(FEPrefabInstanceComponent))
		return PrefabSceneGraphIcon;

	return nullptr;
}

void FEEditorSceneGraphWindow::RenameNodeFunction(SceneGraphUI::NodeHandle Node, std::string NewName)
{
	FENaiveSceneGraphNode* NaiveNode = Node.As<FENaiveSceneGraphNode>();
	if (NaiveNode == nullptr)
		return;

	FEEntity* CurrentEntity = NaiveNode->GetEntity();
	if (CurrentEntity == nullptr)
		return;

	NaiveNode->SetName(NewName);
	CurrentEntity->SetName(NewName);
}