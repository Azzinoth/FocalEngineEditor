#include "MeshViewWindow.h"
#include "TextureViewWindow.h"
#include "EditPopups.h"
#include "../FEEditor.h"
#include "../FEEditorResourceIDs.h"

static bool HasData(const GLuint Count)
{
	return Count != 0 && Count != static_cast<GLuint>(-1);
}

static std::string GetSizeText(const float Size)
{
	char Text[32];
	snprintf(Text, sizeof(Text), "%.3g", Size);
	return Text;
}

static const float ToolbarHeight = 30.0f;

// Name of a surface mode or an overlay, with a note if mesh has no vertex data for it.
static std::string GetNameWithDataNote(const char* Name, const bool bHasData)
{
	return bHasData ? Name : std::string(Name) + "  (mesh has no such data)";
}

struct MeshSurfaceMode
{
	const char* Name;
	// Vertex data that the mode shows, mode can not be chosen if mesh does not have it. Default mode has nullptr here.
	GLuint (FEMesh::*GetDataCount)() const;
	// Colors of the mode and what they mean.
	std::vector<std::pair<ImU32, const char*>> Legend;
};

static const std::vector<std::pair<ImU32, const char*>> DirectionLegend = { { IM_COL32(255, 128, 128, 255), "+X" }, { IM_COL32(128, 255, 128, 255), "+Y" }, { IM_COL32(128, 128, 255, 255), "+Z" } };

// Index of a mode is the value of Mode uniform in FE_MeshView_FS.glsl.
static const std::vector<MeshSurfaceMode> SurfaceModes = {
	{ "Default", nullptr, {} },
	{ "Normals", &FEMesh::GetNormalsCount, DirectionLegend },
	{ "Tangents", &FEMesh::GetTangentsCount, DirectionLegend },
	{ "Vertex colors", &FEMesh::GetColorCount, {} },
	{ "UV checker", &FEMesh::GetUVCount, { { IM_COL32(255, 0, 77, 255), "U" }, { IM_COL32(0, 255, 77, 255), "V" } } }
};

// One shader for all mesh view windows.
static FEShader* GetMeshViewShader()
{
	FEShader* Shader = RESOURCE_MANAGER.GetShader(FEEditorResourceIDs::MeshViewShader);
	if (Shader != nullptr)
		return Shader;

	Shader = RESOURCE_MANAGER.CreateShader("FEMeshViewShader", RESOURCE_MANAGER.LoadGLSL("Resources//Materials//FE_MeshView_VS.glsl").c_str(),
															   RESOURCE_MANAGER.LoadGLSL("Resources//Materials//FE_MeshView_FS.glsl").c_str(),
															   nullptr, nullptr, nullptr, nullptr, FEEditorResourceIDs::MeshViewShader);
	RESOURCE_MANAGER.SetTag(Shader, EDITOR_RESOURCE_TAG);
	return Shader;
}

FEScene* MeshViewWindow::CreateViewScene(FEMesh* Mesh)
{
	if (Mesh == nullptr)
		return nullptr;

	FEScene* ViewScene = SCENE_MANAGER.CreateScene("Mesh view scene", FEUUID(), FESceneFlag::Active | FESceneFlag::EditorMode | FESceneFlag::Renderable);
	RESOURCE_MANAGER.SetTag(ViewScene, EDITOR_RESOURCE_TAG);
	return ViewScene;
}

