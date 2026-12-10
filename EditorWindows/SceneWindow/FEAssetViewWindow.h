#pragma once

#include "FEEditorSceneWindow.h"

class FEAssetViewWindow : public FEEditorSceneWindow
{
protected:
	FEAssetViewWindow(FEScene* Scene);

	bool bFloatingAtStart = false;

	static FEScene* CreateViewScene(const std::string& Name);
	void DeleteViewScene();

	FEEntity* InjectModelViewCamera();
	void SetViewCameraTarget(const glm::vec3& Target, float Distance);

	FEEntity* AddViewLight(const glm::vec3& Rotation, float Intensity);
	void AddViewSkyDome();
public:
	void Render() override;
};