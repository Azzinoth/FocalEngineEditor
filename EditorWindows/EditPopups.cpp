#include "EditPopups.h"
#include "../FEEditor.h"

FEEntity* EditMaterialWindow::InjectModelViewCamera(FEScene* Scene)
{
	FEEntity* CameraEntity = nullptr;
	std::vector<FEPrefab*> CameraPrefab = RESOURCE_MANAGER.GetPrefabByName("Model view camera prefab");
	if (CameraPrefab.size() == 0)
	{
		LOG.Add("EditMaterialWindow::InjectModelViewCamera: Camera prefab not found! Inserting camera manually.", "FE_LOG_LOADING", FE_LOG_WARNING);

		CameraEntity = Scene->CreateEntity("Prefab scene camera");
		CameraEntity->AddComponent<FECameraComponent>();
	}
	else
	{
		FEPrefab* CameraPrefabToUse = CameraPrefab[0];
		std::vector<FEEntity*> AddedEntities = SCENE_MANAGER.InstantiatePrefab(CameraPrefabToUse, Scene, true);
		if (AddedEntities.empty())
		{
			LOG.Add("EditMaterialWindow::InjectModelViewCamera: Camera prefab was not instantiated correctly. Inserting camera manually.", "FE_LOG_LOADING", FE_LOG_WARNING);

			CameraEntity = Scene->CreateEntity("Prefab scene camera");
			CameraEntity->AddComponent<FECameraComponent>();
		}
		else
		{
			CameraEntity = AddedEntities[0];
		}

		if (CameraEntity == nullptr)
		{
			LOG.Add("EditMaterialWindow::InjectModelViewCamera: Camera prefab was not instantiated correctly. Inserting camera manually.", "FE_LOG_LOADING", FE_LOG_WARNING);

			CameraEntity = Scene->CreateEntity("Prefab scene camera");
			CameraEntity->AddComponent<FECameraComponent>();
		}
	}

	RESOURCE_MANAGER.SetTag(CameraEntity, EDITOR_RESOURCE_TAG);
	FECameraComponent& CameraComponent = CameraEntity->GetComponent<FECameraComponent>();
	CameraComponent.TryToSetViewportSize(512, 1020);
	CameraComponent.SetDistanceFogEnabled(false);
	FENativeScriptComponent& CameraScript = CameraEntity->GetComponent<FENativeScriptComponent>();
	CameraScript.SetVariableValue("DistanceToModel", 10.0f);
	CAMERA_SYSTEM.SetMainCamera(CameraEntity);

	return CameraEntity;
}

EditMaterialWindow::EditMaterialWindow()
{
	ObjectToWorkWith = nullptr;
	Flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

	CancelButton = new ImGuiButton("Cancel");
	CancelButton->SetDefaultColor(FEEditorStyle::ToVec4(FEEditorStyle::DangerButton));
	CancelButton->SetHoveredColor(FEEditorStyle::ToVec4(FEEditorStyle::DangerButtonHovered));
	CancelButton->SetActiveColor(FEEditorStyle::ToVec4(FEEditorStyle::Accent));
	NodeAreaTarget = DRAG_AND_DROP_MANAGER.AddTarget(FE_TEXTURE, DragAndDropNodeAreaTargetCallback, reinterpret_cast<void**>(&DragAndDropCallbackInfo), "Drop to add texture");

	PreviewScene = SCENE_MANAGER.CreateScene("MaterialEditor_Scene", FEUUID(), FESceneFlag::Active | FESceneFlag::EditorMode);
	RESOURCE_MANAGER.SetTag(PreviewScene, EDITOR_RESOURCE_TAG);

	PreviewGameModel = new FEGameModel(nullptr, nullptr, "MaterialEditor_Preview_GameModel");
	PreviewGameModel->Mesh = RESOURCE_MANAGER.GetMesh(FEEngineResourceIDs::SphereMesh);

	PreviewEntity = PreviewScene->CreateEntity("MaterialEditor_Scene_PreviewEntity");
	PreviewEntity->AddComponent<FEGameModelComponent>(PreviewGameModel);
	PreviewEntity->GetComponent<FETransformComponent>().SetScale(glm::vec3(0.1f));
	RESOURCE_MANAGER.SetTag(PreviewEntity, EDITOR_RESOURCE_TAG);

	PreviewCameraEntity = InjectModelViewCamera(PreviewScene);
	PreviewCameraEntity->SetName("MaterialEditor_Scene_CameraEntity");

	PreviewLightEntity = PreviewScene->CreateEntity("MaterialEditor_Scene_LightEntity");
	PreviewLightEntity->AddComponent<FELightComponent>(FE_DIRECTIONAL_LIGHT);
	FELightComponent& LightComponent = PreviewLightEntity->GetComponent<FELightComponent>();
	PreviewLightEntity->GetComponent<FETransformComponent>().SetRotation(glm::vec3(-40.0f, 10.0f, 0.0f));
	LightComponent.SetIntensity(5.0f);
	LightComponent.SetCastShadows(false);

	FEEntity* SkyDome = PreviewScene->CreateEntity("SkyDome");
	SkyDome->GetComponent<FETransformComponent>().SetScale(glm::vec3(150.0f));
	SkyDome->AddComponent<FESkyDomeComponent>();

	PreviewScene->SetFlag(FESceneFlag::Active, false);
	PreviewScene->SetFlag(FESceneFlag::Renderable, false);
	INPUT.AddMouseButtonCallback(MouseButtonCallback);
}