MeshViewWindow::MeshViewWindow(FEMesh* Mesh) : FEEditorSceneWindow(CreateViewScene(Mesh))
{
	if (Mesh == nullptr)
		return;

	MeshID = Mesh->GetID();
	bSelfContained = false;
	bSceneIsEditable = false;

	// Neutral material, so shape of the mesh is seen without textures.
	SurfaceMaterial = RESOURCE_MANAGER.CreateMaterial("Mesh view surface material");
	SurfaceMaterial->Shader = RESOURCE_MANAGER.GetShaderByName("FEPBRShader")[0];
	SurfaceMaterial->SetBaseColor(glm::vec3(0.2f, 0.21f, 0.23f));
	SurfaceMaterial->SetRoughness(0.65f);
	SurfaceMaterial->SetMetalness(0.0f);
	SurfaceGameModel = RESOURCE_MANAGER.CreateGameModel(Mesh, SurfaceMaterial, "Mesh view surface");

	WireframeMaterial = RESOURCE_MANAGER.CreateMaterial("Mesh view wireframe material");
	WireframeMaterial->Shader = RESOURCE_MANAGER.GetShaderByName("FESolidColorShader")[0];
	WireframeMaterial->SetUniformVariation(FEShaderUniformValue("BaseColor", glm::vec3(0.0f, 0.55f, 0.85f)));
	WireframeMaterial->SetUniformVariation(FEShaderUniformValue("BrightnessFactor", 1.0f));
	WireframeGameModel = RESOURCE_MANAGER.CreateGameModel(Mesh, WireframeMaterial, "Mesh view wireframe");

	VertexDataMaterial = RESOURCE_MANAGER.CreateMaterial("Mesh view vertex data material");
	VertexDataMaterial->Shader = GetMeshViewShader();

	FEAABB MeshAABB = Mesh->GetAABB();
	std::vector<FELine> BoundingBoxEdges = GEOMETRY.GetAABBEdges(MeshAABB);
	for (size_t i = 0; i < BoundingBoxEdges.size(); i++)
	{
		BoundingBoxEdges[i].Color = glm::vec3(0.94f, 0.72f, 0.25f);
		BoundingBoxEdges[i].Width = 0.15f;
	}
	BoundingBoxLines = RESOURCE_MANAGER.RawDataToFELineCollection(BoundingBoxEdges, "Mesh view bounding box");

	for (FEObject* Resource : std::vector<FEObject*>{ SurfaceMaterial, SurfaceGameModel, WireframeMaterial, WireframeGameModel, VertexDataMaterial, BoundingBoxLines })
		RESOURCE_MANAGER.SetTag(Resource, EDITOR_RESOURCE_TAG);

	SurfaceEntity = Scene->CreateEntity("Mesh view surface");
	SurfaceEntity->AddComponent<FEGameModelComponent>(SurfaceGameModel);

	WireframeEntity = Scene->CreateEntity("Mesh view wireframe");
	WireframeEntity->AddComponent<FEGameModelComponent>(WireframeGameModel);
	FEGameModelComponent& WireframeComponent = WireframeEntity->GetComponent<FEGameModelComponent>();
	WireframeComponent.SetWireframeMode(true);
	WireframeComponent.SetCastShadows(false);
	WireframeComponent.SetReceivingShadows(false);
	WireframeEntity->SetVisible(false);

	BoundingBoxEntity = Scene->CreateEntity("Mesh view bounding box");
	BoundingBoxEntity->AddComponent<FELineComponent>(BoundingBoxLines);
	BoundingBoxEntity->SetVisible(false);

	FEEntity* LightEntity = Scene->CreateEntity("Mesh view light");
	LightEntity->AddComponent<FELightComponent>(FE_DIRECTIONAL_LIGHT);
	LightEntity->GetComponent<FETransformComponent>().SetRotation(glm::vec3(-40.0f, 30.0f, 0.0f));
	FELightComponent& LightComponent = LightEntity->GetComponent<FELightComponent>();
	LightComponent.SetIntensity(1.6f);
	LightComponent.SetShadowCoverage(MeshAABB.GetLongestAxisLength() * 4.0f);

	FEEntity* ViewCamera = PROJECT_MANAGER.GetCurrent()->InjectModelViewCamera(Scene);
	if (ViewCamera != nullptr && ViewCamera->HasComponent<FENativeScriptComponent>())
	{
		FECameraComponent& CameraComponent = ViewCamera->GetComponent<FECameraComponent>();
		CameraComponent.SetSSAOEnabled(false);
		CameraComponent.SetBloomEnabled(false);
		CameraComponent.SetDistanceFogEnabled(false);
		CameraComponent.SetClearColor(glm::vec4(0.016f, 0.018f, 0.022f, 1.0f));

		FENativeScriptComponent& CameraScript = ViewCamera->GetComponent<FENativeScriptComponent>();
		CameraScript.SetVariableValue("TargetPosition", MeshAABB.GetCenter());
		// One step of the mouse wheel is about a tenth of the start distance, for a mesh of any size. Divisor is odd, so distance never is exactly zero.
		const float Distance = glm::length(MeshAABB.GetMax() - MeshAABB.GetMin()) * 1.15f;
		CameraScript.SetVariableValue("DistanceToModel", Distance);
		CameraScript.SetVariableValue("MouseWheelSensitivity", Distance / 21.0f);
		CAMERA_SYSTEM.IndividualUpdate(ViewCamera, 0.0);
	}
}

