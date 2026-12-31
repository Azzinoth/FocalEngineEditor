#include "MaterialEditorWindow.h"
#include "SelectPopups.h"
#include "../FEEditor.h"

MaterialEditorWindow* MaterialEditorWindow::WindowThatWaitsForTextureSelection = nullptr;

static const FEUUID PreviewMeshIDs[3] = { FEEngineResourceIDs::SphereMesh, FEEngineResourceIDs::CubeMesh, FEEngineResourceIDs::PlaneMesh };
static const char* PreviewMeshToolTips[3] = { "Preview on a sphere", "Preview on a cube", "Preview on a plane" };
static const float ViewToolbarButtonSize = 30.0f;

static void RenderPreviewMeshIcon(const ImVec2 Center, const int PreviewMeshIndex, const ImU32 Color)
{
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	if (PreviewMeshIndex == 0)
	{
		DrawList->AddCircle(Center, 8.5f, Color, 24, 1.6f);
	}
	else if (PreviewMeshIndex == 1)
	{
		// Front of a cube and its top and right sides.
		DrawList->AddRect(ImVec2(Center.x - 9.0f, Center.y - 4.0f), ImVec2(Center.x + 4.0f, Center.y + 9.0f), Color, 0.0f, 0, 1.6f);
		const ImVec2 Top[4] = { ImVec2(Center.x - 9.0f, Center.y - 4.0f), ImVec2(Center.x - 4.0f, Center.y - 9.0f), ImVec2(Center.x + 9.0f, Center.y - 9.0f), ImVec2(Center.x + 4.0f, Center.y - 4.0f) };
		DrawList->AddPolyline(Top, 4, Color, 0, 1.6f);
		const ImVec2 Side[3] = { ImVec2(Center.x + 9.0f, Center.y - 9.0f), ImVec2(Center.x + 9.0f, Center.y + 4.0f), ImVec2(Center.x + 4.0f, Center.y + 9.0f) };
		DrawList->AddPolyline(Side, 3, Color, 0, 1.6f);
	}
	else
	{
		DrawList->AddQuad(ImVec2(Center.x - 10.0f, Center.y + 5.0f), ImVec2(Center.x - 3.0f, Center.y - 5.0f), ImVec2(Center.x + 10.0f, Center.y - 5.0f), ImVec2(Center.x + 3.0f, Center.y + 5.0f), Color, 1.6f);
	}
}

// Picture of the window that a click gives: the view as a part at the left, or as a small picture in the corner.
static void RenderViewSizeIcon(const ImVec2 Center, const bool bViewWillBeSmallPicture, const ImU32 Color)
{
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRect(ImVec2(Center.x - 10.0f, Center.y - 7.0f), ImVec2(Center.x + 10.0f, Center.y + 8.0f), Color, 1.0f, 0, 1.6f);
	DrawList->AddRectFilled(ImVec2(Center.x - 7.0f, Center.y - (bViewWillBeSmallPicture ? 0.0f : 4.0f)), ImVec2(Center.x - 1.0f, Center.y + 5.0f), Color);
}

MaterialEditorWindow::MaterialEditorWindow(FEMaterial* Material) : FEAssetViewWindow(Material == nullptr ? nullptr : CreateViewScene("Material view scene"))
{
	if (Material == nullptr)
		return;

	MaterialID = Material->GetID();
	bFloatingAtStart = true;
	FloatingSize = 0.75f;

	PreviewGameModel = RESOURCE_MANAGER.CreateGameModel(RESOURCE_MANAGER.GetMesh(PreviewMeshIDs[0]), Material, "Material view preview");
	RESOURCE_MANAGER.SetTag(PreviewGameModel, EDITOR_RESOURCE_TAG);
	PreviewEntity = Scene->CreateEntity("Material view preview");
	PreviewEntity->AddComponent<FEGameModelComponent>(PreviewGameModel);

	AddViewSkyDome();
	AddViewLight(glm::vec3(-40.0f, 10.0f, 0.0f), 5.0f)->GetComponent<FELightComponent>().SetCastShadows(false);

	FEEntity* ViewCamera = InjectModelViewCamera();
	if (ViewCamera != nullptr)
		ViewCamera->GetComponent<FECameraComponent>().SetDistanceFogEnabled(false);

	CreateNodeArea(Material);
	NodeAreaTarget = DRAG_AND_DROP_MANAGER.AddTarget(FE_TEXTURE, DragAndDropNodeAreaTargetCallback, reinterpret_cast<void**>(this), "Drop to add texture");
}

