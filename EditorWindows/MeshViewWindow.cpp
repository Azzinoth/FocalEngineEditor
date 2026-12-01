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

	ImGui::PushFont(nullptr, 15.0f);
	RenderBoundingBoxSizes(Mesh);
	RenderToolbar(Mesh);
	RenderStatusBar(Mesh);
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
	ImGui::SetNextItemWidth(176.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, (34.0f - ImGui::GetFontSize()) / 2.0f));
	// Scene window has no padding, a list needs it.
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
	if (ImGui::BeginCombo("##SurfaceMode", SurfaceModes[SurfaceMode].Name))
	{
		for (int i = 0; i < static_cast<int>(SurfaceModes.size()); i++)
		{
			const bool bHasData = SurfaceModes[i].GetDataCount == nullptr || HasData((Mesh->*SurfaceModes[i].GetDataCount)());
			const std::string Text = bHasData ? SurfaceModes[i].Name : std::string(SurfaceModes[i].Name) + "  (mesh has no such data)";
			if (ImGui::Selectable(Text.c_str(), i == SurfaceMode, bHasData ? ImGuiSelectableFlags_None : ImGuiSelectableFlags_Disabled))
				SetSurfaceMode(i);
		}

		ImGui::EndCombo();
	}
	ImGui::PopStyleVar(2);
}

void MeshViewWindow::RenderToolbar(FEMesh* Mesh)
{
	const std::pair<const char*, FEEntity*> Toggles[] = {
		{ "Surface", SurfaceEntity },
		{ "Wireframe", WireframeEntity },
		{ "Bounding box", BoundingBoxEntity }
	};

	// A window that is not docked has a title bar above its content.
	ImGui::SetCursorPos(ImVec2(10.0f, ImGui::GetCursorStartPos().y + 10.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(14.0f, 0.0f));
	for (size_t i = 0; i < 3; i++)
	{
		if (i > 0)
			ImGui::SameLine(0.0f, 6.0f);

		const bool bShown = Toggles[i].second->IsVisible();
		ImGui::PushStyleColor(ImGuiCol_Button, bShown ? FEEditorStyle::Accent : FEEditorStyle::Button);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, bShown ? FEEditorStyle::AccentHovered : FEEditorStyle::ButtonHovered);
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, bShown ? FEEditorStyle::AccentHovered : FEEditorStyle::ButtonHovered);
		ImGui::PushStyleColor(ImGuiCol_Text, bShown ? FEEditorStyle::TextOnAccent : FEEditorStyle::Text);
		if (ImGui::Button(Toggles[i].first, ImVec2(0.0f, 34.0f)))
			Toggles[i].second->SetVisible(!bShown);
		ImGui::PopStyleColor(4);

		// How the surface is drawn, right after its button.
		if (i == 0)
		{
			ImGui::SameLine(0.0f, 1.0f);
			RenderSurfaceModeList(Mesh);
		}
	}
	ImGui::PopStyleVar();

	if (!SurfaceEntity->IsVisible())
		return;

	// Colors of the surface mode and what they mean, under the buttons.
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	ImVec2 Position = ImVec2(ImGui::GetWindowPos().x + 16.0f, ImGui::GetItemRectMax().y + 14.0f);
	for (const std::pair<ImU32, const char*>& Entry : SurfaceModes[SurfaceMode].Legend)
	{
		const ImVec2 TextSize = ImGui::CalcTextSize(Entry.second);
		DrawList->AddRectFilled(ImVec2(Position.x - 6.0f, Position.y - 3.0f), ImVec2(Position.x + 18.0f + TextSize.x + 6.0f, Position.y + TextSize.y + 3.0f), FEEditorStyle::Dim, 4.0f);
		DrawList->AddRectFilled(ImVec2(Position.x, Position.y + 2.0f), ImVec2(Position.x + 12.0f, Position.y + TextSize.y - 2.0f), Entry.first, 2.0f);
		DrawList->AddText(ImVec2(Position.x + 18.0f, Position.y), FEEditorStyle::TextMuted, Entry.second);
		Position.x += 18.0f + TextSize.x + 18.0f;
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

void MeshViewWindow::RenderStatusBar(FEMesh* Mesh)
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
}