MeshViewWindow::~MeshViewWindow()
{
	FEProject* CurrentProject = PROJECT_MANAGER.GetCurrent();
	if (CurrentProject != nullptr)
		CurrentProject->SceneIDToEditorCameraID.erase(SceneID);

	DeleteSceneAndEditorData();

	RESOURCE_MANAGER.DeleteGameModel(SurfaceGameModel);
	RESOURCE_MANAGER.DeleteGameModel(WireframeGameModel);
	RESOURCE_MANAGER.DeleteMaterial(SurfaceMaterial);
	RESOURCE_MANAGER.DeleteMaterial(WireframeMaterial);
	RESOURCE_MANAGER.DeleteMaterial(VertexDataMaterial);
	RESOURCE_MANAGER.DeleteFELineCollection(BoundingBoxLines);

	if (VertexPoints != nullptr)
		RESOURCE_MANAGER.DeleteFELineCollection(VertexPoints);

	if (NormalLines != nullptr)
		RESOURCE_MANAGER.DeleteFELineCollection(NormalLines);

	if (UVLayoutScene != nullptr)
	{
		SCENE_MANAGER.DeleteScene(UVLayoutScene);
		RESOURCE_MANAGER.DeleteGameModel(UVLayoutGameModel);
		RESOURCE_MANAGER.DeleteMaterial(UVLayoutMaterial);
	}
}

void MeshViewWindow::CreateVertexOverlays(FEMesh* Mesh)
{
	// Vertex data is only on GPU, a copy of it is read.
	std::vector<float> Positions(Mesh->GetPositionsCount());
	glGetNamedBufferSubData(Mesh->GetPositionsBufferID(), 0, sizeof(float) * Positions.size(), Positions.data());
	std::vector<float> Normals(HasData(Mesh->GetNormalsCount()) ? Mesh->GetNormalsCount() : 0);
	if (!Normals.empty())
		glGetNamedBufferSubData(Mesh->GetNormalsBufferID(), 0, sizeof(float) * Normals.size(), Normals.data());

	FEAABB MeshAABB = Mesh->GetAABB();
	const glm::vec3 Size = MeshAABB.GetMax() - MeshAABB.GetMin();
	const size_t VertexCount = Positions.size() / 3;
	// Line of a normal is half of the usual distance between vertices, so lines of a dense mesh do not merge.
	const float Spacing = sqrtf(2.0f * (Size.x * Size.y + Size.y * Size.z + Size.z * Size.x) / VertexCount);
	const float NormalLength = std::min(Spacing * 0.5f, glm::length(Size) * 0.05f);
	// Not more than 300,000 vertices are shown, a mesh with more of them shows every second, every third and so on.
	const size_t Step = VertexCount / 300000 + 1;

	// A point is two very short wide lines, up and down from the vertex. A line is drawn longer by its width, so together they are a mark with the vertex in the middle.
	const glm::vec3 PointOffset = glm::vec3(0.0f, glm::length(Size) * 0.00002f, 0.0f);
	std::vector<FELine> Points;
	std::vector<FELine> Lines;
	for (size_t i = 0; i < VertexCount; i += Step)
	{
		const glm::vec3 Position = glm::vec3(Positions[i * 3], Positions[i * 3 + 1], Positions[i * 3 + 2]);
		const glm::vec3 Normal = Normals.empty() ? glm::vec3(0.0f) : glm::vec3(Normals[i * 3], Normals[i * 3 + 1], Normals[i * 3 + 2]);
		Points.push_back(FELine(Position, Position + PointOffset, glm::vec3(0.95f), 0.3f));
		Points.push_back(FELine(Position, Position - PointOffset, glm::vec3(0.95f), 0.3f));
		if (!Normals.empty())
			Lines.push_back(FELine(Position, Position + Normal * NormalLength, glm::vec3(0.35f, 0.9f, 0.4f), 0.12f));
	}

	VertexPoints = RESOURCE_MANAGER.RawDataToFELineCollection(Points, "Mesh view vertices");
	RESOURCE_MANAGER.SetTag(VertexPoints, EDITOR_RESOURCE_TAG);
	VerticesEntity = Scene->CreateEntity("Mesh view vertices");
	VerticesEntity->AddComponent<FELineComponent>(VertexPoints);
	VerticesEntity->SetVisible(false);
	if (Lines.empty())
		return;

	NormalLines = RESOURCE_MANAGER.RawDataToFELineCollection(Lines, "Mesh view normals");
	RESOURCE_MANAGER.SetTag(NormalLines, EDITOR_RESOURCE_TAG);
	NormalsEntity = Scene->CreateEntity("Mesh view normals");
	NormalsEntity->AddComponent<FELineComponent>(NormalLines);
	NormalsEntity->SetVisible(false);
}

