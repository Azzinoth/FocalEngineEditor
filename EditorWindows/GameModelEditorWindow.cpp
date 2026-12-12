#include "GameModelEditorWindow.h"
#include "SelectPopups.h"
#include "../FEEditor.h"

FEMesh** GameModelEditorWindow::MeshToModify = nullptr;

FEMaterial** GameModelEditorWindow::MaterialToModify = nullptr;
FEMaterial** GameModelEditorWindow::BillboardMaterialToModify = nullptr;

static const ImU32 LevelColors[4] = { IM_COL32(0x2B, 0x9F, 0xD9, 255), IM_COL32(0x3B, 0xB5, 0x8C, 255), IM_COL32(0xC9, 0xA2, 0x27, 255), IM_COL32(0xC9, 0x6F, 0x4A, 255) };
static const ImU32 BillboardLevelColor = IM_COL32(0x8E, 0x6B, 0xBF, 255);
// Background of what is drawn over the view.
static const ImU32 OverlayColor = IM_COL32(0x16, 0x18, 0x1C, 235);
static const float OverlayMargin = 14.0f;
static const float OverlayPadding = 16.0f;
static const float SettingsWidth = 612.0f;
static const float SettingsHeaderHeight = 46.0f;
static const float SmallFontSize = 16.0f;

static float GetTextWidth(const std::string& Text, const float FontSize)
{
	return ImGui::GetFont()->CalcTextSizeA(FontSize, FLT_MAX, 0.0f, Text.c_str()).x;
}

// MaxWidth 0 means that the text is not cut.
static void RenderTextAt(const ImVec2 Position, const ImU32 Color, const std::string& Text, const float FontSize, const float MaxWidth = 0.0f)
{
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	if (MaxWidth > 0.0f)
		DrawList->PushClipRect(ImVec2(Position.x, Position.y - 2.0f), ImVec2(Position.x + MaxWidth, Position.y + FontSize + 4.0f), true);

	DrawList->AddText(ImGui::GetFont(), FontSize, ImVec2(floorf(Position.x), floorf(Position.y)), Color, Text.c_str());
	if (MaxWidth > 0.0f)
		DrawList->PopClipRect();
}

static float GetButtonWidth(const std::string& Name, const float FontSize)
{
	return GetTextWidth(Name, FontSize) + 24.0f;
}

static bool RenderButtonAt(const char* ID, const std::string& Name, const ImVec2 Min, const ImVec2 Size, const float FontSize, const bool bPrimary = false)
{
	ImGui::SetCursorScreenPos(Min);
	const bool bPressed = ImGui::InvisibleButton(ID, Size);
	const bool bHovered = ImGui::IsItemHovered();
	const ImVec2 Max = ImVec2(Min.x + Size.x, Min.y + Size.y);

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	if (bPrimary)
	{
		DrawList->AddRectFilled(Min, Max, bHovered ? FEEditorStyle::PrimaryButtonHovered : FEEditorStyle::PrimaryButton, 4.0f);
	}
	else
	{
		DrawList->AddRectFilled(Min, Max, bHovered ? FEEditorStyle::ButtonHovered : FEEditorStyle::Button, 4.0f);
		DrawList->AddRect(Min, Max, FEEditorStyle::ButtonBorder, 4.0f);
	}

	RenderTextAt(ImVec2(Min.x + (Size.x - GetTextWidth(Name, FontSize)) / 2.0f, Min.y + (Size.y - FontSize) / 2.0f), FEEditorStyle::Text, Name, FontSize);
	return bPressed;
}

static bool RenderTrashButtonAt(const char* ID, const ImVec2 Min, const float Size)
{
	ImGui::SetCursorScreenPos(Min);
	const bool bPressed = ImGui::InvisibleButton(ID, ImVec2(Size, Size));
	const bool bHovered = ImGui::IsItemHovered();
	const ImVec2 Max = ImVec2(Min.x + Size, Min.y + Size);

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, Max, bHovered ? FEEditorStyle::DangerButton : FEEditorStyle::Button, 4.0f);
	if (!bHovered)
		DrawList->AddRect(Min, Max, FEEditorStyle::ButtonBorder, 4.0f);

	const float X = floorf(Min.x + Size / 2.0f);
	const float Y = floorf(Min.y + Size / 2.0f);
	const ImU32 Color = bHovered ? IM_COL32(255, 255, 255, 255) : FEEditorStyle::TextMuted;
	DrawList->AddRectFilled(ImVec2(X - 3.0f, Y - 9.0f), ImVec2(X + 3.0f, Y - 7.0f), Color);
	DrawList->AddRectFilled(ImVec2(X - 8.0f, Y - 7.0f), ImVec2(X + 8.0f, Y - 5.0f), Color);
	DrawList->AddRectFilled(ImVec2(X - 6.0f, Y - 3.0f), ImVec2(X + 6.0f, Y + 9.0f), Color, 1.0f);
	return bPressed;
}

static void RenderPictureAt(FETexture* Texture, const ImVec2 Min, const float Size, const ImU32 BorderColor)
{
	const ImVec2 Max = ImVec2(Min.x + Size, Min.y + Size);
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, Max, FEEditorStyle::Background);
	if (Texture != nullptr)
		DrawList->AddImage(Texture->GetTextureID(), Min, Max, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));

	DrawList->AddRect(Min, Max, BorderColor);
}

// Picture of a resource, a click on it is a request to change the resource.
static bool RenderPictureButtonAt(const char* ID, FETexture* Texture, const ImVec2 Min, const float Size)
{
	ImGui::SetCursorScreenPos(Min);
	const bool bPressed = ImGui::InvisibleButton(ID, ImVec2(Size, Size));
	RenderPictureAt(Texture, Min, Size, ImGui::IsItemHovered() ? FEEditorStyle::Accent : FEEditorStyle::CardBorder);
	return bPressed;
}

static bool RenderFieldAt(const char* ID, const ImVec2 Min, const float Width, float& Value, const float Speed, const float MinValue, const float MaxValue, const char* Format)
{
	ImGui::SetCursorScreenPos(Min);
	ImGui::SetNextItemWidth(Width);
	ImGui::PushStyleColor(ImGuiCol_FrameBg, FEEditorStyle::Background);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 7.0f));
	const bool bChanged = ImGui::DragFloat(ID, &Value, Speed, MinValue, MaxValue, Format, ImGuiSliderFlags_AlwaysClamp);
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();
	return bChanged;
}

static void RenderCardAt(const ImVec2 Min, const ImVec2 Size)
{
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, ImVec2(Min.x + Size.x, Min.y + Size.y), FEEditorStyle::Card, 4.0f);
	DrawList->AddRect(Min, ImVec2(Min.x + Size.x, Min.y + Size.y), FEEditorStyle::CardBorder, 4.0f);
}

// Arrow of the settings, it is in a square of 30.
static void RenderFoldArrowAt(const ImVec2 Min, const ImGuiDir Direction, const bool bHovered)
{
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	if (bHovered)
		DrawList->AddRectFilled(Min, ImVec2(Min.x + 30.0f, Min.y + 30.0f), FEEditorStyle::ButtonHovered, 4.0f);

	const float Offset = (30.0f - ImGui::GetFontSize()) / 2.0f;
	ImGui::RenderArrow(DrawList, ImVec2(Min.x + Offset, Min.y + Offset), FEEditorStyle::Text, Direction);
}

