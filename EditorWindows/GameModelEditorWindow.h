#pragma once

#include "SceneWindow/FEAssetViewWindow.h"

class GameModelEditorWindow : public FEAssetViewWindow
{
	FEUUID GameModelID;
	// Copy that is edited, game model gets its values on Apply.
	FEGameModel* TemporaryModel = nullptr;

	FEMaterial* UpdatedMaterial = nullptr;
	static FEMaterial** MaterialToModify;
	FEMaterial* UpdatedBillboardMaterial = nullptr;
	static FEMaterial** BillboardMaterialToModify;

	std::vector<FEMesh*> UpdatedLODMeshes;

	// ************** Drag&Drop **************
	struct MeshTargetCallbackInfo
	{
		int LODLevel;
		GameModelEditorWindow* Window;
	};
	std::vector<MeshTargetCallbackInfo> LODMeshCallbackInfo;
	std::vector<DragAndDropTarget*> LODMeshTarget;

	struct MaterialTargetCallbackInfo
	{
		bool bBillboardMaterial;
		GameModelEditorWindow* Window;
	};
	MaterialTargetCallbackInfo MaterialCallbackInfo;
	MaterialTargetCallbackInfo BillboardMaterialCallbackInfo;
	DragAndDropTarget* MaterialTarget = nullptr;
	DragAndDropTarget* BillboardMaterialTarget = nullptr;

	static bool DragAndDropLODMeshCallback(FEObject* Object, void** CallbackInfo);
	static bool DragAndDropMaterialCallback(FEObject* Object, void** CallbackInfo);
	// ************** Drag&Drop END **************

	// ************** View **************
	FEGameModel* PreviewGameModel = nullptr;
	FEEntity* PreviewEntity = nullptr;
	size_t LODLevelInView = 0;
	bool bCulled = false;
	float CameraDistance = 0.0f;
	float StartCameraDistance = 0.0f;
	float CameraDistanceForLODLevel = 0.0f;
	bool bCameraStaysWhenLODLevelChanges = false;

	void UpdateView();
	void SetCameraDistance(float Distance);
	void SetCameraDistanceForLODLevel(float Distance);
	void ShowLODLevel(size_t LevelIndex);
	// ************** View END **************

	const float MaterialCardHeight = 92.0f;
	const float LevelRowHeight = 76.0f;
	const float MaxCullDistance = 5000.0f;

	bool bSettingsFolded = false;

	// Number of levels that have a mesh, 1 when levels of detail are not used.
	size_t GetLevelCount();
	bool HasBillboardLevel();

	void ApplyUpdatedResources();
	void CorrectLevelDistances();
	void SetUsingLevels(bool bUseLevels);
	void ApplyChanges();

	void ShowMeshSelection(size_t LevelIndex);
	void ShowMaterialSelection();
	void ShowBillboardMaterialSelection();

	void RenderLODLevelInView(ImVec2 Min);
	float GetSettingsHeight();
	void RenderSettings(ImVec2 Min, float Width);
	// Returns width of the folded settings, draws nothing if bMeasure is true.
	float RenderFoldedSettings(ImVec2 Min, bool bMeasure);
	void RenderMaterialCard(ImVec2 Min, float Width);
	void RenderLevelRow(size_t LevelIndex, ImVec2 Min, float Width);
	void RenderDistanceBar(ImVec2 Min, ImVec2 Size);

	static FEMesh** MeshToModify;
	static void ChangeMeshCallback(std::vector<FEObject*> SelectionsResult);
	static void ChangeMaterialCallback(std::vector<FEObject*> SelectionsResult);
	static void ChangeBillboardMaterialCallback(std::vector<FEObject*> SelectionsResult);

	~GameModelEditorWindow();
public:
	GameModelEditorWindow(FEGameModel* GameModel);
	static void Open(FEGameModel* GameModel);
	void Render() override;
};