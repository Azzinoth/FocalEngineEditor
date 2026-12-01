#pragma once

#include "SceneWindow/FEEditorSceneWindow.h"

class MeshViewWindow : public FEEditorSceneWindow
{
	FEUUID MeshID;

	FEMaterial* SurfaceMaterial = nullptr;
	FEMaterial* WireframeMaterial = nullptr;
	// Material of the surface modes that show vertex data as color.
	FEMaterial* VertexDataMaterial = nullptr;
	FEGameModel* SurfaceGameModel = nullptr;
	FEGameModel* WireframeGameModel = nullptr;
	FELineCollection* BoundingBoxLines = nullptr;

	FEEntity* SurfaceEntity = nullptr;
	FEEntity* WireframeEntity = nullptr;
	FEEntity* BoundingBoxEntity = nullptr;

	// Lines of normals and points of vertices, created when one of them is shown first time.
	FELineCollection* NormalLines = nullptr;
	FELineCollection* VertexPoints = nullptr;
	FEEntity* NormalsEntity = nullptr;
	FEEntity* VerticesEntity = nullptr;
	void CreateVertexOverlays(FEMesh* Mesh);

	// Scene where the mesh is drawn flat in UV space, created when UV layout is shown first time.
	FEScene* UVLayoutScene = nullptr;
	FEMaterial* UVLayoutMaterial = nullptr;
	FEGameModel* UVLayoutGameModel = nullptr;
	FEEntity* UVLayoutCamera = nullptr;
	void CreateUVLayoutScene(FEMesh* Mesh);

	// Index in the list of surface modes, 0 is the default one.
	int SurfaceMode = 0;
	void SetSurfaceMode(int NewMode);

	static FEScene* CreateViewScene(FEMesh* Mesh);

	void RenderToolbar(FEMesh* Mesh);
	void RenderSurfaceModeList(FEMesh* Mesh);
	void RenderBoundingBoxSizes(FEMesh* Mesh);
	// Returns height of the bar.
	float RenderStatusBar(FEMesh* Mesh);
	void RenderUVLayout(float StatusBarHeight);

	~MeshViewWindow();
public:
	MeshViewWindow(FEMesh* Mesh);
	void Render() override;
};