static void ShowToolTipWithPadding(const char* Text)
{
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
	ShowToolTip(Text);
	ImGui::PopStyleVar();
}

static std::string GetDistanceText(const float Distance)
{
	char Buffer[32] = {};
	if (Distance >= 100.0f || fabsf(Distance - roundf(Distance)) < 0.05f)
	{
		sprintf_s(Buffer, "%d m", static_cast<int>(roundf(Distance)));
	}
	else
	{
		sprintf_s(Buffer, "%.1f m", Distance);
	}

	return Buffer;
}

void GameModelEditorWindow::ChangeMeshCallback(const std::vector<FEObject*> SelectionsResult)
{
	if (MeshToModify == nullptr)
		return;

	if (SelectionsResult.size() == 1 && SelectionsResult[0]->GetType() == FE_MESH)
	{
		FEMesh* SelectedMesh = RESOURCE_MANAGER.GetMesh(SelectionsResult[0]->GetID());
		if (SelectedMesh == nullptr)
			return;

		*MeshToModify = SelectedMesh;
	}
}

void GameModelEditorWindow::ChangeMaterialCallback(const std::vector<FEObject*> SelectionsResult)
{
	if (SelectionsResult.size() == 1 && SelectionsResult[0]->GetType() == FE_MATERIAL)
	{
		FEMaterial* SelectedMaterial = RESOURCE_MANAGER.GetMaterial(SelectionsResult[0]->GetID());
		if (SelectedMaterial == nullptr)
			return;

		*MaterialToModify = SelectedMaterial;
	}
}

void GameModelEditorWindow::ChangeBillboardMaterialCallback(const std::vector<FEObject*> SelectionsResult)
{
	if (SelectionsResult.size() == 1 && SelectionsResult[0]->GetType() == FE_MATERIAL)
	{
		FEMaterial* SelectedMaterial = RESOURCE_MANAGER.GetMaterial(SelectionsResult[0]->GetID());
		if (SelectedMaterial == nullptr)
			return;

		*BillboardMaterialToModify = SelectedMaterial;
	}
}

GameModelEditorWindow::GameModelEditorWindow(FEGameModel* GameModel) : FEAssetViewWindow(GameModel == nullptr ? nullptr : CreateViewScene("Game model view scene"))
{
	if (GameModel == nullptr)
		return;

	GameModelID = GameModel->GetID();
	bFloatingAtStart = true;
	FloatingSize = 0.75f;

	TemporaryModel = new FEGameModel(nullptr, nullptr, "tempGameModel");
	TemporaryModel->SetMaterial(GameModel->GetMaterial());
	TemporaryModel->SetBillboardMaterial(GameModel->GetBillboardMaterial());
	TemporaryModel->SetScaleFactor(GameModel->GetScaleFactor());
	UpdatedMaterial = GameModel->GetMaterial();
	UpdatedBillboardMaterial = GameModel->GetBillboardMaterial();
	TemporaryModel->SetUsingLOD(GameModel->IsUsingLOD());
	TemporaryModel->SetBillboardZeroRotation(GameModel->GetBillboardZeroRotation());
	TemporaryModel->SetCullDistance(GameModel->GetCullDistance());

	for (size_t i = 0; i < GameModel->GetMaxLODCount(); i++)
	{
		TemporaryModel->SetLODMesh(i, GameModel->GetLODMesh(i));
		TemporaryModel->SetIsLODBillboard(i, GameModel->IsLODBillboard(i));
		TemporaryModel->SetLODMaxDrawDistance(i, GameModel->GetLODMaxDrawDistance(i));
		UpdatedLODMeshes.push_back(GameModel->GetLODMesh(i));
	}

	// ************** Drag&Drop **************
	LODMeshCallbackInfo.resize(GameModel->GetMaxLODCount());
	LODMeshTarget.resize(GameModel->GetMaxLODCount());
	for (size_t i = 0; i < GameModel->GetMaxLODCount(); i++)
	{
		LODMeshCallbackInfo[i].LODLevel = static_cast<int>(i);
		LODMeshCallbackInfo[i].Window = this;
		LODMeshTarget[i] = DRAG_AND_DROP_MANAGER.AddTarget(FE_MESH, DragAndDropLODMeshCallback, reinterpret_cast<void**>(&LODMeshCallbackInfo[i]), "Drop to assign LOD" + std::to_string(i) + " mesh");
	}

	MaterialCallbackInfo.bBillboardMaterial = false;
	MaterialCallbackInfo.Window = this;

	BillboardMaterialCallbackInfo.bBillboardMaterial = true;
	BillboardMaterialCallbackInfo.Window = this;

	MaterialTarget = DRAG_AND_DROP_MANAGER.AddTarget(FE_MATERIAL, DragAndDropMaterialCallback, reinterpret_cast<void**>(&MaterialCallbackInfo), "Drop to assign material");
	BillboardMaterialTarget = DRAG_AND_DROP_MANAGER.AddTarget(FE_MATERIAL, DragAndDropMaterialCallback, reinterpret_cast<void**>(&BillboardMaterialCallbackInfo), "Drop to assign billboard material");
	// ************** Drag&Drop END **************

	PreviewGameModel = RESOURCE_MANAGER.CreateGameModel(GameModel->GetLODMesh(0), GameModel->GetMaterial(), "Game model view preview");
	RESOURCE_MANAGER.SetTag(PreviewGameModel, EDITOR_RESOURCE_TAG);
	PreviewEntity = Scene->CreateEntity("Game model view preview");
	PreviewEntity->AddComponent<FEGameModelComponent>(PreviewGameModel);

	AddViewSkyDome();
	AddViewLight(glm::vec3(-40.0f, 10.0f, 0.0f), 4.3f)->GetComponent<FELightComponent>().SetCastShadows(false);

	FEEntity* ViewCamera = InjectModelViewCamera();
	if (ViewCamera != nullptr && GameModel->GetLODMesh(0) != nullptr)
	{
		ViewCamera->GetComponent<FECameraComponent>().SetDistanceFogEnabled(false);
		FEAABB MeshAABB = GameModel->GetLODMesh(0)->GetAABB();
		const float Scale = GameModel->GetScaleFactor();
		SetViewCameraTarget(MeshAABB.GetCenter() * Scale, glm::length(MeshAABB.GetMax() - MeshAABB.GetMin()) * Scale * 1.15f);
	}
}

GameModelEditorWindow::~GameModelEditorWindow()
{
	DeleteViewScene();
	RESOURCE_MANAGER.DeleteGameModel(PreviewGameModel);
	delete TemporaryModel;

	for (size_t i = 0; i < LODMeshTarget.size(); i++)
		delete LODMeshTarget[i];

	delete MaterialTarget;
	delete BillboardMaterialTarget;
}

void GameModelEditorWindow::Open(FEGameModel* GameModel)
{
	const std::string WindowCaption = "Game model: " + GameModel->GetName() + "##" + UNIQUE_ID.ToString(GameModel->GetID());
	if (FE_IMGUI_WINDOW_MANAGER.GetWindowByCaption(WindowCaption) != nullptr)
	{
		ImGui::SetWindowFocus(WindowCaption.c_str());
		return;
	}

	GameModelEditorWindow* NewWindow = new GameModelEditorWindow(GameModel);
	NewWindow->SetCaption(WindowCaption);
	EDITOR.RegisterEditorSceneWindow(NewWindow);
}

