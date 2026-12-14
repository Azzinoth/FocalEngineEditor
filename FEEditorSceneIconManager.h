#pragma once

#include "../FEngine.h"
using namespace FocalEngine;

class FEEditorSceneIconManager
{
public:
	SINGLETON_PUBLIC_PART(FEEditorSceneIconManager)

	// Icons that are shown or hidden together.
	struct IconGroup
	{
		std::string Name;
		const std::type_info* ComponentType = nullptr;
		bool bShown = true;
	};

	static constexpr float MinIconSizeInPixels = 16.0f;
	static constexpr float MaxIconSizeInPixels = 64.0f;

	bool bShowIcons = true;
	std::vector<IconGroup> Groups;
	float IconSizeInPixels = 32.0f;
	bool bIconsAreOnTop = false;
	void SaveSettings() const;

	void InitializeResources();
	void Update();

	FEEntity* GetOwnerOfIconUnderMouse(FEScene* Scene);
	void SetIconsHiddenInScene(FEScene* Scene, bool bHidden);
private:
	SINGLETON_PRIVATE_PART(FEEditorSceneIconManager)

	// One picture. All its icons in a scene are instances of one entity.
	struct IconKind
	{
		size_t GroupIndex = 0;
		FEGameModel* GameModel = nullptr;
		std::function<std::vector<FEUUID>(FEScene*)> GetEntitiesThatCouldHaveIcon;
		std::function<bool(FEEntity*)> HasIcon;
	};

	struct ShownIcon
	{
		FEUUID OwnerID;
		glm::vec3 Position;
		bool bOwnerIsSelected = false;

		bool operator==(const ShownIcon& Other) const { return OwnerID == Other.OwnerID && Position == Other.Position && bOwnerIsSelected == Other.bOwnerIsSelected; }
	};

	struct IconsOfKindInScene
	{
		FEUUID EntityWithInstancesID;
		std::vector<ShownIcon> Shown;
	};

	FEShader* IconShader = nullptr;
	std::vector<IconKind> Kinds;
	std::unordered_map<FEUUID, std::vector<IconsOfKindInScene>> PerSceneData;

	void AddKind(size_t GroupIndex, FETexture* Icon, std::function<std::vector<FEUUID>(FEScene*)> GetEntitiesThatCouldHaveIcon, std::function<bool(FEEntity*)> HasIcon = nullptr);
	FEEntity* CreateEntityWithInstances(FEScene* Scene, const IconKind& Kind);
	bool IsKindShown(size_t KindIndex) const;
	void UpdateScene(FEScene* Scene);

	void LoadSettings();
};

#define SCENE_ICON_MANAGER FEEditorSceneIconManager::GetInstance()