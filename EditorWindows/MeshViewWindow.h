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

	// Index in the list of surface modes, 0 is the default one.
	int SurfaceMode = 0;
	void SetSurfaceMode(int NewMode);

	static FEScene* CreateViewScene(FEMesh* Mesh);

	void RenderToolbar(FEMesh* Mesh);
	void RenderSurfaceModeList(FEMesh* Mesh);
	void RenderBoundingBoxSizes(FEMesh* Mesh);
	void RenderStatusBar(FEMesh* Mesh);

	~MeshViewWindow();
public:
	MeshViewWindow(FEMesh* Mesh);
	void Render() override;
};