size_t GameModelEditorWindow::GetLevelCount()
{
	if (!TemporaryModel->IsUsingLOD())
		return 1;

	return std::max(static_cast<size_t>(1), TemporaryModel->GetLODCount());
}

bool GameModelEditorWindow::HasBillboardLevel()
{
	return TemporaryModel->IsUsingLOD() && TemporaryModel->IsLODBillboard(GetLevelCount() - 1);
}

// Takes what the selection window or drag and drop has set.
void GameModelEditorWindow::ApplyUpdatedResources()
{
	if (UpdatedMaterial != TemporaryModel->GetMaterial())
		TemporaryModel->SetMaterial(UpdatedMaterial);

	if (UpdatedBillboardMaterial != TemporaryModel->GetBillboardMaterial())
		TemporaryModel->SetBillboardMaterial(UpdatedBillboardMaterial);

	for (size_t i = 0; i < TemporaryModel->GetMaxLODCount(); i++)
	{
		if (UpdatedLODMeshes[i] == TemporaryModel->GetLODMesh(i))
			continue;

		// New level takes the far half of the distance of the level before it.
		if (i > 0 && TemporaryModel->GetLODMesh(i) == nullptr)
		{
			const float PreviousLevelStart = i > 1 ? TemporaryModel->GetLODMaxDrawDistance(i - 2) : 0.0f;
			TemporaryModel->SetLODMaxDrawDistance(i - 1, (PreviousLevelStart + TemporaryModel->GetCullDistance()) / 2.0f);
		}

		TemporaryModel->SetLODMesh(i, UpdatedLODMeshes[i]);
	}
}

// Every level keeps a part of the distance, the last one ends at the cull distance.
void GameModelEditorWindow::CorrectLevelDistances()
{
	if (!TemporaryModel->IsUsingLOD())
		return;

	const size_t LevelCount = GetLevelCount();
	const float CullDistance = TemporaryModel->GetCullDistance();
	const float MinLevelSpan = std::min(0.1f, CullDistance / static_cast<float>(LevelCount * 2));
	float LevelStart = 0.0f;
	for (size_t i = 0; i + 1 < LevelCount; i++)
	{
		const float MaxAllowed = CullDistance - MinLevelSpan * static_cast<float>(LevelCount - 1 - i);
		const float Corrected = std::clamp(TemporaryModel->GetLODMaxDrawDistance(i), LevelStart + MinLevelSpan, MaxAllowed);
		if (Corrected != TemporaryModel->GetLODMaxDrawDistance(i))
			TemporaryModel->SetLODMaxDrawDistance(i, Corrected);

		LevelStart = Corrected;
	}

	if (TemporaryModel->GetLODMaxDrawDistance(LevelCount - 1) != CullDistance)
		TemporaryModel->SetLODMaxDrawDistance(LevelCount - 1, CullDistance);
}

void GameModelEditorWindow::SetUsingLevels(const bool bUseLevels)
{
	if (bUseLevels == TemporaryModel->IsUsingLOD())
		return;

	if (!bUseLevels)
	{
		for (size_t i = 1; i < TemporaryModel->GetMaxLODCount(); i++)
		{
			UpdatedLODMeshes[i] = nullptr;
			TemporaryModel->SetIsLODBillboard(i, false);
		}

		UpdatedBillboardMaterial = nullptr;
		TemporaryModel->SetBillboardMaterial(nullptr);
		bCameraStaysWhenLODLevelChanges = false;
	}

	TemporaryModel->SetUsingLOD(bUseLevels);
}

void GameModelEditorWindow::ShowMeshSelection(const size_t LevelIndex)
{
	UpdatedLODMeshes[LevelIndex] = TemporaryModel->GetLODMesh(LevelIndex);
	MeshToModify = &UpdatedLODMeshes[LevelIndex];
	SELECT_FEOBJECT_POPUP.Show(FE_MESH, ChangeMeshCallback, UpdatedLODMeshes[LevelIndex]);
}

void GameModelEditorWindow::ShowMaterialSelection()
{
	UpdatedMaterial = TemporaryModel->GetMaterial();
	MaterialToModify = &UpdatedMaterial;
	SELECT_FEOBJECT_POPUP.Show(FE_MATERIAL, ChangeMaterialCallback, UpdatedMaterial);
}

// Only materials with the PBR shader can be on a billboard.
void GameModelEditorWindow::ShowBillboardMaterialSelection()
{
	UpdatedBillboardMaterial = TemporaryModel->GetBillboardMaterial();

	const std::vector<FEUUID> MaterialList = RESOURCE_MANAGER.GetMaterialIDList();
	std::vector<FEObject*> SuitableMaterials;
	for (size_t i = 0; i < MaterialList.size(); i++)
	{
		if (RESOURCE_MANAGER.GetMaterial(MaterialList[i])->Shader->GetID() == FEEngineResourceIDs::PBRShader)
			SuitableMaterials.push_back(RESOURCE_MANAGER.GetMaterial(MaterialList[i]));
	}

	BillboardMaterialToModify = &UpdatedBillboardMaterial;
	SELECT_FEOBJECT_POPUP.Show(FE_MATERIAL, ChangeBillboardMaterialCallback, UpdatedBillboardMaterial, SuitableMaterials);
}

void GameModelEditorWindow::ApplyChanges()
{
	FEGameModel* GameModel = RESOURCE_MANAGER.GetGameModel(GameModelID);
	GameModel->SetDirtyFlag(true);
	GameModel->Mesh = TemporaryModel->Mesh;
	GameModel->SetUsingLOD(TemporaryModel->IsUsingLOD());
	GameModel->SetCullDistance(TemporaryModel->GetCullDistance());

	// Distance is set after the billboard flag, the flag sets the distance of its level to the cull distance.
	for (size_t i = 0; i < TemporaryModel->GetMaxLODCount(); i++)
	{
		GameModel->SetLODMesh(i, TemporaryModel->GetLODMesh(i));
		GameModel->SetIsLODBillboard(i, TemporaryModel->IsLODBillboard(i));
		GameModel->SetLODMaxDrawDistance(i, TemporaryModel->GetLODMaxDrawDistance(i));
	}

	GameModel->SetMaterial(TemporaryModel->GetMaterial());
	GameModel->SetBillboardMaterial(TemporaryModel->GetBillboardMaterial());
	GameModel->SetScaleFactor(TemporaryModel->GetScaleFactor());
	GameModel->SetBillboardZeroRotation(TemporaryModel->GetBillboardZeroRotation());
	PREVIEW_MANAGER.CreateGameModelPreview(GameModelID);
}