void MeshViewWindow::CreateUVLayoutScene(FEMesh* Mesh)
{
	UVLayoutScene = SCENE_MANAGER.CreateScene("Mesh view UV layout scene", FEUUID(), FESceneFlag::Active | FESceneFlag::Renderable);
	// Mode 5 of the mesh view shader puts vertices at their UV coordinates, wireframe of that is the UV layout.
	UVLayoutMaterial = RESOURCE_MANAGER.CreateMaterial("Mesh view UV layout material");
	UVLayoutMaterial->Shader = GetMeshViewShader();
	UVLayoutMaterial->SetUniformVariation(FEShaderUniformValue("Mode", 5));
	UVLayoutGameModel = RESOURCE_MANAGER.CreateGameModel(Mesh, UVLayoutMaterial, "Mesh view UV layout");
	for (FEObject* Resource : std::vector<FEObject*>{ UVLayoutScene, UVLayoutMaterial, UVLayoutGameModel })
		RESOURCE_MANAGER.SetTag(Resource, EDITOR_RESOURCE_TAG);

	FEEntity* LayoutEntity = UVLayoutScene->CreateEntity("Mesh view UV layout");
	LayoutEntity->AddComponent<FEGameModelComponent>(UVLayoutGameModel);
	FEGameModelComponent& LayoutComponent = LayoutEntity->GetComponent<FEGameModelComponent>();
	LayoutComponent.SetWireframeMode(true);
	LayoutComponent.SetCastShadows(false);

	UVLayoutCamera = UVLayoutScene->CreateEntity("Mesh view UV layout camera");
	UVLayoutCamera->AddComponent<FECameraComponent>();
	FECameraComponent& CameraComponent = UVLayoutCamera->GetComponent<FECameraComponent>();
	CameraComponent.SetSSAOEnabled(false);
	CameraComponent.SetBloomEnabled(false);
	CameraComponent.SetDistanceFogEnabled(false);
	CameraComponent.SetClearColor(glm::vec4(0.016f, 0.018f, 0.022f, 1.0f));
	CAMERA_SYSTEM.SetMainCamera(UVLayoutCamera);
}

void MeshViewWindow::Render()
{
	FEMesh* Mesh = RESOURCE_MANAGER.GetMesh(MeshID);
	if (Mesh == nullptr)
	{
		// Mesh was deleted, window is deleted as if user closed it.
		bUserRequestedClose = true;
		return;
	}

	if (bJustAdded)
	{
		// Window is not docked at start, it is in the middle of the editor and has half of its size.
		const ImGuiViewport* EditorViewport = ImGui::GetMainViewport();
		Size = ImVec2(EditorViewport->Size.x / 2.0f, EditorViewport->Size.y / 2.0f);
		Position = ImVec2(EditorViewport->Pos.x + EditorViewport->Size.x / 4.0f, EditorViewport->Pos.y + EditorViewport->Size.y / 4.0f);
		bWasClosedLastFrame = true;
		bShouldDockToCentralNode = false;
		bFocusRequested = true;
		bJustAdded = false;
	}

	FEEditorSceneWindow::Render();

	if (!IsVisible())
		return;

	// Scene of the window is never the focused one, so its camera is not turned by scene window manager.
	FEEntity* ViewCamera = CAMERA_SYSTEM.GetMainCamera(Scene);
	if (ViewCamera != nullptr)
		ViewCamera->GetComponent<FECameraComponent>().SetActive(ImGui::IsWindowHovered() && ImGui::IsMouseDown(ImGuiMouseButton_Right));

	// Points of vertices are on the surface, so they are drawn a little closer to the camera to not be hidden by it.
	// Scale around position of the camera does that without moving them on the screen.
	if (ViewCamera != nullptr && VerticesEntity != nullptr && VerticesEntity->IsVisible())
	{
		const float DepthBias = 0.008f;
		FETransformComponent& PointsTransform = VerticesEntity->GetComponent<FETransformComponent>();
		PointsTransform.SetScale(glm::vec3(1.0f - DepthBias));
		PointsTransform.SetPosition(ViewCamera->GetComponent<FETransformComponent>().GetPosition(FE_WORLD_SPACE) * DepthBias);
	}

	ImGui::PushFont(nullptr, 15.0f);
	RenderBoundingBoxSizes(Mesh);
	RenderToolbar(Mesh);
	RenderUVLayout(RenderStatusBar(Mesh));
	ImGui::PopFont();

	FEEditorSceneWindow::OnRenderEnd();
}

void MeshViewWindow::SetSurfaceMode(const int NewMode)
{
	SurfaceMode = NewMode;
	SurfaceGameModel->SetMaterial(NewMode == 0 ? SurfaceMaterial : VertexDataMaterial);
	VertexDataMaterial->SetUniformVariation(FEShaderUniformValue("Mode", NewMode));
	SurfaceEntity->GetComponent<FEGameModelComponent>().SetCastShadows(NewMode == 0);
}

