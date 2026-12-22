#pragma once

#include "../SubSystems/ProjectManagement/FEProjectManager.h"
#include "VisualNodeSystem.h"  
#include "../SubSystems/NodeSystem/CustomNodes/FEEditorStandardNodes.h"

class DeleteDirectoryPopup;

class DeleteTexturePopup : public ImGuiModalPopup
{
	SINGLETON_PRIVATE_PART(DeleteTexturePopup)

	friend DeleteDirectoryPopup;
	FETexture* ObjectToWorkWith;

	static void DeleteTexture(FETexture* Texture);
public:
	SINGLETON_PUBLIC_PART(DeleteTexturePopup)

	static std::vector<FEMaterial*> MaterialsThatUsesTexture(const FETexture* Texture);
	void Show(FETexture* TextureToDelete);
	void Render() override;
};

class DeleteMeshPopup : public ImGuiModalPopup
{
	SINGLETON_PRIVATE_PART(DeleteMeshPopup)

	friend DeleteDirectoryPopup;
	FEMesh* ObjectToWorkWith;

	static void DeleteMesh(FEMesh* Mesh);
public:
	SINGLETON_PUBLIC_PART(DeleteMeshPopup)

	static std::vector<std::string> GetUserNames(const FEMesh* Mesh);
	void Show(FEMesh* MeshToDelete);
	void Render() override;
};

class DeletePointCloudPopup : public ImGuiModalPopup
{
	SINGLETON_PRIVATE_PART(DeletePointCloudPopup)

	friend DeleteDirectoryPopup;
	FEPointCloud* ObjectToWorkWith;

	static void DeletePointCloud(FEPointCloud* PointCloud);
public:
	SINGLETON_PUBLIC_PART(DeletePointCloudPopup)

	static std::vector<std::string> GetUserNames(const FEPointCloud* PointCloud);
	void Show(FEPointCloud* PointCloud);
	void Render() override;
};

class DeleteMaterialPopup : public ImGuiModalPopup
{
	SINGLETON_PRIVATE_PART(DeleteMaterialPopup)

	friend DeleteDirectoryPopup;
	FEMaterial* ObjectToWorkWith;

	static void DeleteMaterial(FEMaterial* Material);
public:
	SINGLETON_PUBLIC_PART(DeleteMaterialPopup)

	static std::vector<std::string> GetUserNames(const FEMaterial* Material);
	void Show(FEMaterial* Material);
	void Render() override;
};

class DeleteGameModelPopup : public ImGuiModalPopup
{
	SINGLETON_PRIVATE_PART(DeleteGameModelPopup)

	friend DeleteDirectoryPopup;
	FEGameModel* ObjectToWorkWith;

	static void DeleteGameModel(FEGameModel* GameModel);
public:
	SINGLETON_PUBLIC_PART(DeleteGameModelPopup)

	static std::vector<std::string> GetUserNames(const FEGameModel* GameModel);
	void Show(FEGameModel* GameModel);
	void Render() override;
};

class DeletePrefabPopup : public ImGuiModalPopup
{
	SINGLETON_PRIVATE_PART(DeletePrefabPopup)

	friend DeleteDirectoryPopup;
	FEPrefab* ObjectToWorkWith;

	static void DeletePrefab(FEPrefab* Prefab);
public:
	SINGLETON_PUBLIC_PART(DeletePrefabPopup)

	static std::vector<std::string> GetUserNames(const FEPrefab* Prefab);
	void Show(FEPrefab* Prefab);
	void Render() override;
};

class DeleteParticleEffectPopup : public ImGuiModalPopup
{
	SINGLETON_PRIVATE_PART(DeleteParticleEffectPopup)

	friend DeleteDirectoryPopup;
	FEParticleEffect* ObjectToWorkWith;

	static void DeleteParticleEffect(FEParticleEffect* ParticleEffect);
public:
	SINGLETON_PUBLIC_PART(DeleteParticleEffectPopup)

	static std::vector<std::string> GetUserNames(const FEParticleEffect* ParticleEffect);
	void Show(FEParticleEffect* ParticleEffect);
	void Render() override;
};

class DeleteDirectoryPopup : public ImGuiModalPopup
{
	SINGLETON_PRIVATE_PART(DeleteDirectoryPopup)

	std::string ObjectToWorkWith;
	std::string PathToDirectory;
public:
	SINGLETON_PUBLIC_PART(DeleteDirectoryPopup)

	void Show(std::string DirectoryName);
	void RecursiveDeletion(std::string Path);
	void Render() override;
};