void EditMaterialWindow::MouseButtonCallback(const int Button, const int Action, int Mods)
{
	EDITOR_MATERIAL_WINDOW.bWindowHovered = false;
	if (ImGui::GetCurrentContext()->HoveredWindow == EDITOR_MATERIAL_WINDOW.GetWindow())
		EDITOR_MATERIAL_WINDOW.bWindowHovered = true;

	if (ImGui::GetIO().WantCaptureMouse && (!EDITOR_MATERIAL_WINDOW.bWindowHovered || !EDITOR_MATERIAL_WINDOW.bCameraOutputHovered))
	{
		EDITOR_MATERIAL_WINDOW.PreviewCameraEntity->GetComponent<FECameraComponent>().SetActive(false);
	}

	if (Button == GLFW_MOUSE_BUTTON_2 && Action == GLFW_PRESS && EDITOR_MATERIAL_WINDOW.bWindowHovered && EDITOR_MATERIAL_WINDOW.bCameraOutputHovered)
	{
		EDITOR_MATERIAL_WINDOW.PreviewCameraEntity->GetComponent<FECameraComponent>().SetActive(true);
	}
	else if (Button == GLFW_MOUSE_BUTTON_2 && Action == GLFW_RELEASE)
	{
		EDITOR_MATERIAL_WINDOW.PreviewCameraEntity->GetComponent<FECameraComponent>().SetActive(false);
	}
}

EditMaterialWindow::~EditMaterialWindow()
{
	delete CancelButton;
	delete IconButton;
}

FEMaterial* EditMaterialWindow::ObjectToWorkWith = nullptr;
VisNodeSys::NodeArea* EditMaterialWindow::MaterialNodeArea = nullptr;
ImVec2 EditMaterialWindow::NodeGridRelativePosition = ImVec2(5, 30);
ImVec2 EditMaterialWindow::WindowPosition = ImVec2(0, 0);
ImVec2 EditMaterialWindow::MousePositionWhenContextMenuWasOpened = ImVec2(0, 0);
FETexture* EditMaterialWindow::TextureForNewNode = nullptr;

