#pragma once

#include "SceneWindow/FEEditorSceneWindow.h"

class MeshViewWindow : public FEEditorSceneWindow
{
	FEUUID MeshID;

	FEMaterial* SurfaceMaterial = nullptr;
	FEMaterial* WireframeMaterial = nullptr;
	FEGameModel* SurfaceGameModel = nullptr;
	FEGameModel* WireframeGameModel = nullptr;
	FELineCollection* BoundingBoxLines = nullptr;

	FEEntity* SurfaceEntity = nullptr;
	FEEntity* WireframeEntity = nullptr;
	FEEntity* BoundingBoxEntity = nullptr;

	static FEScene* CreateViewScene(FEMesh* Mesh);

	void RenderToolbar();
	void RenderBoundingBoxSizes(FEMesh* Mesh);
	void RenderStatusBar(FEMesh* Mesh);

	~MeshViewWindow();
public:
	MeshViewWindow(FEMesh* Mesh);
	void Render() override;
};