MaterialEditorWindow::~MaterialEditorWindow()
{
	if (WindowThatWaitsForTextureSelection == this)
		WindowThatWaitsForTextureSelection = nullptr;

	bNodeAreaIsBeingDeleted = true;
	NODE_SYSTEM.DeleteNodeArea(MaterialNodeArea);
	delete NodeAreaTarget;

	DeleteViewScene();
	RESOURCE_MANAGER.DeleteGameModel(PreviewGameModel);
}

void MaterialEditorWindow::Open(FEMaterial* Material)
{
	const std::string WindowCaption = "Material: " + Material->GetName() + "##" + UNIQUE_ID.ToString(Material->GetID());
	if (FE_IMGUI_WINDOW_MANAGER.GetWindowByCaption(WindowCaption) != nullptr)
	{
		ImGui::SetWindowFocus(WindowCaption.c_str());
		return;
	}

	MaterialEditorWindow* NewWindow = new MaterialEditorWindow(Material);
	NewWindow->SetCaption(WindowCaption);
	EDITOR.RegisterEditorSceneWindow(NewWindow);
}

void MaterialEditorWindow::CreateNodeArea(FEMaterial* Material)
{
	MaterialNodeArea = NODE_SYSTEM.CreateNodeArea();
	MaterialNodeArea->SetMainContextMenuFunction([this]() { RenderNodeAreaContextMenu(); });
	MaterialNodeArea->AddNodeEventCallback([this](VisNodeSys::Node* Node, const VisNodeSys::NODE_EVENT EventWithNode) { OnNodeEvent(Node, EventWithNode); });

	FEEditorMaterialNode* MaterialNode = new FEEditorMaterialNode(Material);
	MaterialNodeArea->AddNode(MaterialNode);

	// Texture nodes are in two columns at the left of the material node, the second column is half of a node lower.
	int VisualIndex = 0;
	for (size_t i = 0; i < Material->Textures.size(); i++)
	{
		if (Material->Textures[i] == nullptr)
			continue;

		FEEditorTextureSourceNode* NewTextureNode = new FEEditorTextureSourceNode(Material->Textures[i]);
		const ImVec2 NodeSize = NewTextureNode->GetSize();
		NewTextureNode->SetPosition(ImVec2(VisualIndex % 2 == 0 ? -NodeSize.x * 2.0f - 74.0f : -NodeSize.x - 50.0f, 50.0f + VisualIndex / 2.0f * (NodeSize.y + 24.0f)));
		MaterialNodeArea->AddNode(NewTextureNode);
		VisualIndex++;

		// We should recreate proper connections.
		if (Material->GetAlbedoMap() == Material->Textures[i])
		{
			MaterialNodeArea->TryToConnect(NewTextureNode, 5, MaterialNode, 0);
		}
		else if (Material->GetAlbedoMap(1) == Material->Textures[i])
		{
			MaterialNodeArea->TryToConnect(NewTextureNode, 5, MaterialNode, 6);
		}

		if (Material->GetNormalMap() == Material->Textures[i])
		{
			MaterialNodeArea->TryToConnect(NewTextureNode, 5, MaterialNode, 1);
		}
		else if (Material->GetNormalMap(1) == Material->Textures[i])
		{
			MaterialNodeArea->TryToConnect(NewTextureNode, 5, MaterialNode, 7);
		}

		if (Material->GetAOMap() == Material->Textures[i])
		{
			MaterialNodeArea->TryToConnect(NewTextureNode, Material->GetAOMapChannel(), MaterialNode, 2);
		}
		else if (Material->GetAOMap(1) == Material->Textures[i])
		{
			MaterialNodeArea->TryToConnect(NewTextureNode, Material->GetAOMapChannel(), MaterialNode, 8);
		}

		if (Material->GetRoughnessMap() == Material->Textures[i])
		{
			MaterialNodeArea->TryToConnect(NewTextureNode, Material->GetRoughnessMapChannel(), MaterialNode, 3);
		}
		else if (Material->GetRoughnessMap(1) == Material->Textures[i])
		{
			MaterialNodeArea->TryToConnect(NewTextureNode, Material->GetRoughnessMapChannel(), MaterialNode, 9);
		}

		if (Material->GetMetalnessMap() == Material->Textures[i])
		{
			MaterialNodeArea->TryToConnect(NewTextureNode, Material->GetMetalnessMapChannel(), MaterialNode, 4);
		}
		else if (Material->GetMetalnessMap(1) == Material->Textures[i])
		{
			MaterialNodeArea->TryToConnect(NewTextureNode, Material->GetMetalnessMapChannel(), MaterialNode, 10);
		}

		if (Material->GetDisplacementMap() == Material->Textures[i])
		{
			MaterialNodeArea->TryToConnect(NewTextureNode, Material->GetDisplacementMapChannel(), MaterialNode, 5);
		}
		else if (Material->GetDisplacementMap(1) == Material->Textures[i])
		{
			MaterialNodeArea->TryToConnect(NewTextureNode, Material->GetDisplacementMapChannel(), MaterialNode, 11);
		}
	}
}