void GameModelEditorWindow::UpdateView()
{
	FEEntity* ViewCamera = CAMERA_SYSTEM.GetMainCamera(Scene);
	if (ViewCamera == nullptr)
		return;

	// Game model is at the origin of the scene.
	const glm::vec3 CameraPosition = ViewCamera->GetComponent<FETransformComponent>().GetPosition(FE_WORLD_SPACE);
	CameraDistance = glm::length(CameraPosition);
	if (StartCameraDistance == 0.0f)
		StartCameraDistance = CameraDistance;

	if (!bCameraStaysWhenLODLevelChanges)
		CameraDistanceForLODLevel = CameraDistance;

	LODLevelInView = 0;
	if (TemporaryModel->IsUsingLOD())
	{
		const size_t LevelCount = GetLevelCount();
		while (LODLevelInView + 1 < LevelCount && CameraDistanceForLODLevel > TemporaryModel->GetLODMaxDrawDistance(LODLevelInView))
			LODLevelInView++;
	}

	bCulled = CameraDistanceForLODLevel > TemporaryModel->GetCullDistance();
	const bool bBillboard = TemporaryModel->IsUsingLOD() && TemporaryModel->IsLODBillboard(LODLevelInView);
	FEMesh* Mesh = TemporaryModel->GetLODMesh(LODLevelInView);
	FEMaterial* Material = bBillboard ? TemporaryModel->GetBillboardMaterial() : TemporaryModel->GetMaterial();
	PreviewEntity->SetVisible(Mesh != nullptr && Material != nullptr && !bCulled);
	if (Mesh == nullptr || Material == nullptr)
		return;

	PreviewGameModel->Mesh = Mesh;
	PreviewGameModel->SetMaterial(Material);

	// A billboard is turned to the camera around the vertical axis, the same way as instanced rendering does it.
	float Rotation = 0.0f;
	if (bBillboard)
		Rotation = -glm::degrees(atan2f(CameraPosition.z, CameraPosition.x)) - 270.0f - TemporaryModel->GetBillboardZeroRotation();

	FETransformComponent& PreviewTransform = PreviewEntity->GetComponent<FETransformComponent>();
	PreviewTransform.SetScale(glm::vec3(TemporaryModel->GetScaleFactor()));
	PreviewTransform.SetRotation(glm::vec3(0.0f, Rotation, 0.0f));
}

void GameModelEditorWindow::SetCameraDistance(const float Distance)
{
	FEEntity* ViewCamera = CAMERA_SYSTEM.GetMainCamera(Scene);
	if (ViewCamera == nullptr || !ViewCamera->HasComponent<FENativeScriptComponent>())
		return;

	FENativeScriptComponent& CameraScript = ViewCamera->GetComponent<FENativeScriptComponent>();
	glm::vec3 Target = glm::vec3(0.0f);
	CameraScript.GetVariableValue("TargetPosition", Target);
	const glm::vec3 Direction = glm::normalize(ViewCamera->GetComponent<FETransformComponent>().GetPosition(FE_WORLD_SPACE) - Target);
	// Camera turns around Target and the game model is at the origin: length(Target + Direction * X) = Distance.
	const float Along = glm::dot(Target, Direction);
	const float Root = Along * Along - glm::dot(Target, Target) + Distance * Distance;
	CameraScript.SetVariableValue("DistanceToModel", std::max(0.01f, sqrtf(std::max(0.0f, Root)) - Along));
}

void GameModelEditorWindow::SetCameraDistanceForLODLevel(const float Distance)
{
	if (bCameraStaysWhenLODLevelChanges)
	{
		CameraDistanceForLODLevel = Distance;
	}
	else
	{
		SetCameraDistance(Distance);
	}
}

void GameModelEditorWindow::ShowLODLevel(const size_t LevelIndex)
{
	if (LevelIndex > 0)
	{
		SetCameraDistanceForLODLevel(TemporaryModel->GetLODMaxDrawDistance(LevelIndex - 1) * 1.001f + 0.001f);
	}
	else
	{
		SetCameraDistanceForLODLevel(std::min(StartCameraDistance, TemporaryModel->GetLODMaxDrawDistance(0) * 0.9f));
	}
}

void GameModelEditorWindow::RenderLODLevelInView(const ImVec2 Min)
{
	const bool bUsingLOD = TemporaryModel->IsUsingLOD();
	const bool bBillboard = bUsingLOD && TemporaryModel->IsLODBillboard(LODLevelInView);
	const size_t LevelCount = bUsingLOD ? GetLevelCount() : 0;
	FEMesh* Mesh = TemporaryModel->GetLODMesh(LODLevelInView);
	ImDrawList* DrawList = ImGui::GetWindowDrawList();

	float X = Min.x;
	for (size_t i = 0; i < LevelCount; i++)
	{
		const std::string Title = TemporaryModel->IsLODBillboard(i) ? "Billboard" : "LOD " + std::to_string(i);
		const ImU32 LevelColor = TemporaryModel->IsLODBillboard(i) ? BillboardLevelColor : LevelColors[i];
		const bool bInView = i == LODLevelInView && !bCulled;
		const float Width = GetTextWidth(Title, SmallFontSize) + (bInView ? 28.0f : 44.0f);
		const ImVec2 SegmentMin = ImVec2(X, Min.y);
		const ImVec2 SegmentMax = ImVec2(X + Width, Min.y + 34.0f);

		ImGui::SetCursorScreenPos(SegmentMin);
		ImGui::PushID(static_cast<int>(i));
		if (ImGui::InvisibleButton("##ShowLODLevel", ImVec2(Width, 34.0f)))
			ShowLODLevel(i);
		ImGui::PopID();
		const bool bHovered = ImGui::IsItemHovered();
		if (!bInView)
			ShowToolTipWithPadding(bCameraStaysWhenLODLevelChanges ? "Show this LOD level, the camera stays" : "Move the camera to this LOD level");

		ImDrawFlags Corners = ImDrawFlags_RoundCornersNone;
		if (i == 0)
			Corners |= ImDrawFlags_RoundCornersLeft;

		if (i + 1 == LevelCount)
			Corners |= ImDrawFlags_RoundCornersRight;

		// The level that is in the view is filled with its color.
		if (bInView)
		{
			DrawList->AddRectFilled(SegmentMin, SegmentMax, LevelColor, 6.0f, Corners);
			RenderTextAt(ImVec2(X + 14.0f, Min.y + 9.0f), FEEditorStyle::TextOnAccent, Title, SmallFontSize);
		}
		else
		{
			DrawList->AddRectFilled(SegmentMin, SegmentMax, bHovered ? FEEditorStyle::ButtonHovered : OverlayColor, 6.0f, Corners);
			DrawList->AddRectFilled(ImVec2(X + 14.0f, Min.y + 12.0f), ImVec2(X + 24.0f, Min.y + 22.0f), LevelColor, 2.0f);
			RenderTextAt(ImVec2(X + 30.0f, Min.y + 9.0f), bHovered ? FEEditorStyle::Text : FEEditorStyle::TextMuted, Title, SmallFontSize);
		}

		X += Width + 1.0f;
	}

	if (bUsingLOD)
		X += 8.0f;

	std::string Text = bUsingLOD ? "" : "Mesh   ";
	if (bCulled)
	{
		Text = "Not drawn after " + GetDistanceText(TemporaryModel->GetCullDistance()) + "   ";
	}
	else if (!bBillboard && Mesh != nullptr)
	{
		Text += GetNumberWithSeparators(Mesh->GetVertexCount() / 3) + " triangles   ";
	}

	// Distance of the LOD level is named when it is not the distance of the camera.
	const std::string LODDistanceText = bCameraStaysWhenLODLevelChanges ? "as seen from " + GetDistanceText(CameraDistanceForLODLevel) + "   " : "";
	const float LODDistanceX = X + 14.0f + GetTextWidth(Text, SmallFontSize);
	Text += LODDistanceText + "camera at " + GetDistanceText(CameraDistance);
	DrawList->AddRectFilled(ImVec2(X, Min.y), ImVec2(X + GetTextWidth(Text, SmallFontSize) + 28.0f, Min.y + 34.0f), FEEditorStyle::Dim, 6.0f);
	RenderTextAt(ImVec2(X + 14.0f, Min.y + 9.0f), FEEditorStyle::Text, Text, SmallFontSize);
	RenderTextAt(ImVec2(LODDistanceX, Min.y + 9.0f), FEEditorStyle::Accent, LODDistanceText, SmallFontSize);
}

