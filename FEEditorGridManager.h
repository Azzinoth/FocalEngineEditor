#pragma once

#include "../FEngine.h"
using namespace FocalEngine;

class FEEditorGridManager
{
public:
	SINGLETON_PUBLIC_PART(FEEditorGridManager)

	void InitializeResources();
	void Update();
	void SetGridHiddenInScene(FEScene* Scene, bool bHidden);
	void RenderGridButton(const char* Name, ImVec2 Min, ImVec2 Size);

	static constexpr float AxisIndicatorRadius = 46.0f;
	void RenderAxisIndicator(FEScene* Scene, ImVec2 Center) const;
private:
	SINGLETON_PRIVATE_PART(FEEditorGridManager)

	bool bShowGrid = true;
	FEShader* GridShader = nullptr;
	FEGameModel* GridGameModel = nullptr;
	std::unordered_map<FEUUID, FEUUID> SceneIDToGridEntityID;

	FEEntity* CreateGridEntity(FEScene* Scene);
};

#define GRID_MANAGER FEEditorGridManager::GetInstance()