void MaterialEditorWindow::AddNodeAtScreenPosition(VisNodeSys::Node* NewNode, const ImVec2 ScreenPosition)
{
	const ImVec2 WindowPosition = GetWindow()->Pos;
	const ImVec2 AreaPosition = MaterialNodeArea->GetPosition();
	const ImVec2 RenderOffset = MaterialNodeArea->GetRenderOffset();
	const float Zoom = MaterialNodeArea->GetZoomFactor();
	NewNode->SetPosition(ImVec2((ScreenPosition.x - WindowPosition.x - AreaPosition.x - RenderOffset.x) / Zoom - NewNode->GetSize().x / 2.0f,
								(ScreenPosition.y - WindowPosition.y - AreaPosition.y - RenderOffset.y) / Zoom - NewNode->GetSize().y / 2.0f));
	MaterialNodeArea->AddNode(NewNode);
}

void MaterialEditorWindow::OnNodeEvent(VisNodeSys::Node* Node, const VisNodeSys::NODE_EVENT EventWithNode)
{
	if (bNodeAreaIsBeingDeleted || Node == nullptr || Node->GetType() != "FEEditorTextureSourceNode")
		return;

	if (EventWithNode != VisNodeSys::DESTROYED && EventWithNode != VisNodeSys::REMOVED)
		return;

	FEMaterial* Material = RESOURCE_MANAGER.GetMaterial(MaterialID);
	FETexture* Texture = reinterpret_cast<FEEditorTextureSourceNode*>(Node)->GetTexture();
	if (Material != nullptr && Material->IsTextureInList(Texture))
		Material->RemoveTexture(Texture);
}

void MaterialEditorWindow::RenderNodeAreaContextMenu()
{
	if (ImGui::BeginMenu("Add"))
	{
		if (ImGui::MenuItem("Texture node"))
		{
			WindowThatWaitsForTextureSelection = this;
			SELECT_FEOBJECT_POPUP.Show(FE_TEXTURE, TextureNodeCreationCallback);
		}

		if (ImGui::MenuItem("Float node"))
			AddNodeAtScreenPosition(new FEEditorFloatSourceNode(), MousePositionWhenContextMenuWasOpened);

		ImGui::EndMenu();
	}
}

void MaterialEditorWindow::TextureNodeCreationCallback(const std::vector<FEObject*> SelectionsResult)
{
	MaterialEditorWindow* Window = WindowThatWaitsForTextureSelection;
	WindowThatWaitsForTextureSelection = nullptr;
	if (Window == nullptr || SelectionsResult.size() != 1 || SelectionsResult[0] == nullptr || SelectionsResult[0]->GetType() != FE_TEXTURE)
		return;

	FEMaterial* Material = RESOURCE_MANAGER.GetMaterial(Window->MaterialID);
	FETexture* Texture = reinterpret_cast<FETexture*>(SelectionsResult[0]);
	if (Material == nullptr || Texture == RESOURCE_MANAGER.NoTexture || Material->IsTextureInList(Texture))
		return;

	if (Material->AddTexture(Texture))
		Window->AddNodeAtScreenPosition(new FEEditorTextureSourceNode(Texture), Window->MousePositionWhenContextMenuWasOpened);
}

bool MaterialEditorWindow::DragAndDropNodeAreaTargetCallback(FEObject* Object, void** Window)
{
	MaterialEditorWindow* MaterialWindow = reinterpret_cast<MaterialEditorWindow*>(Window);
	FEMaterial* Material = RESOURCE_MANAGER.GetMaterial(MaterialWindow->MaterialID);
	FETexture* Texture = RESOURCE_MANAGER.GetTexture(Object->GetID());
	if (Material == nullptr || Material->IsTextureInList(Texture))
		return false;

	if (Texture == nullptr || Texture->GetType() == FE_TEXTURE_TYPE::FE_TEXTURE_CUBE)
		return false;

	if (Material->GetUsedTexturesCount() == FE_MAX_TEXTURES_PER_MATERIAL)
		return false;

	MaterialWindow->AddNodeAtScreenPosition(new FEEditorTextureSourceNode(Texture), ImGui::GetMousePos());
	return true;
}