void GameModelEditorWindow::RenderMaterialCard(const ImVec2 Min, const float Width)
{
	FEMaterial* Material = TemporaryModel->GetMaterial();
	RenderCardAt(Min, ImVec2(Width, MaterialCardHeight));
	if (RenderPictureButtonAt("##MaterialPicture", Material == nullptr ? RESOURCE_MANAGER.NoTexture : PREVIEW_MANAGER.GetMaterialPreview(Material->GetID()), ImVec2(Min.x + 10.0f, Min.y + 10.0f), 72.0f))
		ShowMaterialSelection();
	MaterialTarget->StickToItem();

	const float ButtonHeight = 34.0f;
	const float ButtonWidth = GetButtonWidth("Change...", SmallFontSize);
	const float TextX = Min.x + 96.0f;
	const float TextWidth = Width - 96.0f - ButtonWidth - 28.0f;
	RenderTextAt(ImVec2(TextX, Min.y + 10.0f), FEEditorStyle::TextMuted, "Material", SmallFontSize);
	RenderTextAt(ImVec2(TextX, Min.y + 32.0f), FEEditorStyle::Text, Material == nullptr ? "No material" : Material->GetName(), ImGui::GetFontSize(), TextWidth);
	if (Material != nullptr && Material->Shader != nullptr)
		RenderTextAt(ImVec2(TextX, Min.y + 62.0f), FEEditorStyle::TextMuted, "Shader: " + Material->Shader->GetName(), SmallFontSize, TextWidth);

	if (RenderButtonAt("##ChangeMaterial", "Change...", ImVec2(Min.x + Width - ButtonWidth - 14.0f, Min.y + (MaterialCardHeight - ButtonHeight) / 2.0f), ImVec2(ButtonWidth, ButtonHeight), SmallFontSize))
		ShowMaterialSelection();
}

void GameModelEditorWindow::RenderLevelRow(const size_t LevelIndex, const ImVec2 Min, const float Width)
{
	const size_t LevelCount = GetLevelCount();
	const bool bUsingLOD = TemporaryModel->IsUsingLOD();
	const bool bBillboard = bUsingLOD && TemporaryModel->IsLODBillboard(LevelIndex);
	const bool bLastLevel = LevelIndex + 1 == LevelCount;
	const bool bInView = bUsingLOD && LevelIndex == LODLevelInView && !bCulled;
	FEMesh* Mesh = TemporaryModel->GetLODMesh(LevelIndex);
	FEMaterial* BillboardMaterial = TemporaryModel->GetBillboardMaterial();
	const ImVec2 Max = ImVec2(Min.x + Width, Min.y + LevelRowHeight);

	ImGui::PushID(static_cast<int>(LevelIndex));
	RenderCardAt(Min, ImVec2(Width, LevelRowHeight));
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, ImVec2(Min.x + 5.0f, Max.y), bBillboard ? BillboardLevelColor : LevelColors[LevelIndex], 4.0f, ImDrawFlags_RoundCornersLeft);
	if (bInView)
		DrawList->AddRect(Min, Max, FEEditorStyle::Accent, 4.0f, 0, 1.5f);

	// A billboard is a flat picture, so its row is about its material.
	const ImVec2 PictureMin = ImVec2(Min.x + 14.0f, Min.y + 10.0f);
	bool bChangeRequested = false;
	if (bBillboard)
	{
		bChangeRequested = RenderPictureButtonAt("##LevelPicture", BillboardMaterial == nullptr ? RESOURCE_MANAGER.NoTexture : PREVIEW_MANAGER.GetMaterialPreview(BillboardMaterial->GetID()), PictureMin, 56.0f);
		BillboardMaterialTarget->StickToItem();
	}
	else
	{
		bChangeRequested = RenderPictureButtonAt("##LevelPicture", Mesh == nullptr ? RESOURCE_MANAGER.NoTexture : PREVIEW_MANAGER.GetMeshPreview(Mesh->GetID()), PictureMin, 56.0f);
		LODMeshTarget[LevelIndex]->StickToItem();
	}

	std::string Title = "Mesh";
	if (bBillboard)
	{
		Title = "Billboard";
	}
	else if (bUsingLOD)
	{
		Title = "LOD " + std::to_string(LevelIndex);
	}

	std::string Name = Mesh == nullptr ? "No mesh" : Mesh->GetName();
	std::string Fact = Mesh == nullptr ? "" : GetNumberWithSeparators(Mesh->GetVertexCount() / 3) + " triangles";
	if (bBillboard)
	{
		Name = BillboardMaterial == nullptr ? "No material" : BillboardMaterial->GetName();
		Fact = "Faces the camera";
	}

	// Place of the remove button is kept free in every row, so distances of all levels are in one column.
	const float ButtonHeight = 34.0f;
	const float ChangeWidth = GetButtonWidth("Change...", SmallFontSize);
	const float DistanceX = Max.x - 14.0f - ChangeWidth - ButtonHeight - 8.0f - 10.0f - 104.0f;
	const float TextX = PictureMin.x + 56.0f + 12.0f;
	const float TextWidth = (bUsingLOD ? DistanceX : Max.x - 14.0f - ChangeWidth) - TextX - 12.0f;
	RenderTextAt(ImVec2(TextX, Min.y + 8.0f), FEEditorStyle::TextMuted, Title, SmallFontSize);
	if (bInView)
		RenderTextAt(ImVec2(TextX + GetTextWidth(Title, SmallFontSize) + 10.0f, Min.y + 8.0f), FEEditorStyle::Accent, "in view", SmallFontSize);

	RenderTextAt(ImVec2(TextX, Min.y + 28.0f), FEEditorStyle::Text, Name, ImGui::GetFontSize(), TextWidth);
	RenderTextAt(ImVec2(TextX, Min.y + 54.0f), FEEditorStyle::TextMuted, Fact, SmallFontSize, TextWidth);

	if (bUsingLOD)
	{
		const float LevelStart = LevelIndex == 0 ? 0.0f : TemporaryModel->GetLODMaxDrawDistance(LevelIndex - 1);
		const float MinLevelSpan = std::min(0.1f, TemporaryModel->GetCullDistance() / static_cast<float>(LevelCount * 2));
		RenderTextAt(ImVec2(DistanceX, Min.y + 8.0f), FEEditorStyle::TextMuted, "up to", SmallFontSize);
		if (bLastLevel)
		{
			// The last level is shown up to the cull distance.
			float CullDistance = TemporaryModel->GetCullDistance();
			if (RenderFieldAt("##LevelEnd", ImVec2(DistanceX, Min.y + 30.0f), 104.0f, CullDistance, 1.0f, LevelStart + MinLevelSpan, MaxCullDistance, "%.1f m"))
				TemporaryModel->SetCullDistance(CullDistance);
		}
		else
		{
			float LevelEnd = TemporaryModel->GetLODMaxDrawDistance(LevelIndex);
			const float NextLevelEnd = TemporaryModel->GetLODMaxDrawDistance(LevelIndex + 1);
			if (RenderFieldAt("##LevelEnd", ImVec2(DistanceX, Min.y + 30.0f), 104.0f, LevelEnd, 0.1f, LevelStart + MinLevelSpan, NextLevelEnd - MinLevelSpan, "%.1f m"))
				TemporaryModel->SetLODMaxDrawDistance(LevelIndex, LevelEnd);
		}
	}

	const float ButtonY = Min.y + (LevelRowHeight - ButtonHeight) / 2.0f;
	float ButtonX = Max.x - 14.0f;
	bool bRemoveRequested = false;
	if (bUsingLOD && bLastLevel && LevelIndex > 0)
	{
		ButtonX -= ButtonHeight;
		bRemoveRequested = RenderTrashButtonAt("##RemoveLevel", ImVec2(ButtonX, ButtonY), ButtonHeight);
		ShowToolTipWithPadding("Remove this level");
		ButtonX -= 8.0f;
	}

	if (RenderButtonAt("##ChangeLevel", "Change...", ImVec2(ButtonX - ChangeWidth, ButtonY), ImVec2(ChangeWidth, ButtonHeight), SmallFontSize))
		bChangeRequested = true;
	ImGui::PopID();

	if (bChangeRequested && bBillboard)
	{
		ShowBillboardMaterialSelection();
	}
	else if (bChangeRequested)
	{
		ShowMeshSelection(LevelIndex);
	}

	if (bRemoveRequested)
	{
		UpdatedLODMeshes[LevelIndex] = nullptr;
		TemporaryModel->SetLODMesh(LevelIndex, nullptr);
		TemporaryModel->SetIsLODBillboard(LevelIndex, false);
	}
}