void MeshViewWindow::RenderSurfaceModeList(FEMesh* Mesh)
{
	// Surface is hidden and shown in the menu of overlays.
	const bool bSurfaceShown = SurfaceEntity->IsVisible();
	ImGui::SetNextItemWidth(150.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, (ToolbarHeight - ImGui::GetFontSize()) / 2.0f));
	// Scene window has no padding, a list needs it.
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
	ImGui::BeginDisabled(!bSurfaceShown);
	if (ImGui::BeginCombo("##SurfaceMode", bSurfaceShown ? SurfaceModes[SurfaceMode].Name : "Hidden"))
	{
		for (int i = 0; i < static_cast<int>(SurfaceModes.size()); i++)
		{
			const bool bHasData = SurfaceModes[i].GetDataCount == nullptr || HasData((Mesh->*SurfaceModes[i].GetDataCount)());
			if (ImGui::Selectable(GetNameWithDataNote(SurfaceModes[i].Name, bHasData).c_str(), i == SurfaceMode, bHasData ? ImGuiSelectableFlags_None : ImGuiSelectableFlags_Disabled))
				SetSurfaceMode(i);
		}

		ImGui::EndCombo();
	}
	ImGui::EndDisabled();
	ImGui::PopStyleVar(2);
}

void MeshViewWindow::RenderToolbar(FEMesh* Mesh)
{
	// A window that is not docked has a title bar above its content.
	ImGui::SetCursorPos(ImVec2(12.0f, ImGui::GetCursorStartPos().y + 10.0f));
	RenderSurfaceModeList(Mesh);

	struct Overlay
	{
		const char* Name;
		FEEntity** Entity;
		// False if mesh has no data for it.
		bool bEnabled;
	};

	const Overlay Overlays[] = {
		{ "Wireframe", &WireframeEntity, true },
		{ "Bounding box", &BoundingBoxEntity, true },
		{ "Normal lines", &NormalsEntity, HasData(Mesh->GetNormalsCount()) },
		{ "Vertices", &VerticesEntity, true }
	};

	const bool bUVLayoutShown = UVLayoutCamera != nullptr && UVLayoutCamera->GetComponent<FECameraComponent>().IsRenderingEnabled();
	int ShownCount = bUVLayoutShown ? 1 : 0;
	for (const Overlay& CurrentOverlay : Overlays)
		ShownCount += *CurrentOverlay.Entity != nullptr && (*CurrentOverlay.Entity)->IsVisible() ? 1 : 0;

	// Button of the menu of overlays, it has the number of overlays that are shown and an arrow.
	const std::string CountText = std::to_string(ShownCount);
	const float NameWidth = ImGui::CalcTextSize("Overlays").x;
	const float CountWidth = ShownCount > 0 ? ImGui::CalcTextSize(CountText.c_str()).x + 12.0f : 0.0f;
	ImGui::SameLine(0.0f, 6.0f);
	if (ImGui::Button("##Overlays", ImVec2(12.0f + NameWidth + (ShownCount > 0 ? 8.0f + CountWidth : 0.0f) + 31.0f, ToolbarHeight)))
		ImGui::OpenPopup("##OverlaysMenu");

	const ImVec2 Min = ImGui::GetItemRectMin();
	const ImVec2 Max = ImGui::GetItemRectMax();
	const float TextY = Min.y + (ToolbarHeight - ImGui::GetFontSize()) / 2.0f;
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddText(ImVec2(Min.x + 12.0f, TextY), FEEditorStyle::Text, "Overlays");
	if (ShownCount > 0)
	{
		const float CountX = Min.x + 12.0f + NameWidth + 8.0f;
		DrawList->AddRectFilled(ImVec2(CountX, TextY - 2.0f), ImVec2(CountX + CountWidth, TextY + ImGui::GetFontSize() + 2.0f), FEEditorStyle::Accent, 9.0f);
		DrawList->AddText(ImVec2(CountX + 6.0f, TextY), FEEditorStyle::TextOnAccent, CountText.c_str());
	}

	const ImVec2 Arrow = ImVec2(Max.x - 16.5f, (Min.y + Max.y) / 2.0f + 1.0f);
	DrawList->AddTriangleFilled(ImVec2(Arrow.x - 4.5f, Arrow.y - 3.0f), ImVec2(Arrow.x + 4.5f, Arrow.y - 3.0f), ImVec2(Arrow.x, Arrow.y + 3.5f), FEEditorStyle::Text);

	ImGui::SetNextWindowPos(ImVec2(Min.x, Max.y + 2.0f));
	// Scene window has no padding, a menu needs it.
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
	if (ImGui::BeginPopup("##OverlaysMenu"))
	{
		// Menu stays open after a click, so several lines can be changed.
		ImGui::PushItemFlag(ImGuiItemFlags_AutoClosePopups, false);
		if (ImGui::MenuItem("Surface", nullptr, SurfaceEntity->IsVisible()))
			SurfaceEntity->SetVisible(!SurfaceEntity->IsVisible());

		ImGui::Separator();
		for (const Overlay& CurrentOverlay : Overlays)
		{
			FEEntity*& Entity = *CurrentOverlay.Entity;
			const bool bShown = Entity != nullptr && Entity->IsVisible();
			if (!ImGui::MenuItem(GetNameWithDataNote(CurrentOverlay.Name, CurrentOverlay.bEnabled).c_str(), nullptr, bShown, CurrentOverlay.bEnabled))
				continue;

			if (Entity == nullptr)
				CreateVertexOverlays(Mesh);

			Entity->SetVisible(!bShown);
		}

		const bool bHasUV = HasData(Mesh->GetUVCount());
		if (ImGui::MenuItem(GetNameWithDataNote("UV layout", bHasUV).c_str(), nullptr, bUVLayoutShown, bHasUV))
		{
			if (UVLayoutCamera == nullptr)
			{
				CreateUVLayoutScene(Mesh);
			}
			else
			{
				UVLayoutCamera->GetComponent<FECameraComponent>().SetRenderingEnabled(!bUVLayoutShown);
			}
		}

		ImGui::PopItemFlag();
		ImGui::EndPopup();
	}
	ImGui::PopStyleVar();

	if (!SurfaceEntity->IsVisible())
		return;

	// Colors of the surface mode and what they mean, after the buttons.
	ImVec2 Position = ImVec2(Max.x + 16.0f, TextY);
	for (const std::pair<ImU32, const char*>& Entry : SurfaceModes[SurfaceMode].Legend)
	{
		const ImVec2 TextSize = ImGui::CalcTextSize(Entry.second);
		DrawList->AddRectFilled(ImVec2(Position.x - 6.0f, Position.y - 3.0f), ImVec2(Position.x + 18.0f + TextSize.x + 6.0f, Position.y + TextSize.y + 3.0f), FEEditorStyle::Dim, 4.0f);
		DrawList->AddRectFilled(ImVec2(Position.x, Position.y + 2.0f), ImVec2(Position.x + 12.0f, Position.y + TextSize.y - 2.0f), Entry.first, 2.0f);
		DrawList->AddText(ImVec2(Position.x + 18.0f, Position.y), FEEditorStyle::TextMuted, Entry.second);
		Position.x += 18.0f + TextSize.x + 12.0f;
	}
}