void EditMaterialWindow::Show(FEMaterial* Material)
{
	if (Material != nullptr)
	{
		PreviewGameModel->SetMaterial(Material);
		PreviewScene->SetFlag(FESceneFlag::Active | FESceneFlag::Renderable, true);

		TemporaryContainer = RESOURCE_MANAGER.NoTexture;
		ObjectToWorkWith = Material;

		std::string TemporaryCaption = "Edit material:";
		TemporaryCaption += " " + ObjectToWorkWith->GetName();
		strcpy_s(Caption, TemporaryCaption.size() + 1, TemporaryCaption.c_str());
		Size = ImVec2(1512.0f, 1000.0f);
		Position = ImVec2(APPLICATION.GetMainWindow()->GetWidth() / 2 - Size.x / 2, APPLICATION.GetMainWindow()->GetHeight() / 2 - Size.y / 2);
		FEImGuiWindow::Show();

		IconButton = new ImGuiImageButton(nullptr);
		IconButton->SetSize(ImVec2(128, 128));
		IconButton->SetUV0(ImVec2(0.0f, 0.0f));
		IconButton->SetUV1(ImVec2(1.0f, 1.0f));
		IconButton->SetFramePadding(8);

		MaterialNodeArea = NODE_SYSTEM.CreateNodeArea();
		MaterialNodeArea->SetMainContextMenuFunction(NodeSystemMainContextMenu);
		MaterialNodeArea->AddNodeEventCallback(TextureNodeCallback);

		MaterialNodeArea->SetRenderOffset(ImVec2(-340, 250));

		FEEditorMaterialNode* MaterialNode = new FEEditorMaterialNode(Material);

		ImVec2 PositionOnCanvas;
		PositionOnCanvas.x = NodeGridRelativePosition.x + Size.x - Size.x / 6 - MaterialNode->GetSize().x / 2.0f - 150;
		PositionOnCanvas.y = NodeGridRelativePosition.y + Size.y / 2 - MaterialNode->GetSize().y / 2.0f - 300;
		MaterialNode->SetPosition(PositionOnCanvas);

		MaterialNodeArea->AddNode(MaterialNode);

		// Add all textures of material as a texture nodes
		// Place them in shifted grid.
		int VisualIndex = 0;
		for (size_t i = 0; i < Material->Textures.size(); i++)
		{
			if (Material->Textures[i] == nullptr)
				continue;

			FEEditorTextureSourceNode* NewTextureNode = new FEEditorTextureSourceNode(Material->Textures[i]);

			PositionOnCanvas.x = NodeGridRelativePosition.x + Size.x / 2 - NewTextureNode->GetSize().x / 2.0f - (VisualIndex % 2 == 0 ? (NewTextureNode->GetSize().x + 24.0f) : 0.0f);
			PositionOnCanvas.y = NodeGridRelativePosition.y + VisualIndex / 2.0f * (NewTextureNode->GetSize().y + 24.0f);
			NewTextureNode->SetPosition(PositionOnCanvas);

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
				MaterialNodeArea->TryToConnect(NewTextureNode, ObjectToWorkWith->GetAOMapChannel(), MaterialNode, 2);
			}
			else if (Material->GetAOMap(1) == Material->Textures[i])
			{
				MaterialNodeArea->TryToConnect(NewTextureNode, ObjectToWorkWith->GetAOMapChannel(), MaterialNode, 8);
			}

			if (Material->GetRoughnessMap() == Material->Textures[i])
			{
				MaterialNodeArea->TryToConnect(NewTextureNode, ObjectToWorkWith->GetRoughnessMapChannel(), MaterialNode, 3);
			}
			else if (Material->GetRoughnessMap(1) == Material->Textures[i])
			{
				MaterialNodeArea->TryToConnect(NewTextureNode, ObjectToWorkWith->GetRoughnessMapChannel(), MaterialNode, 9);
			}

			if (Material->GetMetalnessMap() == Material->Textures[i])
			{
				MaterialNodeArea->TryToConnect(NewTextureNode, ObjectToWorkWith->GetMetalnessMapChannel(), MaterialNode, 4);
			}
			else if (Material->GetMetalnessMap(1) == Material->Textures[i])
			{
				MaterialNodeArea->TryToConnect(NewTextureNode, ObjectToWorkWith->GetMetalnessMapChannel(), MaterialNode, 10);
			}

			if (Material->GetDisplacementMap() == Material->Textures[i])
			{
				MaterialNodeArea->TryToConnect(NewTextureNode, ObjectToWorkWith->GetDisplacementMapChannel(), MaterialNode, 5);
			}
			else if (Material->GetDisplacementMap(1) == Material->Textures[i])
			{
				MaterialNodeArea->TryToConnect(NewTextureNode, ObjectToWorkWith->GetDisplacementMapChannel(), MaterialNode, 11);
			}
		}
	}
}