void GameModelEditorWindow::RenderDistanceBar(const ImVec2 Min, const ImVec2 Size)
{
	const size_t LevelCount = GetLevelCount();
	const float CullDistance = TemporaryModel->GetCullDistance();
	ImDrawList* DrawList = ImGui::GetWindowDrawList();

	float LevelStart = 0.0f;
	float LastTextEnd = -FLT_MAX;
	for (size_t i = 0; i <= LevelCount; i++)
	{
		const float StartX = Min.x + Size.x * LevelStart / CullDistance;
		if (i < LevelCount)
		{
			const float LevelEnd = i + 1 == LevelCount ? CullDistance : TemporaryModel->GetLODMaxDrawDistance(i);
			const float EndX = Min.x + Size.x * LevelEnd / CullDistance;
			ImDrawFlags Corners = ImDrawFlags_RoundCornersNone;
			if (i == 0)
				Corners |= ImDrawFlags_RoundCornersLeft;

			if (i + 1 == LevelCount)
				Corners |= ImDrawFlags_RoundCornersRight;

			DrawList->AddRectFilled(ImVec2(StartX, Min.y), ImVec2(EndX, Min.y + Size.y), TemporaryModel->IsLODBillboard(i) ? BillboardLevelColor : LevelColors[i], 4.0f, Corners);
			if (i > 0)
				DrawList->AddRectFilled(ImVec2(StartX - 2.0f, Min.y - 4.0f), ImVec2(StartX + 2.0f, Min.y + Size.y + 4.0f), FEEditorStyle::Text, 2.0f);

			LevelStart = LevelEnd;
		}

		// Distance under the border, moved aside if it would cover the one before it.
		const float Distance = i == LevelCount ? CullDistance : (i == 0 ? 0.0f : TemporaryModel->GetLODMaxDrawDistance(i - 1));
		const std::string Text = GetDistanceText(Distance);
		const float TextWidth = GetTextWidth(Text, SmallFontSize);
		float TextX = Min.x + Size.x * Distance / CullDistance - TextWidth / 2.0f;
		TextX = std::max(Min.x, std::min(TextX, Min.x + Size.x - TextWidth));
		TextX = std::max(TextX, LastTextEnd + 10.0f);
		RenderTextAt(ImVec2(TextX, Min.y + Size.y + 10.0f), FEEditorStyle::TextMuted, Text, SmallFontSize);
		LastTextEnd = TextX + TextWidth;
	}

	// Distance is changed with a press or a drag on the bar.
	ImGui::SetCursorScreenPos(ImVec2(Min.x, Min.y - 8.0f));
	ImGui::InvisibleButton("##DistanceBar", ImVec2(Size.x, Size.y + 16.0f));
	const bool bHovered = ImGui::IsItemHovered();
	const bool bDragged = ImGui::IsItemActive();
	if (bHovered || bDragged)
		ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);

	if (bDragged)
		SetCameraDistanceForLODLevel(std::clamp((ImGui::GetMousePos().x - Min.x) / Size.x, 0.002f, 1.0f) * CullDistance);

	const ImVec2 Handle = ImVec2(floorf(Min.x + Size.x * std::min(CameraDistanceForLODLevel, CullDistance) / CullDistance), Min.y + Size.y / 2.0f);
	DrawList->AddCircleFilled(Handle, 10.0f, FEEditorStyle::Background);
	DrawList->AddCircleFilled(Handle, bHovered || bDragged ? 8.0f : 7.0f, FEEditorStyle::Text);
	if (!bDragged)
		return;

	// Distance is written next to the handle, at its left if there is no place at its right.
	const std::string Text = GetDistanceText(CameraDistanceForLODLevel);
	const float TextWidth = GetTextWidth(Text, SmallFontSize);
	const float TextX = Handle.x + 24.0f + TextWidth > Min.x + Size.x ? Handle.x - 24.0f - TextWidth : Handle.x + 24.0f;
	const ImVec2 TextMin = ImVec2(TextX - 8.0f, Handle.y - SmallFontSize / 2.0f - 5.0f);
	const ImVec2 TextMax = ImVec2(TextX + TextWidth + 8.0f, Handle.y + SmallFontSize / 2.0f + 4.0f);
	DrawList->AddRectFilled(TextMin, TextMax, FEEditorStyle::Background, 4.0f);
	DrawList->AddRect(TextMin, TextMax, FEEditorStyle::ButtonBorder, 4.0f);
	RenderTextAt(ImVec2(TextX, Handle.y - SmallFontSize / 2.0f - 1.0f), FEEditorStyle::Text, Text, SmallFontSize);
}

float GameModelEditorWindow::GetSettingsHeight()
{
	float Height = SettingsHeaderHeight + MaterialCardHeight + 14.0f + 42.0f + 12.0f + 46.0f + static_cast<float>(GetLevelCount()) * (LevelRowHeight + 8.0f) + OverlayPadding;
	if (HasBillboardLevel())
		Height += 42.0f;

	if (TemporaryModel->IsUsingLOD())
		Height += 34.0f;

	return Height;
}