void MaterialEditorWindow::RenderNodeArea(const ImRect Area)
{
	const ImVec2 WindowPosition = GetWindow()->Pos;
	MaterialNodeArea->SetPosition(ImVec2(Area.Min.x - WindowPosition.x, Area.Min.y - WindowPosition.y));
	MaterialNodeArea->SetSize(Area.GetSize());
	MaterialNodeArea->Update();
	NodeAreaTarget->StickToItem();

	if (ImGui::GetIO().MouseReleased[1])
		MousePositionWhenContextMenuWasOpened = ImGui::GetMousePos();

	if (!bAllNodesShouldBePutInView)
		return;

	// Nodes are made smaller if all of them do not fit into the node area.
	ImVec2 Min, Max;
	MaterialNodeArea->GetAllElementsAABB(Min, Max);
	MaterialNodeArea->SetZoomFactor(std::clamp(std::min(Area.GetWidth() / (Max.x - Min.x + 60.0f), Area.GetHeight() / (Max.y - Min.y + 60.0f)), 0.2f, 1.0f));
	bAllNodesShouldBePutInView = !MaterialNodeArea->CenterViewOnAllElements();
}

void MaterialEditorWindow::SetPreviewMesh(const int NewPreviewMeshIndex)
{
	PreviewMeshIndex = NewPreviewMeshIndex;
	PreviewGameModel->Mesh = RESOURCE_MANAGER.GetMesh(PreviewMeshIDs[PreviewMeshIndex]);
	// A cube is turned, so three of its sides are seen.
	PreviewEntity->GetComponent<FETransformComponent>().SetRotation(PreviewMeshIndex == 1 ? glm::vec3(25.0f, 35.0f, 0.0f) : glm::vec3(0.0f));
	bCameraShouldBePlacedForPreviewMesh = true;
}

void MaterialEditorWindow::RenderViewToolbar(const ImRect Area)
{
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	const ImVec2 ButtonSize = ImVec2(ViewToolbarButtonSize, ViewToolbarButtonSize);
	for (int i = 0; i < 3; i++)
	{
		const ImVec2 Min = ImVec2(Area.Min.x + 10.0f + static_cast<float>(i) * (ViewToolbarButtonSize + 1.0f), Area.Min.y + 10.0f);
		ImGui::SetCursorScreenPos(Min);
		if (ImGui::InvisibleButton(PreviewMeshToolTips[i], ButtonSize))
			SetPreviewMesh(i);

		const bool bHovered = ImGui::IsItemHovered();
		ShowToolTipWithPadding(PreviewMeshToolTips[i]);

		ImDrawFlags Corners = ImDrawFlags_RoundCornersNone;
		if (i == 0)
		{
			Corners = ImDrawFlags_RoundCornersLeft;
		}
		else if (i == 2)
		{
			Corners = ImDrawFlags_RoundCornersRight;
		}

		ImU32 Background = bHovered ? FEEditorStyle::ButtonHovered : FEEditorStyle::Dim;
		if (i == PreviewMeshIndex)
			Background = FEEditorStyle::Accent;

		DrawList->AddRectFilled(Min, ImVec2(Min.x + ButtonSize.x, Min.y + ButtonSize.y), Background, 4.0f, Corners);
		RenderPreviewMeshIcon(ImVec2(Min.x + ButtonSize.x / 2.0f, Min.y + ButtonSize.y / 2.0f), i, i == PreviewMeshIndex ? FEEditorStyle::TextOnAccent : FEEditorStyle::Text);
	}

	const ImVec2 ViewSizeButtonSize = ImVec2(ViewToolbarButtonSize + 4.0f, ViewToolbarButtonSize);
	const ImVec2 ViewSizeButtonMin = ImVec2(Area.Max.x - 10.0f - ViewSizeButtonSize.x, Area.Min.y + 10.0f);
	ImGui::SetCursorScreenPos(ViewSizeButtonMin);
	if (ImGui::InvisibleButton("##ViewSize", ViewSizeButtonSize))
	{
		bViewIsSmallPictureOverNodeArea = !bViewIsSmallPictureOverNodeArea;
		bCameraShouldBePlacedForPreviewMesh = true;
		bAllNodesShouldBePutInView = true;
	}

	const bool bHovered = ImGui::IsItemHovered();
	ShowToolTipWithPadding(bViewIsSmallPictureOverNodeArea ? "Show the view at the left of the nodes" : "Show the view as a small picture over the nodes");
	DrawList->AddRectFilled(ViewSizeButtonMin, ImVec2(ViewSizeButtonMin.x + ViewSizeButtonSize.x, ViewSizeButtonMin.y + ViewSizeButtonSize.y), bHovered ? FEEditorStyle::ButtonHovered : FEEditorStyle::Dim, 4.0f);
	RenderViewSizeIcon(ImVec2(ViewSizeButtonMin.x + ViewSizeButtonSize.x / 2.0f, ViewSizeButtonMin.y + ViewSizeButtonSize.y / 2.0f), !bViewIsSmallPictureOverNodeArea, FEEditorStyle::Text);
}