void MeshViewWindow::RenderBoundingBoxSizes(FEMesh* Mesh)
{
	FEEntity* ViewCamera = CAMERA_SYSTEM.GetMainCamera(Scene);
	if (!BoundingBoxEntity->IsVisible() || ViewCamera == nullptr)
		return;

	FEAABB MeshAABB = Mesh->GetAABB();
	const glm::vec3 Min = MeshAABB.GetMin();
	const glm::vec3 Max = MeshAABB.GetMax();
	// Middle points of three edges of the bounding box that meet in one corner.
	const glm::vec3 EdgeCenters[] = {
		glm::vec3((Min.x + Max.x) / 2.0f, Min.y, Max.z),
		glm::vec3(Max.x, (Min.y + Max.y) / 2.0f, Max.z),
		glm::vec3(Max.x, Min.y, (Min.z + Max.z) / 2.0f)
	};

	const FECameraComponent& CameraComponent = ViewCamera->GetComponent<FECameraComponent>();
	const glm::mat4 ViewProjectionMatrix = CameraComponent.GetProjectionMatrix() * CameraComponent.GetViewMatrix();
	const ImRect View = GetWindow()->ContentRegionRect;
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	for (int i = 0; i < 3; i++)
	{
		const glm::vec4 ClipPosition = ViewProjectionMatrix * glm::vec4(EdgeCenters[i], 1.0f);
		if (ClipPosition.w <= 0.0f)
			continue;

		const std::string Text = GetSizeText(Max[i] - Min[i]);
		const ImVec2 TextSize = ImGui::CalcTextSize(Text.c_str());
		const ImVec2 TextPosition = ImVec2(floorf(View.Min.x + (ClipPosition.x / ClipPosition.w * 0.5f + 0.5f) * View.GetWidth() - TextSize.x / 2.0f),
										   floorf(View.Min.y + (0.5f - ClipPosition.y / ClipPosition.w * 0.5f) * View.GetHeight() - TextSize.y / 2.0f));
		DrawList->AddRectFilled(ImVec2(TextPosition.x - 6.0f, TextPosition.y - 3.0f), ImVec2(TextPosition.x + TextSize.x + 6.0f, TextPosition.y + TextSize.y + 3.0f), FEEditorStyle::Dim, 4.0f);
		DrawList->AddText(TextPosition, FEEditorStyle::Warning, Text.c_str());
	}
}