void GameModelEditorWindow::RenderSettings(const ImVec2 Min, const float Width)
{
	const size_t LevelCount = GetLevelCount();
	const bool bUsingLOD = TemporaryModel->IsUsingLOD();
	const float FontSize = ImGui::GetFontSize();

	// A click on the header folds the settings.
	ImGui::SetCursorScreenPos(Min);
	if (ImGui::InvisibleButton("##FoldSettings", ImVec2(Width, SettingsHeaderHeight)))
		bSettingsFolded = true;

	RenderFoldArrowAt(ImVec2(Min.x + Width - 38.0f, Min.y + 8.0f), ImGuiDir_Down, ImGui::IsItemHovered());
	RenderTextAt(ImVec2(Min.x + OverlayPadding, Min.y + (SettingsHeaderHeight - FontSize) / 2.0f), FEEditorStyle::Text, "Settings", FontSize);

	const float X = Min.x + OverlayPadding;
	const float ContentWidth = Width - OverlayPadding * 2.0f;
	float Y = Min.y + SettingsHeaderHeight;
	RenderMaterialCard(ImVec2(X, Y), ContentWidth);
	Y += MaterialCardHeight + 14.0f;

	float ScaleFactor = TemporaryModel->GetScaleFactor();
	RenderTextAt(ImVec2(X, Y + 7.0f), FEEditorStyle::TextMuted, "Scale", FontSize);
	if (RenderFieldAt("##ScaleFactor", ImVec2(X + 70.0f, Y), 90.0f, ScaleFactor, 0.01f, 0.001f, 100000.0f, "%.2f"))
		TemporaryModel->SetScaleFactor(ScaleFactor);

	float CullDistance = TemporaryModel->GetCullDistance();
	RenderTextAt(ImVec2(X + 190.0f, Y + 7.0f), FEEditorStyle::TextMuted, "Cull distance", FontSize);
	if (RenderFieldAt("##CullDistance", ImVec2(X + 350.0f, Y), 120.0f, CullDistance, 1.0f, 0.1f, MaxCullDistance, "%.1f m"))
		TemporaryModel->SetCullDistance(CullDistance);
	Y += 42.0f;

	if (HasBillboardLevel())
	{
		float ZeroRotation = TemporaryModel->GetBillboardZeroRotation();
		RenderTextAt(ImVec2(X, Y + 7.0f), FEEditorStyle::TextMuted, "Billboard rotation", FontSize);
		if (RenderFieldAt("##BillboardZeroRotation", ImVec2(X + 210.0f, Y), 90.0f, ZeroRotation, 0.1f, 0.0f, 360.0f, "%.1f"))
			TemporaryModel->SetBillboardZeroRotation(ZeroRotation);
		Y += 42.0f;
	}
	Y += 12.0f;

	RenderTextAt(ImVec2(X, Y + 7.0f), FEEditorStyle::Text, "Levels of detail", FontSize);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 7.0f));
	ImGui::SetCursorScreenPos(ImVec2(X + ContentWidth - ImGui::CalcTextSize("One mesh").x - ImGui::CalcTextSize("Several levels").x - 48.0f, Y));
	if (RenderSwitchButton("One mesh", !bUsingLOD, ImDrawFlags_RoundCornersLeft))
		SetUsingLevels(false);

	ImGui::SameLine(0.0f, 0.0f);
	if (RenderSwitchButton("Several levels", bUsingLOD, ImDrawFlags_RoundCornersRight))
		SetUsingLevels(true);
	ImGui::PopStyleVar();
	Y += 46.0f;

	for (size_t i = 0; i < LevelCount; i++)
	{
		RenderLevelRow(i, ImVec2(X, Y), ContentWidth);
		Y += LevelRowHeight + 8.0f;
	}

	if (!bUsingLOD)
		return;

	if (HasBillboardLevel())
	{
		RenderTextAt(ImVec2(X, Y + 8.0f), FEEditorStyle::TextDisabled, "A billboard is the last level, remove it to add a level.", SmallFontSize);
	}
	else if (LevelCount >= TemporaryModel->GetMaxLODCount())
	{
		RenderTextAt(ImVec2(X, Y + 8.0f), FEEditorStyle::TextDisabled, "All levels are used.", SmallFontSize);
	}
	else
	{
		const float AddLevelWidth = GetButtonWidth("+ Add level", SmallFontSize);
		if (RenderButtonAt("##AddLevel", "+ Add level", ImVec2(X, Y), ImVec2(AddLevelWidth, 34.0f), SmallFontSize))
			ShowMeshSelection(LevelCount);

		if (RenderButtonAt("##AddBillboard", "+ Add billboard", ImVec2(X + AddLevelWidth + 8.0f, Y), ImVec2(GetButtonWidth("+ Add billboard", SmallFontSize), 34.0f), SmallFontSize))
		{
			UpdatedLODMeshes[LevelCount] = RESOURCE_MANAGER.GetMesh(FEEngineResourceIDs::PlaneMesh);
			UpdatedBillboardMaterial = RESOURCE_MANAGER.GetMaterial(FEEngineResourceIDs::PBRBaseMaterial);
			TemporaryModel->SetIsLODBillboard(LevelCount, true);
		}
	}
}

float GameModelEditorWindow::RenderFoldedSettings(const ImVec2 Min, const bool bMeasure)
{
	const size_t LevelCount = GetLevelCount();
	const bool bUsingLOD = TemporaryModel->IsUsingLOD();
	const float FontSize = ImGui::GetFontSize();
	const float TextY = Min.y + (SettingsHeaderHeight - FontSize) / 2.0f;
	const float SmallTextY = Min.y + (SettingsHeaderHeight - SmallFontSize) / 2.0f;
	FEMaterial* Material = TemporaryModel->GetMaterial();
	const std::string MaterialName = Material == nullptr ? "No material" : Material->GetName();
	const float MaterialNameWidth = std::min(GetTextWidth(MaterialName, FontSize), 200.0f);

	float X = Min.x + OverlayPadding;
	if (!bMeasure)
		RenderTextAt(ImVec2(X, TextY), FEEditorStyle::Text, "Settings", FontSize);
	X += GetTextWidth("Settings", FontSize) + 18.0f;

	if (!bMeasure)
	{
		RenderPictureAt(Material == nullptr ? RESOURCE_MANAGER.NoTexture : PREVIEW_MANAGER.GetMaterialPreview(Material->GetID()), ImVec2(X, Min.y + 8.0f), 30.0f, FEEditorStyle::CardBorder);
		RenderTextAt(ImVec2(X + 40.0f, TextY), FEEditorStyle::Text, MaterialName, FontSize, MaterialNameWidth);
	}
	X += 40.0f + MaterialNameWidth + 22.0f;

	for (size_t i = 0; i < LevelCount; i++)
	{
		const bool bBillboard = bUsingLOD && TemporaryModel->IsLODBillboard(i);
		std::string Title = "One mesh";
		if (bBillboard)
		{
			Title = "Billboard";
		}
		else if (bUsingLOD)
		{
			Title = "LOD " + std::to_string(i);
		}

		if (!bMeasure)
		{
			// The level that is in the view is brighter.
			const bool bInView = i == LODLevelInView && !bCulled;
			ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(X, Min.y + 18.0f), ImVec2(X + 10.0f, Min.y + 28.0f), bBillboard ? BillboardLevelColor : LevelColors[i], 2.0f);
			RenderTextAt(ImVec2(X + 16.0f, SmallTextY), bInView ? FEEditorStyle::Text : FEEditorStyle::TextMuted, Title, SmallFontSize);
		}
		X += 16.0f + GetTextWidth(Title, SmallFontSize) + 16.0f;
	}

	if (!bMeasure)
		RenderFoldArrowAt(ImVec2(X, Min.y + 8.0f), ImGuiDir_Right, ImGui::IsItemHovered());

	return X + 38.0f - Min.x;
}