void MaterialEditorWindow::RenderView(const ImRect Area)
{
	ImGui::SetCursorScreenPos(Area.Min);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	ImGui::BeginChild("##MaterialView", Area.GetSize(), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

	FEEntity* ViewCamera = CAMERA_SYSTEM.GetMainCamera(Scene);
	if (ViewCamera != nullptr)
	{
		FECameraComponent& CameraComponent = ViewCamera->GetComponent<FECameraComponent>();
		if (CameraComponent.GetViewport() == nullptr || CameraComponent.GetViewport()->GetType() == FE_VIEWPORT_VIRTUAL)
			CAMERA_SYSTEM.SetCameraViewport(ViewCamera, ENGINE.CreateViewport(ImGui::GetCurrentContext()->CurrentWindow));

		if (bCameraShouldBePlacedForPreviewMesh)
		{
			// In a view that is taller than wide the camera is farther, so the mesh fits into its width.
			FEAABB MeshAABB = PreviewGameModel->Mesh->GetAABB();
			const float DistanceInSquareView = glm::length(MeshAABB.GetMax() - MeshAABB.GetMin()) * (PreviewMeshIndex == 1 ? 1.4f : 1.15f);

			// Mesh stands on the grid, so lines of the grid are not drawn over the material.
			FETransformComponent& PreviewTransform = PreviewEntity->GetComponent<FETransformComponent>();
			const glm::vec3 PreviewPosition = glm::vec3(0.0f, -MeshAABB.Transform(glm::mat4_cast(PreviewTransform.GetQuaternion())).GetMin().y, 0.0f);
			PreviewTransform.SetPosition(PreviewPosition);
			SetViewCameraTarget(MeshAABB.GetCenter() + PreviewPosition, DistanceInSquareView / std::min(1.0f, Area.GetWidth() / Area.GetHeight()));
			bCameraShouldBePlacedForPreviewMesh = false;
		}

		FETexture* CameraResult = RENDERER.GetCameraResult(ViewCamera);
		if (CameraResult != nullptr)
			ImGui::Image(CameraResult->GetTextureID(), Area.GetSize(), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));

		CameraComponent.SetActive(ImGui::IsWindowHovered() && ImGui::IsMouseDown(ImGuiMouseButton_Right));
	}

	RenderViewToolbar(Area);
	RenderAxisIndicatorAndGridButton(Area.GetBL());
	if (bViewIsSmallPictureOverNodeArea)
		ImGui::GetWindowDrawList()->AddRect(Area.Min, Area.Max, FEEditorStyle::PopupBorder);

	ImGui::EndChild();
	ImGui::PopStyleVar();
}

void MaterialEditorWindow::Render()
{
	if (RESOURCE_MANAGER.GetMaterial(MaterialID) == nullptr)
	{
		// Material was deleted, window is deleted as if user closed it.
		bUserRequestedClose = true;
		return;
	}

	Scene = SCENE_MANAGER.GetSceneByID(SceneID);
	if (!IsVisible() || Scene == nullptr)
		return;

	SetFloatingSizeAndPositionAtStart();
	if (bFocusRequested)
	{
		ImGui::SetNextWindowFocus();
		bFocusRequested = false;
	}

	FEImGuiWindow::Render();

	const ImRect Content = GetWindow()->ContentRegionRect;
	if (bViewIsSmallPictureOverNodeArea)
	{
		// Nodes fill the window, the view is a square picture over their left bottom corner.
		const float ViewSize = 340.0f;
		RenderNodeArea(Content);
		RenderView(ImRect(ImVec2(Content.Min.x + 14.0f, Content.Max.y - 14.0f - ViewSize), ImVec2(Content.Min.x + 14.0f + ViewSize, Content.Max.y - 14.0f)));
	}
	else
	{
		// The view is at the left of the nodes.
		const float ViewWidth = floorf(std::max(360.0f, Content.GetWidth() * 0.36f));
		RenderView(ImRect(Content.Min, ImVec2(Content.Min.x + ViewWidth, Content.Max.y)));
		RenderNodeArea(ImRect(ImVec2(Content.Min.x + ViewWidth, Content.Min.y), Content.Max));
	}

	FEImGuiWindow::OnRenderEnd();
}