float MeshViewWindow::RenderStatusBar(FEMesh* Mesh)
{
	struct VertexData
	{
		const char* Name;
		GLuint Count;
		// Shown if mesh does not have that data.
		const char* Warning;
	};

	const VertexData Data[] = {
		{ "Normals", Mesh->GetNormalsCount(), "No normals, lighting will be wrong" },
		{ "Tangents", Mesh->GetTangentsCount(), "No tangents, normal maps will not work" },
		{ "UV", Mesh->GetUVCount(), "No UV, textures can not be used" },
		{ "Colors", Mesh->GetColorCount(), nullptr }
	};

	size_t MemorySize = 0;
	for (const GLuint Count : { Mesh->GetPositionsCount(), Mesh->GetIndicesCount(), Mesh->GetMaterialsIndicesCount(), Data[0].Count, Data[1].Count, Data[2].Count, Data[3].Count })
		MemorySize += HasData(Count) ? Count * sizeof(float) : 0;

	std::vector<FEGameModel*> UsedBy;
	for (const FEUUID& GameModelID : RESOURCE_MANAGER.GetGameModelIDList())
	{
		FEGameModel* GameModel = RESOURCE_MANAGER.GetGameModel(GameModelID);
		if (GameModel->Mesh == Mesh && GameModel->GetTag() != EDITOR_RESOURCE_TAG)
			UsedBy.push_back(GameModel);
	}

	const ImVec4 MutedColor = FEEditorStyle::ToVec4(FEEditorStyle::TextMuted);
	FEAABB MeshAABB = Mesh->GetAABB();
	const glm::vec3 Size = MeshAABB.GetMax() - MeshAABB.GetMin();
	const std::pair<const char*, std::string> Facts[] = {
		{ "Triangles", GetNumberWithSeparators(Mesh->GetVertexCount() / 3) },
		{ "Vertices", GetNumberWithSeparators(Mesh->GetPositionsCount() / 3) },
		{ "Size", GetSizeText(Size.x) + " x " + GetSizeText(Size.y) + " x " + GetSizeText(Size.z) },
		{ "Memory", TextureViewWindow::ReadableSize(MemorySize) }
	};

	const char* Warning = nullptr;
	for (const VertexData& CurrentData : Data)
	{
		if (!HasData(CurrentData.Count) && Warning == nullptr)
			Warning = CurrentData.Warning;
	}

	std::string UsedByText = "Not used by any game model";
	if (UsedBy.size() == 1)
	{
		UsedByText = "Used by " + UsedBy[0]->GetName();
	}
	else if (UsedBy.size() > 1)
	{
		UsedByText = "Used by " + std::to_string(UsedBy.size()) + " game models";
	}

	// Vertex data and game models are in a second line if the window is too narrow for one line.
	const float SidePadding = 14.0f;
	float OneLineWidth = SidePadding * 2.0f + 24.0f + ImGui::CalcTextSize(UsedByText.c_str()).x + (Warning != nullptr ? 24.0f + ImGui::CalcTextSize(Warning).x : 0.0f);
	for (const std::pair<const char*, std::string>& Fact : Facts)
		OneLineWidth += 22.0f + ImGui::CalcTextSize(Fact.first).x + 6.0f + ImGui::CalcTextSize(Fact.second.c_str()).x;

	for (const VertexData& CurrentData : Data)
		OneLineWidth += 24.0f + ImGui::CalcTextSize(CurrentData.Name).x;

	const ImRect Content = GetWindow()->ContentRegionRect;
	const bool bTwoLines = OneLineWidth > Content.GetWidth();
	const float Height = bTwoLines ? 68.0f : 40.0f;
	const ImVec2 Min = ImVec2(Content.Min.x, Content.Max.y - Height);
	const float FirstLineY = Min.y + (40.0f - ImGui::GetFontSize()) / 2.0f;
	const float LastLineY = bTwoLines ? FirstLineY + 28.0f : FirstLineY;
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, Content.Max, FEEditorStyle::Panel);
	DrawList->AddLine(Min, ImVec2(Content.Max.x, Min.y), FEEditorStyle::CardBorder);

	// Each item of a line is placed after the previous one.
	ImGui::SetCursorScreenPos(ImVec2(Min.x + SidePadding - 22.0f, FirstLineY));
	ImGui::Dummy(ImVec2(0.0f, 0.0f));
	for (const std::pair<const char*, std::string>& Fact : Facts)
	{
		ImGui::SameLine(0.0f, 22.0f);
		ImGui::TextColored(MutedColor, "%s", Fact.first);
		ImGui::SameLine(0.0f, 6.0f);
		ImGui::TextUnformatted(Fact.second.c_str());
	}

	if (bTwoLines)
	{
		ImGui::SetCursorScreenPos(ImVec2(Min.x + SidePadding + 9.0f - 24.0f, LastLineY));
		ImGui::Dummy(ImVec2(0.0f, 0.0f));
	}

	for (const VertexData& CurrentData : Data)
	{
		// Name in an outline, crossed out if mesh does not have that data.
		const bool bHasData = HasData(CurrentData.Count);
		ImGui::SameLine(0.0f, 24.0f);
		ImGui::TextColored(bHasData ? FEEditorStyle::ToVec4(FEEditorStyle::Text) : FEEditorStyle::ToVec4(FEEditorStyle::TextDisabled), "%s", CurrentData.Name);
		const ImVec2 TextMin = ImGui::GetItemRectMin();
		const ImVec2 TextMax = ImGui::GetItemRectMax();
		DrawList->AddRect(ImVec2(TextMin.x - 9.0f, TextMin.y - 4.0f), ImVec2(TextMax.x + 9.0f, TextMax.y + 4.0f), bHasData ? FEEditorStyle::ButtonBorder : FEEditorStyle::CardBorder, 12.0f);
		if (!bHasData)
			DrawList->AddLine(ImVec2(TextMin.x - 2.0f, (TextMin.y + TextMax.y) / 2.0f), ImVec2(TextMax.x + 2.0f, (TextMin.y + TextMax.y) / 2.0f), FEEditorStyle::TextDisabled);
	}

	if (Warning != nullptr)
	{
		ImGui::SameLine(0.0f, 24.0f);
		ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::Warning), "%s", Warning);
	}

	// Game models that use the mesh, at the right end of the bar. A click shows them as a menu.
	ImGui::SetCursorScreenPos(ImVec2(Content.Max.x - SidePadding - ImGui::CalcTextSize(UsedByText.c_str()).x, LastLineY));
	ImGui::TextColored(UsedBy.empty() ? MutedColor : FEEditorStyle::ToVec4(FEEditorStyle::Accent), "%s", UsedByText.c_str());
	if (!UsedBy.empty() && ImGui::IsItemClicked())
		ImGui::OpenPopup("##GameModelsOfMesh");

	// Scene window has no padding, a menu needs it.
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
	if (ImGui::BeginPopup("##GameModelsOfMesh"))
	{
		for (size_t i = 0; i < UsedBy.size(); i++)
		{
			if (ImGui::MenuItem((UsedBy[i]->GetName() + "##" + UNIQUE_ID.ToString(UsedBy[i]->GetID())).c_str()))
				EditGameModelPopup::GetInstance().Show(UsedBy[i]);
		}

		ImGui::EndPopup();
	}
	ImGui::PopStyleVar();
	return Height;
}