void GameModelEditorWindow::Render()
{
	if (RESOURCE_MANAGER.GetGameModel(GameModelID) == nullptr)
	{
		// Game model was deleted, window is deleted as if user closed it.
		bUserRequestedClose = true;
		return;
	}

	ApplyUpdatedResources();
	CorrectLevelDistances();

	FEAssetViewWindow::Render();

	if (!IsVisible())
		return;

	UpdateView();

	const ImRect Content = GetWindow()->ContentRegionRect;
	const bool bUsingLOD = TemporaryModel->IsUsingLOD();
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	RenderLODLevelInView(ImVec2(Content.Min.x + OverlayMargin, Content.Min.y + OverlayMargin));

	// Distance bar and the buttons are over the bottom of the view.
	const ImVec2 FooterButtonSize = ImVec2(120.0f, 38.0f);
	const float FooterButtonsWidth = FooterButtonSize.x * 2.0f + 10.0f;
	const ImVec2 FooterMax = ImVec2(Content.Max.x - OverlayMargin, Content.Max.y - OverlayMargin);
	const ImVec2 FooterMin = ImVec2(bUsingLOD ? Content.Min.x + OverlayMargin : FooterMax.x - FooterButtonsWidth - OverlayPadding * 2.0f, FooterMax.y - 84.0f);
	DrawList->AddRectFilled(FooterMin, FooterMax, OverlayColor, 8.0f);
	if (bUsingLOD)
	{
		// What a drag on the distance bar and a click on a LOD level change.
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 7.0f));
		ImGui::SetCursorScreenPos(ImVec2(FooterMin.x + OverlayPadding, FooterMin.y + 37.0f - ImGui::GetFrameHeight() / 2.0f));
		if (RenderSwitchButton("Camera", !bCameraStaysWhenLODLevelChanges, ImDrawFlags_RoundCornersLeft))
			bCameraStaysWhenLODLevelChanges = false;
		ShowToolTipWithPadding("A drag on the bar and a click on a LOD level move the camera");

		ImGui::SameLine(0.0f, 0.0f);
		if (RenderSwitchButton("LOD only", bCameraStaysWhenLODLevelChanges, ImDrawFlags_RoundCornersRight))
			bCameraStaysWhenLODLevelChanges = true;
		const float BarX = ImGui::GetItemRectMax().x + 20.0f;
		ShowToolTipWithPadding("A drag on the bar and a click on a LOD level change only the LOD level, the camera stays");
		ImGui::PopStyleVar();

		RenderDistanceBar(ImVec2(BarX, FooterMin.y + 26.0f), ImVec2(FooterMax.x - BarX - FooterButtonsWidth - OverlayPadding * 2.0f, 22.0f));
	}

	const ImVec2 FooterButtonsMin = ImVec2(FooterMax.x - OverlayPadding - FooterButtonsWidth, FooterMin.y + 23.0f);
	const bool bCancel = RenderButtonAt("##Cancel", "Cancel", FooterButtonsMin, FooterButtonSize, ImGui::GetFontSize());
	const bool bApply = RenderButtonAt("##Apply", "Apply", ImVec2(FooterButtonsMin.x + FooterButtonSize.x + 10.0f, FooterButtonsMin.y), FooterButtonSize, ImGui::GetFontSize(), true);

	// Settings are over the right top corner of the view.
	const ImVec2 SettingsMax = ImVec2(Content.Max.x - OverlayMargin, Content.Min.y + OverlayMargin);
	if (bSettingsFolded)
	{
		const ImVec2 FoldedSize = ImVec2(RenderFoldedSettings(ImVec2(0.0f, 0.0f), true), SettingsHeaderHeight);
		const ImVec2 FoldedMin = ImVec2(SettingsMax.x - FoldedSize.x, SettingsMax.y);
		DrawList->AddRectFilled(FoldedMin, ImVec2(SettingsMax.x, SettingsMax.y + FoldedSize.y), OverlayColor, 8.0f);
		// A click on any place of the folded settings opens them.
		ImGui::SetCursorScreenPos(FoldedMin);
		if (ImGui::InvisibleButton("##OpenSettings", FoldedSize))
			bSettingsFolded = false;

		RenderFoldedSettings(FoldedMin, false);
	}
	else
	{
		// Settings that are taller than the place above the footer are scrolled.
		const float Height = std::max(SettingsHeaderHeight, std::min(GetSettingsHeight(), FooterMin.y - 10.0f - SettingsMax.y));
		ImGui::SetCursorScreenPos(ImVec2(SettingsMax.x - SettingsWidth, SettingsMax.y));
		ImGui::PushStyleColor(ImGuiCol_ChildBg, OverlayColor);
		ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8.0f);
		ImGui::BeginChild("##Settings", ImVec2(SettingsWidth, Height));
		const ImVec2 SettingsMin = ImGui::GetCursorScreenPos();
		RenderSettings(SettingsMin, ImGui::GetContentRegionAvail().x);
		ImGui::SetCursorScreenPos(SettingsMin);
		ImGui::Dummy(ImVec2(0.0f, GetSettingsHeight()));
		ImGui::EndChild();
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
	}

	if (bApply)
		ApplyChanges();

	if (bApply || bCancel)
		bUserRequestedClose = true;

	FEEditorSceneWindow::OnRenderEnd();
}

// ************** Drag&Drop **************
bool GameModelEditorWindow::DragAndDropLODMeshCallback(FEObject* Object, void** CallbackInfo)
{
	const MeshTargetCallbackInfo* Info = reinterpret_cast<MeshTargetCallbackInfo*>(CallbackInfo);
	Info->Window->UpdatedLODMeshes[Info->LODLevel] = RESOURCE_MANAGER.GetMesh(Object->GetID());
	Info->Window->TemporaryModel->SetLODMesh(Info->LODLevel, RESOURCE_MANAGER.GetMesh(Object->GetID()));
	return true;
}

bool GameModelEditorWindow::DragAndDropMaterialCallback(FEObject* Object, void** CallbackInfo)
{
	const MaterialTargetCallbackInfo* Info = reinterpret_cast<MaterialTargetCallbackInfo*>(CallbackInfo);

	if (Info->bBillboardMaterial)
	{
		Info->Window->UpdatedBillboardMaterial = RESOURCE_MANAGER.GetMaterial(Object->GetID());
		Info->Window->TemporaryModel->SetBillboardMaterial(RESOURCE_MANAGER.GetMaterial(Object->GetID()));
	}
	else
	{
		Info->Window->UpdatedMaterial = RESOURCE_MANAGER.GetMaterial(Object->GetID());
		Info->Window->TemporaryModel->SetMaterial(RESOURCE_MANAGER.GetMaterial(Object->GetID()));
	}

	return true;
}
// ************** Drag&Drop END **************