void EditMaterialWindow::Render()
{
	bCameraOutputHovered = false;
	FEImGuiWindow::Render();

	if (!IsVisible())
		return;

	if (ObjectToWorkWith == nullptr)
	{
		FEImGuiWindow::Close();
		return;
	}

	RENDERER.Render(PreviewScene);

	FETexture* CameraResult = RENDERER.GetCameraResult(PreviewCameraEntity);
	if (CameraResult != nullptr)
	{
		ImGui::SetCursorPosX(-10);
		ImGui::SetCursorPosY(-10);
		
		ImGui::Image(CameraResult->GetTextureID(), ImVec2(512, 1020), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
		if (ImGui::IsItemHovered())
		{
			bCameraOutputHovered = true;
		}
	}

	MaterialNodeArea->SetPosition(ImVec2(512 - 10, 0));
	MaterialNodeArea->SetSize(ImVec2(ImGui::GetWindowWidth() - 500, ImGui::GetWindowHeight()));
	MaterialNodeArea->Update();
	NodeAreaTarget->StickToItem();

	WindowPosition = ImGui::GetWindowPos();

	if (ImGui::GetIO().MouseReleased[1])
		MousePositionWhenContextMenuWasOpened = ImGui::GetMousePos();

	CancelButton->SetPosition(ImVec2(CancelButton->GetPosition().x, ImGui::GetWindowHeight() - 44.0f));
	
	CancelButton->Render();
	if (CancelButton->IsClicked())
	{
		FEImGuiWindow::Close();
		return;
	}

	FEImGuiWindow::OnRenderEnd();
}

void EditMaterialWindow::Close()
{
	Stop();
	FEImGuiWindow::Close();
}

void EditMaterialWindow::Stop()
{
	PreviewScene->SetFlag(FESceneFlag::Active, false);
	PreviewScene->SetFlag(FESceneFlag::Renderable, false);
	PreviewGameModel->SetMaterial(nullptr);
}

bool EditMaterialWindow::DragAndDropNodeAreaTargetCallback(FEObject* Object, void** CallbackInfo)
{
	if (ObjectToWorkWith->IsTextureInList(RESOURCE_MANAGER.GetTexture(Object->GetID())))
		return false;

	if (ObjectToWorkWith->GetUsedTexturesCount() == FE_MAX_TEXTURES_PER_MATERIAL)
		return false;

	FEEditorTextureSourceNode* NewNode = new FEEditorTextureSourceNode(RESOURCE_MANAGER.GetTexture(Object->GetID()));

	ImVec2 PositionOnCanvas;
	PositionOnCanvas.x = ImGui::GetMousePos().x - (WindowPosition.x + NodeGridRelativePosition.x) - NewNode->GetSize().x / 2.0f;
	PositionOnCanvas.y = ImGui::GetMousePos().y - (WindowPosition.y + NodeGridRelativePosition.y) - NewNode->GetSize().y / 2.0f;

	NewNode->SetPosition(PositionOnCanvas);
	MaterialNodeArea->AddNode(NewNode);
	return true;
}

void EditMaterialWindow::NodeSystemMainContextMenu()
{
	if (ImGui::BeginMenu("Add"))
	{
		if (ImGui::MenuItem("Texture node"))
		{
			TextureForNewNode = RESOURCE_MANAGER.NoTexture;

			SELECT_FEOBJECT_POPUP.Show(FE_TEXTURE, TextureNodeCreationCallback);
		}

		if (ImGui::MenuItem("Float node"))
		{
			FEEditorFloatSourceNode* NewNode = new FEEditorFloatSourceNode();

			ImVec2 PositionOnCanvas;
			PositionOnCanvas.x = MousePositionWhenContextMenuWasOpened.x - (WindowPosition.x + NodeGridRelativePosition.x) - NewNode->GetSize().x / 2.0f;
			PositionOnCanvas.y = MousePositionWhenContextMenuWasOpened.y - (WindowPosition.y + NodeGridRelativePosition.y) - NewNode->GetSize().y / 2.0f;

			NewNode->SetPosition(PositionOnCanvas);
			MaterialNodeArea->AddNode(NewNode);
		}

		ImGui::EndMenu();
	}
}

void EditMaterialWindow::TextureNodeCallback(VisNodeSys::Node* Node, const VisNodeSys::NODE_EVENT EventWithNode)
{
	if (Node == nullptr)
		return;

	if (Node->GetType() != "FEEditorTextureSourceNode")
		return;

	if (EventWithNode != VisNodeSys::DESTROYED && EventWithNode != VisNodeSys::REMOVED)
		return;

	const FEEditorTextureSourceNode* CurrentNode = reinterpret_cast<FEEditorTextureSourceNode*>(Node);
	if (ObjectToWorkWith->IsTextureInList(CurrentNode->GetTexture()))
	{
		ObjectToWorkWith->RemoveTexture(CurrentNode->GetTexture());
	}
}

void EditMaterialWindow::TextureNodeCreationCallback(const std::vector<FEObject*> SelectionsResult)
{
	if (SelectionsResult.size() != 1 && SelectionsResult[0]->GetType() != FE_TEXTURE)
		return;

	if (SelectionsResult[0] != nullptr && SelectionsResult[0] != RESOURCE_MANAGER.NoTexture)
	{
		if (!ObjectToWorkWith->IsTextureInList(reinterpret_cast<FETexture*>(SelectionsResult[0])))
		{
			if (ObjectToWorkWith->AddTexture(reinterpret_cast<FETexture*>(SelectionsResult[0])))
			{
				FEEditorTextureSourceNode* NewNode = new FEEditorTextureSourceNode(reinterpret_cast<FETexture*>(SelectionsResult[0]));

				ImVec2 PositionOnCanvas;
				PositionOnCanvas.x = MousePositionWhenContextMenuWasOpened.x - (WindowPosition.x + NodeGridRelativePosition.x) - NewNode->GetSize().x / 2.0f;
				PositionOnCanvas.y = MousePositionWhenContextMenuWasOpened.y - (WindowPosition.y + NodeGridRelativePosition.y) - NewNode->GetSize().y / 2.0f;

				NewNode->SetPosition(PositionOnCanvas);
				MaterialNodeArea->AddNode(NewNode);
			}
		}
	}
}