void MeshViewWindow::RenderUVLayout(const float StatusBarHeight)
{
	if (UVLayoutCamera == nullptr || !UVLayoutCamera->GetComponent<FECameraComponent>().IsRenderingEnabled())
		return;

	// A square picture in the right bottom corner of the view.
	const ImRect Content = GetWindow()->ContentRegionRect;
	const float Side = floorf(std::clamp(Content.GetHeight() * 0.45f, 160.0f, 420.0f));
	const ImVec2 Max = ImVec2(Content.Max.x - 12.0f, Content.Max.y - StatusBarHeight - 12.0f);
	const ImVec2 Min = ImVec2(Max.x - Side, Max.y - Side);
	FECameraComponent& CameraComponent = UVLayoutCamera->GetComponent<FECameraComponent>();
	if (CameraComponent.GetRenderTargetWidth() != static_cast<int>(Side))
		CameraComponent.TryToSetViewportSize(static_cast<int>(Side), static_cast<int>(Side));

	FETexture* Picture = RENDERER.GetCameraResult(UVLayoutCamera);
	if (Picture == nullptr)
		return;

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddImage(static_cast<ImTextureID>(Picture->GetTextureID()), Min, Max, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
	DrawList->AddRect(Min, Max, FEEditorStyle::ButtonBorder);
	// Square of UV from 0 to 1, shader leaves a tenth of the picture around it.
	DrawList->AddRect(ImVec2(Min.x + Side * 0.1f, Min.y + Side * 0.1f), ImVec2(Max.x - Side * 0.1f, Max.y - Side * 0.1f), FEEditorStyle::TextDisabled);
	DrawList->AddText(ImVec2(Min.x + Side * 0.1f, Min.y + Side * 0.1f - ImGui::GetFontSize() - 2.0f), FEEditorStyle::TextMuted, "0, 1");
	DrawList->AddText(ImVec2(Max.x - Side * 0.1f - ImGui::CalcTextSize("1, 0").x, Max.y - Side * 0.1f + 2.0f), FEEditorStyle::TextMuted, "1, 0");
}