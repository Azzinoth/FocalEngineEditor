#include "FEProject.h"
#include "../../FEEditor.h"

FEProject::FEProject(const std::string Name, const std::string ProjectFolder)
{
	ID = UNIQUE_ID.GenerateID();
	this->Name = Name;
	this->ProjectFolder = ProjectFolder;
}

FEProject::~FEProject()
{
	RESOURCE_MANAGER.Clear();
	VIRTUAL_FILE_SYSTEM.Clear();
	SCENE_MANAGER.Clear();
}

std::string FEProject::GetName()
{
	return Name;
}

void FEProject::SetName(const std::string NewValue)
{
	Name = NewValue;
}

std::string FEProject::GetProjectFolder()
{
	return ProjectFolder;
}

void FEProject::SaveResources(std::string DirectoryPath, bool bFullSave)
{
	Json::Value Root;
	std::ofstream ResourcesFile;

	Root["Version"] = PROJECT_RESOURCE_FILE_VERSION;
	Root["ProjectID"] = UNIQUE_ID.ToString(ID);

	if (!bFullSave)
	{
		// Saving all unsaved objects.
		for (size_t i = 0; i < UnSavedObjects.size(); i++)
		{
			switch (UnSavedObjects[i]->GetType())
			{
				case FE_MESH:
				{
					FEMesh* MeshToSave = RESOURCE_MANAGER.GetMesh(UnSavedObjects[i]->GetID());
					if (MeshToSave != nullptr)
						RESOURCE_MANAGER.SaveFEMesh(MeshToSave, (DirectoryPath + UNIQUE_ID.ToString(MeshToSave->GetID()) + std::string(".model")));
					break;
				}

				case FE_POINT_CLOUD:
				{
					FEPointCloud* PointCloudToSave = RESOURCE_MANAGER.GetPointCloud(UnSavedObjects[i]->GetID());
					if (PointCloudToSave != nullptr)
						RESOURCE_MANAGER.SaveFEPointCloud(PointCloudToSave, (DirectoryPath + UNIQUE_ID.ToString(PointCloudToSave->GetID()) + std::string(".pointcloud")).c_str());
					break;
				}

				case FE_TEXTURE:
				{
					FETexture* TextureToSave = RESOURCE_MANAGER.GetTexture(UnSavedObjects[i]->GetID());
					if (TextureToSave != nullptr)
						RESOURCE_MANAGER.SaveFETexture(TextureToSave, (DirectoryPath + UNIQUE_ID.ToString(TextureToSave->GetID()) + std::string(".texture")));
					break;
				}
			}
		}
	}

	// Saving Meshes.
	std::vector<FEUUID> MeshList = RESOURCE_MANAGER.GetMeshIDList();
	Json::Value MeshData;
	for (size_t i = 0; i < MeshList.size(); i++)
	{
		FEMesh* Mesh = RESOURCE_MANAGER.GetMesh(MeshList[i]);
		if (Mesh->GetTag() == ENGINE_RESOURCE_TAG ||
			Mesh->GetTag() == EDITOR_RESOURCE_TAG)
			continue;

		MeshData[UNIQUE_ID.ToString(Mesh->GetID())]["FEObjectData"] = RESOURCE_MANAGER.SaveFEObjectPart(Mesh);
		MeshData[UNIQUE_ID.ToString(Mesh->GetID())]["FileName"] = UNIQUE_ID.ToString(Mesh->GetID()) + ".model";

		if (bFullSave || !FILE_SYSTEM.DoesFileExist(DirectoryPath + UNIQUE_ID.ToString(Mesh->GetID()) + ".model"))
			RESOURCE_MANAGER.SaveFEMesh(Mesh, (DirectoryPath + UNIQUE_ID.ToString(Mesh->GetID()) + std::string(".model")));

		Mesh->SetDirtyFlag(false);
	}
	Root["Meshes"] = MeshData;

	// Saving Point Clouds.
	std::vector<FEUUID> PointCloudList = RESOURCE_MANAGER.GetPointCloudIDList();
	Json::Value PointCloudData;
	for (size_t i = 0; i < PointCloudList.size(); i++)
	{
		FEPointCloud* PointCloud = RESOURCE_MANAGER.GetPointCloud(PointCloudList[i]);
		if (PointCloud->GetTag() == ENGINE_RESOURCE_TAG ||
			PointCloud->GetTag() == EDITOR_RESOURCE_TAG)
			continue;

		PointCloudData[UNIQUE_ID.ToString(PointCloud->GetID())]["FEObjectData"] = RESOURCE_MANAGER.SaveFEObjectPart(PointCloud);
		PointCloudData[UNIQUE_ID.ToString(PointCloud->GetID())]["FileName"] = UNIQUE_ID.ToString(PointCloud->GetID()) + ".pointcloud";

		if (bFullSave || !FILE_SYSTEM.DoesFileExist(DirectoryPath + UNIQUE_ID.ToString(PointCloud->GetID()) + ".pointcloud"))
			RESOURCE_MANAGER.SaveFEPointCloud(PointCloud, (DirectoryPath + UNIQUE_ID.ToString(PointCloud->GetID()) + std::string(".pointcloud")).c_str());

		PointCloud->SetDirtyFlag(false);
	}
	Root["PointClouds"] = PointCloudData;

	// Saving Textures.
	std::vector<FEUUID> TexturesList = RESOURCE_MANAGER.GetTextureIDList();
	Json::Value TexturesData;
	for (size_t i = 0; i < TexturesList.size(); i++)
	{
		FETexture* Texture = RESOURCE_MANAGER.GetTexture(TexturesList[i]);
		if (Texture->GetTag() == ENGINE_RESOURCE_TAG ||
			Texture->GetTag() == EDITOR_RESOURCE_TAG)
			continue;

		TexturesData[UNIQUE_ID.ToString(Texture->GetID())]["FEObjectData"] = RESOURCE_MANAGER.SaveFEObjectPart(Texture);
		TexturesData[UNIQUE_ID.ToString(Texture->GetID())]["FileName"] = UNIQUE_ID.ToString(Texture->GetID()) + ".texture";

		if (bFullSave || !FILE_SYSTEM.DoesFileExist(DirectoryPath + UNIQUE_ID.ToString(Texture->GetID()) + ".texture"))
			RESOURCE_MANAGER.SaveFETexture(Texture, (DirectoryPath + UNIQUE_ID.ToString(Texture->GetID()) + std::string(".texture")));

		Texture->SetDirtyFlag(false);
	}
	Root["Textures"] = TexturesData;

	// Saving Materials.
	std::vector<FEUUID> MaterialList = RESOURCE_MANAGER.GetMaterialIDList();
	Json::Value MaterialData;
	for (size_t i = 0; i < MaterialList.size(); i++)
	{
		FEMaterial* Material = RESOURCE_MANAGER.GetMaterial(MaterialList[i]);
		if (Material == nullptr)
			continue;

		if (Material->GetTag() == ENGINE_RESOURCE_TAG ||
			Material->GetTag() == EDITOR_RESOURCE_TAG)
			continue;

		MaterialData[UNIQUE_ID.ToString(Material->GetID())] = RESOURCE_MANAGER.SaveMaterialToJSON(Material);
		Material->SetDirtyFlag(false);
	}
	Root["Materials"] = MaterialData;

	// Saving new materials.
	std::vector<FEUUID> NewMaterialList = RESOURCE_MANAGER.GetNewMaterialIDList();
	Json::Value NewMaterialData;
	for (size_t i = 0; i < NewMaterialList.size(); i++)
	{
		FENewMaterial* Material = RESOURCE_MANAGER.GetNewMaterial(NewMaterialList[i]);
		if (Material == nullptr)
			continue;

		if (Material->GetTag() == ENGINE_RESOURCE_TAG ||
			Material->GetTag() == EDITOR_RESOURCE_TAG)
			continue;

		NewMaterialData[UNIQUE_ID.ToString(Material->GetID())] = RESOURCE_MANAGER.SaveNewMaterialToJSON(Material);
		Material->SetDirtyFlag(false);
	}
	Root["NewMaterials"] = NewMaterialData;

	// Saving GameModels.
	std::vector<FEUUID> GameModelList = RESOURCE_MANAGER.GetGameModelIDList();
	Json::Value GameModelData;
	for (size_t i = 0; i < GameModelList.size(); i++)
	{
		FEGameModel* GameModel = RESOURCE_MANAGER.GetGameModel(GameModelList[i]);
		if (GameModel->GetTag() == ENGINE_RESOURCE_TAG ||
			GameModel->GetTag() == EDITOR_RESOURCE_TAG)
			continue;

		GameModelData[UNIQUE_ID.ToString(GameModel->GetID())] = RESOURCE_MANAGER.SaveGameModelToJSON(GameModel);
		GameModel->SetDirtyFlag(false);
	}
	Root["GameModels"] = GameModelData;

	// Saving Prefabs.
	std::vector<FEUUID> PrefabList = RESOURCE_MANAGER.GetPrefabIDList();
	Json::Value PrefabData;
	for (size_t i = 0; i < PrefabList.size(); i++)
	{
		FEPrefab* Prefab = RESOURCE_MANAGER.GetPrefab(PrefabList[i]);
		if (Prefab->GetTag() == ENGINE_RESOURCE_TAG ||
			Prefab->GetTag() == EDITOR_RESOURCE_TAG)
			continue;

		PrefabData[UNIQUE_ID.ToString(Prefab->GetID())] = RESOURCE_MANAGER.SavePrefabToJSON(Prefab);
	}
	Root["Prefabs"] = PrefabData;

	// Saving NativeScriptModules.
	Json::Value NativeScriptModulesData;
	std::vector<FEUUID> NativeScriptModulesList = RESOURCE_MANAGER.GetNativeScriptModuleIDList();
	for (size_t i = 0; i < NativeScriptModulesList.size(); i++)
	{
		FENativeScriptModule* NativeScriptModule = RESOURCE_MANAGER.GetNativeScriptModule(NativeScriptModulesList[i]);
		if (NativeScriptModule->GetTag() == ENGINE_RESOURCE_TAG ||
			NativeScriptModule->GetTag() == EDITOR_RESOURCE_TAG)
			continue;

		NativeScriptModulesData[UNIQUE_ID.ToString(NativeScriptModule->GetID())]["FEObjectData"] = RESOURCE_MANAGER.SaveFEObjectPart(NativeScriptModule);
		NativeScriptModulesData[UNIQUE_ID.ToString(NativeScriptModule->GetID())]["FileName"] = UNIQUE_ID.ToString(NativeScriptModule->GetID()) + ".nativescriptmodule";

		RESOURCE_MANAGER.SaveFENativeScriptModule(NativeScriptModule, DirectoryPath + UNIQUE_ID.ToString(NativeScriptModule->GetID()) + ".nativescriptmodule");
	}
	Root["NativeScriptModules"] = NativeScriptModulesData;

	// Saving Scenes.
	std::vector<FEScene*> SceneList = SCENE_MANAGER.GetAllScenes();
	Json::Value SceneData;
	for (size_t i = 0; i < SceneList.size(); i++)
	{
		bool bShouldProceed = true;

		std::vector<std::string> Tags = RESOURCE_MANAGER.GetTagsThatWillPreventDeletion();
		for (size_t j = 0; j < Tags.size(); j++)
		{
			if (SceneList[i]->GetTag() == Tags[j])
			{
				bShouldProceed = false;
				break;
			}
		}

		if (SceneList[i]->GetTag() == PREFAB_SCENE_DESCRIPTION_TAG)
		{
			for (size_t j = 0; j < PrefabList.size(); j++)
			{
				FEPrefab* Prefab = RESOURCE_MANAGER.GetPrefab(PrefabList[j]);
				if (Prefab->GetScene() != SceneList[i])
					continue;

				for (size_t k = 0; k < Tags.size(); k++)
				{
					if (Tags[k] == Prefab->GetTag())
					{
						bShouldProceed = false;
						break;
					}
				}

				if (!bShouldProceed)
					break;
			}
		}

		if (!bShouldProceed)
			continue;

		SceneData[UNIQUE_ID.ToString(SceneList[i]->GetID())] = SCENE_MANAGER.SaveSceneToJSON(SceneList[i], [](FEEntity* Entity) -> bool {
			if (Entity->GetTag() == EDITOR_RESOURCE_TAG)
				return false;

			return true;
		});
	}
	Root["Scenes"] = SceneData;

	// Saving into file.
	Json::StreamWriterBuilder Builder;
	const std::string JsonFile = Json::writeString(Builder, Root);

	ResourcesFile.open(DirectoryPath + "Resources.txt");
	ResourcesFile << JsonFile;
	ResourcesFile.close();
}

// TODO: Make that process in memory, not involving creating temporary files.
FEAssetPackage* FEProject::SaveResourcesToAssetPackage()
{
	std::string TemporaryFolder = FILE_SYSTEM.GetCurrentWorkingPath() + "/Temporary_Project_Resources/";
	if (FILE_SYSTEM.DoesDirectoryExist(TemporaryFolder))
	{
		LOG.Add("FEProject::SaveResourcesToAssetPackage: Temporary_Project_Resources directory already exist, trying to delete it.", "FE_LOG_LOADING", FE_LOG_WARNING);

		if (!FILE_SYSTEM.DeleteDirectory(TemporaryFolder))
		{
			LOG.Add("FEProject::SaveResourcesToAssetPackage: Error deleting Temporary_Project_Resources directory", "FE_LOG_LOADING", FE_LOG_ERROR);
			return nullptr;
		}
	}

	if (!FILE_SYSTEM.MakeDirectory(TemporaryFolder))
	{
		LOG.Add("FEProject::SaveResourcesToAssetPackage: Error creating Temporary_Project_Resources directory", "FE_LOG_LOADING", FE_LOG_ERROR);
		return nullptr;
	}

	// Because of editor camera system, we need to adjust main camera for each scene before saving.
	SetProperMainCamerasInsteadOfEditorCameras();

	// Saving resources.
	SaveResources(TemporaryFolder, true);

	// After saving resources we restore editor cameras as main cameras.
	SetEditorCamerasInsteadOfProperMainCameras();
	
	// Saving all files to package.
	FEAssetPackage* Result = new FEAssetPackage();
	std::vector<std::string> Files = FILE_SYSTEM.GetFileNamesInDirectory(TemporaryFolder);
	for (size_t i = 0; i < Files.size(); i++)
	{
		if (UNIQUE_ID.IsNull(Result->ImportAssetFromFile(TemporaryFolder + Files[i])))
		{
			LOG.Add("FEProject::SaveResourcesToAssetPackage: Error importing asset " + Files[i] + " to package", "FE_LOG_LOADING", FE_LOG_WARNING);
			//return nullptr;
		}
	}

	if (!FILE_SYSTEM.DeleteDirectory(TemporaryFolder))
		LOG.Add("FEProject::SaveResourcesToAssetPackage: Error deleting Temporary_Project_Resources directory", "FE_LOG_LOADING", FE_LOG_WARNING);
		
	return Result;
}

void FEProject::LoadResourcesFromAssetPackage(FEAssetPackage* AssetPackage)
{
	if (AssetPackage == nullptr)
	{
		LOG.Add("FEProject::LoadResourcesFromAssetPackage: AssetPackage is nullptr!", "FE_LOG_LOADING", FE_LOG_ERROR);
		return;
	}

	std::string TemporaryFolder = FILE_SYSTEM.GetCurrentWorkingPath() + "/Temporary_Project_Resources/";
	if (FILE_SYSTEM.DoesDirectoryExist(TemporaryFolder))
	{
		LOG.Add("FEProject::LoadResourcesFromAssetPackage: Temporary_Project_Resources directory already exist, trying to delete it.", "FE_LOG_LOADING", FE_LOG_WARNING);

		if (!FILE_SYSTEM.DeleteDirectory(TemporaryFolder))
		{
			LOG.Add("FEProject::LoadResourcesFromAssetPackage: Error deleting Temporary_Project_Resources directory", "FE_LOG_LOADING", FE_LOG_ERROR);
			return;
		}
	}

	if (!FILE_SYSTEM.MakeDirectory(TemporaryFolder))
	{
		LOG.Add("FEProject::LoadResourcesFromAssetPackage: Error creating Temporary_Project_Resources directory", "FE_LOG_LOADING", FE_LOG_ERROR);
		return;
	}

	// Exporting all assets to files.
	std::vector<FEAssetPackageAssetInfo> AssetList = AssetPackage->GetEntryList();
	for (size_t i = 0; i < AssetList.size(); i++)
	{
		if (!AssetPackage->ExportAssetToFile(AssetList[i].ID, TemporaryFolder + AssetList[i].Name))
		{
			LOG.Add("FEProject::LoadResourcesFromAssetPackage: Error exporting asset " + AssetList[i].Name + " to file", "FE_LOG_LOADING", FE_LOG_WARNING);
			continue;
		}
	}

	LoadResources(TemporaryFolder);

	// Because of editor camera system, we need to save proper main camera for each scene.
	SaveProperMainCameras();

	if (!FILE_SYSTEM.DeleteDirectory(TemporaryFolder))
		LOG.Add("FEProject::LoadResourcesFromAssetPackage: Error deleting Temporary_Project_Resources directory", "FE_LOG_LOADING", FE_LOG_WARNING);
}

static Json::Value GetCurrentVersionData()
{
	Json::Value Result;
	Result["Editor"]["Version"] = EDITOR.GetEditorVersion();
	Result["Editor"]["BuildNumber"] = EDITOR.GetEditorBuildNumber();
	Result["Editor"]["Commit"] = EDITOR.GetEditorCommitHash();
	Result["Engine"]["Version"] = ENGINE.GetEngineVersion();
	Result["Engine"]["BuildNumber"] = ENGINE.GetEngineBuildNumber();
	Result["Engine"]["Commit"] = ENGINE.GetEngineCommitHash();
	return Result;
}

void FEProject::SaveProject(bool bFullSave)
{
	Json::Value Root;
	std::ofstream ProjectFile;

	Root["Version"] = PROJECTS_FILE_VER;
	Root["ID"] = UNIQUE_ID.ToString(ID);
	Root["Name"] = Name;
	Root["bWasJustCreated"] = bWasJustCreated;

	if (bWasJustCreated && CreatedWith.isNull())
		CreatedWith = GetCurrentVersionData();

	if (!CreatedWith.isNull())
		Root["CreatedWith"] = CreatedWith;

	Root["SavedWith"] = GetCurrentVersionData();

	// Missing plugins keep name and version they were saved with.
	const std::vector<DiscoveredPlugin>& InstalledPlugins = PLUGIN_MANAGER.GetDiscoveredPlugins();
	for (size_t i = 0; i < Plugins.size(); i++)
	{
		for (size_t j = 0; j < InstalledPlugins.size(); j++)
		{
			if (InstalledPlugins[j].Manifest.ID == Plugins[i].ID)
			{
				Plugins[i].Name = InstalledPlugins[j].Manifest.Name;
				Plugins[i].Version = InstalledPlugins[j].Manifest.Version;
				break;
			}
		}
	}

	Json::Value PluginsData(Json::arrayValue);
	for (size_t i = 0; i < Plugins.size(); i++)
	{
		Json::Value PluginData;
		PluginData["ID"] = UNIQUE_ID.ToString(Plugins[i].ID);
		PluginData["Name"] = Plugins[i].Name;
		PluginData["Version"] = Plugins[i].Version;
		PluginsData.append(PluginData);
	}
	Root["Plugins"] = PluginsData;

	FEScene* SceneForScreenshot = EDITOR.GetFocusedScene();
	if (SceneForScreenshot != nullptr)
	{
		ENGINE.SaveScreenshot((GetProjectFolder() + "Thumbnail.texture").c_str(), SceneForScreenshot);
	}
	else
	{
		CreateDummyScreenshot();
	}

	// Save starting scene.
	FEScene* StartingScene = SCENE_MANAGER.GetStartingScene();
	if (StartingScene != nullptr)
		Root["StartingScene"] = UNIQUE_ID.ToString(StartingScene->GetID());
	
	// Saving editor scenes information.
	std::vector<FEUUID> EditorSceneIDs = EDITOR.GetEditorOpenedScenesIDs();
	for (size_t i = 0; i < EditorSceneIDs.size(); i++)
	{
		FEScene* CurrentScene = SCENE_MANAGER.GetSceneByID(EditorSceneIDs[i]);
		if (CurrentScene == nullptr)
			continue;

		// If scene is editor only it means it is prefab scene.
		if (CurrentScene->GetTag() == EDITOR_RESOURCE_TAG)
		{
			// So we need to find corresponding prefab.
			FEEditorSceneWindow* EditorWindow = EDITOR.GetEditorSceneWindow(CurrentScene->GetID());
			if (EditorWindow == nullptr)
				continue;

			FEPrefab* Prefab = PREFAB_EDITOR_MANAGER.GetPrefabFromEditorWindow(EditorWindow);
			if (Prefab == nullptr)
				continue;

			Root["EditorScenes"]["Opened"][std::to_string(i)]["ID"] = UNIQUE_ID.ToString(Prefab->GetScene()->GetID());
			Root["EditorScenes"]["Opened"][std::to_string(i)]["IsPrefabDescription"] = true;
		}
		else
		{
			Root["EditorScenes"]["Opened"][std::to_string(i)]["ID"] = UNIQUE_ID.ToString(CurrentScene->GetID());
			Root["EditorScenes"]["Opened"][std::to_string(i)]["IsPrefabDescription"] = false;
		}
	}

	FEScene* FocusedScene = EDITOR.GetFocusedScene();
	std::string FocusedSceneID = "";
	if (FocusedScene != nullptr)
		FocusedSceneID = UNIQUE_ID.ToString(FocusedScene->GetID());
	
	Root["EditorScenes"]["FocusedSceneID"] = FocusedSceneID;
	
	// Because of editor camera system, we need to adjust main camera for each scene before saving.
	SetProperMainCamerasInsteadOfEditorCameras();

	// Saving resources.
	SaveResources(ProjectFolder, bFullSave);

	// After saving resources we restore editor cameras as main cameras.
	SetEditorCamerasInsteadOfProperMainCameras();

	// All of editor cameras would not be saved because of editor only tag.
	// But we need to save their state.
	Json::Value EditorCamerasData;
	int Index = 0;
	auto EditorCameraIterator = SceneIDToEditorCameraID.begin();
	while (EditorCameraIterator != SceneIDToEditorCameraID.end())
	{
		FEScene* Scene = SCENE_MANAGER.GetSceneByID(EditorCameraIterator->first);
		if (Scene == nullptr)
		{
			EditorCameraIterator++;
			continue;
		}

		FEEntity* CameraEntity = Scene->GetEntity(EditorCameraIterator->second);
		if (CameraEntity == nullptr)
		{
			EditorCameraIterator++;
			continue;
		}

		if (!CameraEntity->HasComponent<FECameraComponent>())
		{
			EditorCameraIterator++;
			continue;
		}

		EditorCamerasData[Index]["SceneID"] = UNIQUE_ID.ToString(EditorCameraIterator->first);
		EditorCamerasData[Index]["EntityData"] = CameraEntity->ToJson();

		Index++;
		EditorCameraIterator++;
	}
	Root["EditorCameras"] = EditorCamerasData;

	// Saving into file.
	Json::StreamWriterBuilder Builder;
	const std::string JsonFile = Json::writeString(Builder, Root);

	ProjectFile.open(ProjectFolder + "Project.txt");
	ProjectFile << JsonFile;
	ProjectFile.close();

	for (size_t i = 0; i < FilesToDelete.size(); i++)
	{
		FILE_SYSTEM.RemoveFile(FilesToDelete[i].c_str());
	}

	VIRTUAL_FILE_SYSTEM.SaveState(ProjectFolder + "VFS.txt");
	bModified = false;
}

void FEProject::LoadResources(std::string DirectoryPath)
{
	std::ifstream ResourcesFile;
	ResourcesFile.open(DirectoryPath + "Resources.txt");

	std::string FileData((std::istreambuf_iterator<char>(ResourcesFile)), std::istreambuf_iterator<char>());
	ResourcesFile.close();

	Json::Value Root;
	JSONCPP_STRING Error;
	Json::CharReaderBuilder Builder;

	const std::unique_ptr<Json::CharReader> Reader(Builder.newCharReader());
	if (!Reader->parse(FileData.c_str(), FileData.c_str() + FileData.size(), &Root, &Error))
		return;

	// Read file version.
	float FileVersion = Root["Version"].asFloat();
	if (FileVersion != PROJECT_RESOURCE_FILE_VERSION)
	{
		LOG.Add("FEProject::LoadResources: File version is not matching!", "FE_LOG_LOADING", FE_LOG_ERROR);
		return;
	}

	// Loading meshes.
	std::vector<Json::String> MeshList = Root["Meshes"].getMemberNames();
	for (size_t i = 0; i < MeshList.size(); i++)
	{
		FEObjectLoadedData LoadedObjectData = RESOURCE_MANAGER.LoadFEObjectPart(Root["Meshes"][MeshList[i]]["FEObjectData"]);
		RESOURCE_MANAGER.LoadFEMesh((DirectoryPath + Root["Meshes"][MeshList[i]]["FileName"].asCString()), LoadedObjectData.Name);
	}

	// Loading point clouds.
	std::vector<Json::String> PointCloudList = Root["PointClouds"].getMemberNames();
	for (size_t i = 0; i < PointCloudList.size(); i++)
	{
		FEObjectLoadedData LoadedObjectData = RESOURCE_MANAGER.LoadFEObjectPart(Root["PointClouds"][PointCloudList[i]]["FEObjectData"]);
		RESOURCE_MANAGER.LoadFEPointCloud((DirectoryPath + Root["PointClouds"][PointCloudList[i]]["FileName"].asCString()).c_str(), LoadedObjectData.Name);
	}

	// Loading textures.
	std::vector<Json::String> TexturesList = Root["Textures"].getMemberNames();
	for (size_t i = 0; i < TexturesList.size(); i++)
	{
		FEObjectLoadedData LoadedObjectData = RESOURCE_MANAGER.LoadFEObjectPart(Root["Textures"][TexturesList[i]]["FEObjectData"]);
		// Terrain textures should be loaded right away, not async.
		// 3D_TEXTURE also should be loaded right away.
		// FE_FIX_ME: That is a temporary hack.
		if (LoadedObjectData.Tag == TERRAIN_SYSTEM_RESOURCE_TAG || LoadedObjectData.Tag == "3D_TEXTURE")
		{
			RESOURCE_MANAGER.LoadFETexture((DirectoryPath + Root["Textures"][TexturesList[i]]["FileName"].asCString()));
		}
		else
		{
			RESOURCE_MANAGER.LoadFETextureAsync((DirectoryPath + Root["Textures"][TexturesList[i]]["FileName"].asCString()), LoadedObjectData.Name, nullptr, LoadedObjectData.ID);
		}
	}

	// Loading materials.
	std::vector<Json::String> MaterialsList = Root["Materials"].getMemberNames();
	for (size_t i = 0; i < MaterialsList.size(); i++)
	{
		if (RESOURCE_MANAGER.LoadMaterialFromJSON(Root["Materials"][MaterialsList[i]]) == nullptr)
			LOG.Add("FEProject::LoadResources: Error loading material " + MaterialsList[i], "FE_LOG_LOADING", FE_LOG_ERROR);
	}

	// Loading new materials.
	std::vector<Json::String> NewMaterialsList = Root["NewMaterials"].getMemberNames();
	for (size_t i = 0; i < NewMaterialsList.size(); i++)
	{
		if (RESOURCE_MANAGER.LoadNewMaterialFromJSON(Root["NewMaterials"][NewMaterialsList[i]]) == nullptr)
			LOG.Add("FEProject::LoadResources: Error loading new material " + NewMaterialsList[i], "FE_LOG_LOADING", FE_LOG_ERROR);
	}

	// Loading game models.
	std::vector<Json::String> GameModelList = Root["GameModels"].getMemberNames();
	for (size_t i = 0; i < GameModelList.size(); i++)
	{
		if (RESOURCE_MANAGER.LoadGameModelFromJSON(Root["GameModels"][GameModelList[i]]) == nullptr)
			LOG.Add("FEProject::LoadResources: Error loading game model " + GameModelList[i], "FE_LOG_LOADING", FE_LOG_ERROR);
	}

	// Loading NativeScriptModules.
	std::vector<Json::String> NativeScriptModulesList = Root["NativeScriptModules"].getMemberNames();
	for (size_t i = 0; i < NativeScriptModulesList.size(); i++)
	{
		FENativeScriptModule* LoadedNativeScriptModule = RESOURCE_MANAGER.LoadFENativeScriptModule((DirectoryPath + Root["NativeScriptModules"][NativeScriptModulesList[i]]["FileName"].asCString()));
		if (LoadedNativeScriptModule == nullptr)
			continue;
		
		NATIVE_SCRIPT_SYSTEM.ActivateNativeScriptModule(LoadedNativeScriptModule);
	}

	// Prefabs and Scenes are interconnected so we need to load them in two steps.
	// Currently Prefabs can not contain other Prefabs or Scenes, if it will change we need to change this code.
	// First load all prefab scenes.
	std::vector<Json::String> SceneList = Root["Scenes"].getMemberNames();
	for (size_t i = 0; i < SceneList.size(); i++)
	{
		FEObjectLoadedData LoadedObjectData = RESOURCE_MANAGER.LoadFEObjectPart(Root["Scenes"][SceneList[i]]["FEObjectData"]);
		if (LoadedObjectData.Tag != PREFAB_SCENE_DESCRIPTION_TAG)
			continue;

		if (SCENE_MANAGER.LoadSceneFromJSON(Root["Scenes"][SceneList[i]], FESceneFlag::PrefabDescription) == nullptr)
			LOG.Add("FEProject::LoadResources: Error loading scene " + SceneList[i], "FE_LOG_LOADING", FE_LOG_ERROR);
	}

	// Then load Prefabs and initialize them with corresponding scenes.
	std::vector<Json::String> PrefabList = Root["Prefabs"].getMemberNames();
	for (size_t i = 0; i < PrefabList.size(); i++)
	{
		if (RESOURCE_MANAGER.LoadPrefabFromJSON(Root["Prefabs"][PrefabList[i]]) == nullptr)
			LOG.Add("FEProject::LoadResources: Error loading prefab " + PrefabList[i], "FE_LOG_LOADING", FE_LOG_ERROR);
	}

	for (size_t i = 0; i < SceneList.size(); i++)
	{
		FEObjectLoadedData LoadedObjectData = RESOURCE_MANAGER.LoadFEObjectPart(Root["Scenes"][SceneList[i]]["FEObjectData"]);
		if (LoadedObjectData.Tag == PREFAB_SCENE_DESCRIPTION_TAG)
			continue;

		if (SCENE_MANAGER.LoadSceneFromJSON(Root["Scenes"][SceneList[i]], FESceneFlag::Active) == nullptr)
			LOG.Add("FEProject::LoadResources: Error loading scene " + SceneList[i], "FE_LOG_LOADING", FE_LOG_ERROR);
	}
}

void FEProject::LoadProject()
{
	std::ifstream ProjectFile;
	ProjectFile.open(ProjectFolder + "Project.txt");

	std::string FileData((std::istreambuf_iterator<char>(ProjectFile)), std::istreambuf_iterator<char>());
	ProjectFile.close();

	Json::Value Root;
	JSONCPP_STRING Error;
	Json::CharReaderBuilder Builder;

	const std::unique_ptr<Json::CharReader> Reader(Builder.newCharReader());
	if (!Reader->parse(FileData.c_str(), FileData.c_str() + FileData.size(), &Root, &Error))
		return;

	// Check file version.
	float FileVersion = Root["Version"].asFloat();
	if (FileVersion != PROJECTS_FILE_VER)
	{
		LOG.Add("FEProject::LoadProject: File version is not matching!", "FE_LOG_LOADING", FE_LOG_ERROR);
		return;
	}

	ID = UNIQUE_ID.FromString(Root["ID"].asString());
	Name = Root["Name"].asCString();
	if (Root.isMember("bWasJustCreated"))
		bWasJustCreated = Root["bWasJustCreated"].asBool();

	if (Root.isMember("CreatedWith"))
		CreatedWith = Root["CreatedWith"];

	Plugins.clear();
	if (Root.isMember("Plugins"))
	{
		for (const Json::Value& PluginData : Root["Plugins"])
			Plugins.push_back({ UNIQUE_ID.FromString(PluginData["ID"].asString()), PluginData["Name"].asString(), PluginData["Version"].asString() });
	}

	// Reported before resources are loaded, because scripts that use missing plugins could fail to load.
	const std::vector<FEProjectPluginInfo> MissingPlugins = GetMissingPlugins();
	for (size_t i = 0; i < MissingPlugins.size(); i++)
		LOG.Add("FEProject::LoadProject: Project uses plugin \"" + MissingPlugins[i].Name + "\" version " + MissingPlugins[i].Version + " with ID " + UNIQUE_ID.ToString(MissingPlugins[i].ID) + ", but it is not installed", "FE_LOG_LOADING", FE_LOG_WARNING);

	LoadResources(ProjectFolder);

	// Because of editor camera system, we need to save proper main camera for each scene.
	SaveProperMainCameras();

	// After we loaded all resources we can load editor cameras.
	Json::Value EditorCamerasData = Root["EditorCameras"];
	for (size_t i = 0; i < EditorCamerasData.size(); i++)
	{
		const FEUUID SceneID = UNIQUE_ID.FromString(EditorCamerasData[static_cast<int>(i)]["SceneID"].asCString());
		FEScene* Scene = SCENE_MANAGER.GetSceneByID(SceneID);
		if (Scene == nullptr)
			continue;

		FEEntity* EditorCameraEntity = Scene->CreateEntityFromJson(EditorCamerasData[static_cast<int>(i)]["EntityData"]);
		SceneIDToEditorCameraID[SceneID] = EditorCameraEntity->GetID();
		CAMERA_SYSTEM.SetMainCamera(EditorCameraEntity);
	}

	// Set starting scene.
	if (Root.isMember("StartingScene"))
	{
		const FEUUID StartingSceneID = UNIQUE_ID.FromString(Root["StartingScene"].asCString());
		SCENE_MANAGER.SetStartingScene(StartingSceneID);
	}

	// Now we can restore editor scenes.
	if (Root.isMember("EditorScenes"))
	{
		Json::Value OpenedScenes = Root["EditorScenes"]["Opened"];
		for (size_t i = 0; i < OpenedScenes.size(); i++)
		{
			FEScene* Scene = SCENE_MANAGER.GetSceneByID(UNIQUE_ID.FromString(OpenedScenes[std::to_string(i)]["ID"].asCString()));
			if (Scene == nullptr)
				continue;

			bool bIsPrefabDescription = OpenedScenes[std::to_string(i)]["IsPrefabDescription"].asBool();
			if (bIsPrefabDescription)
			{
				FEPrefab* PrefabThatHaveThatScene = nullptr;
				std::vector<FEUUID> PrefabList = RESOURCE_MANAGER.GetPrefabIDList();
				for (size_t j = 0; j < PrefabList.size(); j++)
				{
					FEPrefab* Prefab = RESOURCE_MANAGER.GetPrefab(PrefabList[j]);
					if (Prefab->GetScene() == Scene)
					{
						PrefabThatHaveThatScene = Prefab;
						break;
					}
				}

				if (PrefabThatHaveThatScene != nullptr)
					PREFAB_EDITOR_MANAGER.PrepareEditWinow(PrefabThatHaveThatScene);
			}
			else
			{
				EDITOR.CreateEditorWindowForScene(Scene->GetID());
			}
		}

		FEScene* FocusedScene = SCENE_MANAGER.GetSceneByID(UNIQUE_ID.FromString(Root["EditorScenes"]["FocusedSceneID"].asString()));
		if (FocusedScene != nullptr)
			EDITOR.SetFocusedScene(FocusedScene);
	}

	if (!LoadVFSData(ProjectFolder + "VFS.txt"))
		LOG.Add("Can't find VIRTUAL_FILE_SYSTEM file in project folder.", "FE_LOG_LOADING", FE_LOG_WARNING);
	
	AddMissingVFSData();
}

bool FEProject::LoadVFSData(std::string FilePath)
{
	if (!FILE_SYSTEM.DoesFileExist(FilePath))
	{
		LOG.Add("FEProject::LoadVFSData: File " + FilePath + " does not exist!", "FE_LOG_LOADING", FE_LOG_WARNING);
		return false;
	}

	VIRTUAL_FILE_SYSTEM.LoadState(FilePath);
	// Does nothing when directory already exists.
	VIRTUAL_FILE_SYSTEM.CreateDirectory("Shaders", "/");
	VIRTUAL_FILE_SYSTEM.SetDirectoryReadOnly(false, "/Shaders");

	auto Files = VIRTUAL_FILE_SYSTEM.GetDirectoryContentIDs("/Shaders");
	for (size_t i = 0; i < Files.size(); i++)
	{
		FEObject* ShaderObject = OBJECT_MANAGER.GetFEObject(Files[i]);
		if (ShaderObject == nullptr)
			VIRTUAL_FILE_SYSTEM.DeleteFile(ShaderObject, "/Shaders");
	}

	std::vector<FEUUID> ShaderList = RESOURCE_MANAGER.GetShaderIDList();
	for (size_t i = 0; i < ShaderList.size(); i++)
	{
		if (OBJECT_MANAGER.GetFEObject(ShaderList[i]) == nullptr)
			continue;
		VIRTUAL_FILE_SYSTEM.CreateFile(OBJECT_MANAGER.GetFEObject(ShaderList[i]), "/Shaders");
	}

	std::vector<FEUUID> StandardShaderList = RESOURCE_MANAGER.GetEnginePrivateShaderIDList();
	for (size_t i = 0; i < StandardShaderList.size(); i++)
	{
		if (OBJECT_MANAGER.GetFEObject(StandardShaderList[i]) == nullptr)
			continue;
		VIRTUAL_FILE_SYSTEM.CreateFile(OBJECT_MANAGER.GetFEObject(StandardShaderList[i]), "/Shaders");
	}

	VIRTUAL_FILE_SYSTEM.SetDirectoryReadOnly(true, "/Shaders");

	return true;
}

void FEProject::AddMissingVFSData()
{
	VIRTUAL_FILE_SYSTEM.CreateDirectory("Shaders", "/");

	std::vector<FEUUID> ShaderList = RESOURCE_MANAGER.GetShaderIDList();
	for (size_t i = 0; i < ShaderList.size(); i++)
	{
		if (VIRTUAL_FILE_SYSTEM.DoesFileExistAnywhere(OBJECT_MANAGER.GetFEObject(ShaderList[i])))
			continue;

		VIRTUAL_FILE_SYSTEM.CreateFile(OBJECT_MANAGER.GetFEObject(ShaderList[i]), "/Shaders");
	}

	std::vector<FEUUID> StandardShaderList = RESOURCE_MANAGER.GetEnginePrivateShaderIDList();
	for (size_t i = 0; i < StandardShaderList.size(); i++)
	{
		if (VIRTUAL_FILE_SYSTEM.DoesFileExistAnywhere(OBJECT_MANAGER.GetFEObject(StandardShaderList[i])))
			continue;

		VIRTUAL_FILE_SYSTEM.CreateFile(OBJECT_MANAGER.GetFEObject(StandardShaderList[i]), "/Shaders");
		VIRTUAL_FILE_SYSTEM.SetFileReadOnly(true, OBJECT_MANAGER.GetFEObject(StandardShaderList[i]), "/Shaders");
	}

	std::vector<FEUUID> OtherResourceList = RESOURCE_MANAGER.GetMeshIDList();
	std::vector<FEUUID> TextureList = RESOURCE_MANAGER.GetTextureIDList();
	OtherResourceList.insert(OtherResourceList.end(), TextureList.begin(), TextureList.end());
	std::vector<FEUUID> MaterialList = RESOURCE_MANAGER.GetMaterialIDList();
	OtherResourceList.insert(OtherResourceList.end(), MaterialList.begin(), MaterialList.end());
	std::vector<FEUUID> GameModelList = RESOURCE_MANAGER.GetGameModelIDList();
	OtherResourceList.insert(OtherResourceList.end(), GameModelList.begin(), GameModelList.end());
	std::vector<FEUUID> PrefabList = RESOURCE_MANAGER.GetPrefabIDList();
	OtherResourceList.insert(OtherResourceList.end(), PrefabList.begin(), PrefabList.end());
	std::vector<FEUUID> NativeScriptModuleList = RESOURCE_MANAGER.GetNativeScriptModuleIDList();
	OtherResourceList.insert(OtherResourceList.end(), NativeScriptModuleList.begin(), NativeScriptModuleList.end());
	std::vector<FEUUID> SceneList = SCENE_MANAGER.GetSceneIDList();
	// Filter prefab scenes.
	for (size_t i = 0; i < SceneList.size(); i++)
	{
		FEScene* Scene = SCENE_MANAGER.GetSceneByID(SceneList[i]);
		if (Scene->GetTag() == PREFAB_SCENE_DESCRIPTION_TAG)
			continue;

		OtherResourceList.push_back(SceneList[i]);
	}

	std::vector<FEObject*> EngineAndEditorResources;
	std::vector<FEObject*> ProjectResources;
	for (size_t i = 0; i < OtherResourceList.size(); i++)
	{
		FEObject* Resource = OBJECT_MANAGER.GetFEObject(OtherResourceList[i]);
		if (Resource == nullptr)
			continue;

		if (Resource->GetTag() == ENGINE_RESOURCE_TAG || Resource->GetTag() == EDITOR_RESOURCE_TAG)
		{
			EngineAndEditorResources.push_back(Resource);
		}
		else
		{
			ProjectResources.push_back(Resource);
		}
	}

	// Engine and editor resources are found by their names, so they are not renamed.
	const std::vector<FEObject*> AddedResources = VIRTUAL_FILE_SYSTEM.CreateMissingFiles(EngineAndEditorResources, "/");
	for (size_t i = 0; i < AddedResources.size(); i++)
		VIRTUAL_FILE_SYSTEM.SetFileReadOnly(true, AddedResources[i], "/");

	VIRTUAL_FILE_SYSTEM.CreateMissingFiles(ProjectResources, "/", true);
}

void FEProject::CreateDummyScreenshot()
{
	const size_t Width = ENGINE.GetDefaultViewport()->GetWidth();
	const size_t Height = ENGINE.GetDefaultViewport()->GetHeight();

	unsigned char* Pixels = new unsigned char[4 * Width * Height];
	for (size_t j = 0; j < Height; j++)
	{
		for (size_t i = 0; i < 4 * Width; i += 4)
		{
			Pixels[i + (j * 4 * Width)] = 0;
			Pixels[i + 1 + (j * 4 * Width)] = static_cast<char>(162);
			Pixels[i + 2 + (j * 4 * Width)] = static_cast<char>(232);
			Pixels[i + 3 + (j * 4 * Width)] = static_cast<char>(255);
		}
	}

	FETexture* TemporaryTexture = RESOURCE_MANAGER.RawDataToFETexture(Pixels, static_cast<int>(Width), static_cast<int>(Height));
	RESOURCE_MANAGER.SaveFETexture(TemporaryTexture, (GetProjectFolder() + "/Thumbnail.texture"));
	RESOURCE_MANAGER.DeleteFETexture(TemporaryTexture);
	delete[] Pixels;
}

void FEProject::AddFileToDeleteList(const std::string FileName)
{
	FilesToDelete.push_back(FileName);
}

bool FEProject::IsModified()
{
	return bModified;
}

void FEProject::SetModified(const bool NewValue)
{
	bModified = NewValue;
}

void FEProject::AddUnSavedObject(FEObject* Object)
{
	UnSavedObjects.push_back(Object);
}

void FEProject::SetProjectFolder(const std::string NewValue)
{
	if (!FILE_SYSTEM.DoesDirectoryExist(NewValue.c_str()))
	{
		LOG.Add("FEProject::SetProjectFolder: Directory " + NewValue + " does not exist!", "FE_LOG_LOADING", FE_LOG_WARNING);
		return;
	}

	ProjectFolder = NewValue;
}

void FEProject::SaveProjectTo(const std::string NewPath)
{
	if (!FILE_SYSTEM.DoesDirectoryExist(NewPath.c_str()))
	{
		LOG.Add("FEProject::SaveProjectTo: Directory " + NewPath + " does not exist!", "FE_LOG_SAVING", FE_LOG_WARNING);
		return;
	}

	SetProjectFolder(NewPath);
	ID = UNIQUE_ID.GenerateID();
	SaveProject(true);
}

void FEProject::InjectEditorCamera(FEScene* Scene)
{
	if (Scene == nullptr)
	{
		LOG.Add("FEProject::InjectEditorCamera: Scene is nullptr!", "FE_LOG_LOADING", FE_LOG_WARNING);
		return;
	}

	if (SceneIDToEditorCameraID.find(Scene->GetID()) != SceneIDToEditorCameraID.end())
	{
		FEEntity* CameraEntity = Scene->GetEntity(SceneIDToEditorCameraID[Scene->GetID()]);
		if (CameraEntity != nullptr)
		{
			LOG.Add("FEProject::InjectEditorCamera: Editor camera already exists in scene " + Scene->GetName(), "FE_LOG_LOADING", FE_LOG_WARNING);
			return;
		}
		else
		{
			SceneIDToEditorCameraID.erase(Scene->GetID());
		}
	}

	FEEntity* CameraEntity = nullptr;
	std::vector<FEPrefab*> CameraPrefab = RESOURCE_MANAGER.GetPrefabByName("Free camera prefab");
	if (CameraPrefab.size() == 0)
	{
		LOG.Add("FEProject::InjectEditorCamera: Camera prefab not found! Inserting camera manually.", "FE_LOG_LOADING", FE_LOG_WARNING);

		CameraEntity = Scene->CreateEntity("Camera");
		CameraEntity->AddComponent<FECameraComponent>();
	}
	else
	{
		FEPrefab* CameraPrefabToUse = CameraPrefab[0];
		std::vector<FEEntity*> AddedEntities = SCENE_MANAGER.InstantiatePrefab(CameraPrefabToUse, Scene, true);
		if (AddedEntities.empty())
		{
			LOG.Add("FEProject::InjectEditorCamera: Camera prefab was not instantiated correctly. Inserting camera manually.", "FE_LOG_LOADING", FE_LOG_WARNING);

			CameraEntity = Scene->CreateEntity("Camera");
			CameraEntity->AddComponent<FECameraComponent>();
		}
		else
		{
			CameraEntity = AddedEntities[0];
		}

		if (CameraEntity == nullptr)
		{
			LOG.Add("FEProject::InjectEditorCamera: Camera prefab was not instantiated correctly. Inserting camera manually.", "FE_LOG_LOADING", FE_LOG_WARNING);

			CameraEntity = Scene->CreateEntity("Camera");
			CameraEntity->AddComponent<FECameraComponent>();
		}
	}

	RESOURCE_MANAGER.SetTag(CameraEntity, EDITOR_RESOURCE_TAG);
	FECameraComponent& CameraComponent = CameraEntity->GetComponent<FECameraComponent>();
	CameraComponent.TryToSetViewportSize(128, 128);
	CameraComponent.SetDistanceFogEnabled(false);
	CAMERA_SYSTEM.SetMainCamera(CameraEntity);
	FETransformComponent& CameraTransform = CameraEntity->GetComponent<FETransformComponent>();
	CameraTransform.SetPosition(glm::vec3(-4.2269f, 15.7178f, 19.6429f));

	SceneIDToEditorCameraID[Scene->GetID()] = CameraEntity->GetID();
}

FEEntity* FEProject::InjectModelViewCamera(FEScene* Scene)
{
	if (SceneIDToEditorCameraID.find(Scene->GetID()) != SceneIDToEditorCameraID.end())
	{
		FEEntity* CameraEntity = Scene->GetEntity(SceneIDToEditorCameraID[Scene->GetID()]);
		if (CameraEntity != nullptr)
		{
			LOG.Add("FEProject::InjectModelViewCamera: Editor camera already exists in scene " + Scene->GetName(), "FE_LOG_LOADING", FE_LOG_WARNING);
			return nullptr;
		}
		else
		{
			SceneIDToEditorCameraID.erase(Scene->GetID());
		}
	}

	FEEntity* CameraEntity = nullptr;
	std::vector<FEPrefab*> CameraPrefab = RESOURCE_MANAGER.GetPrefabByName("Model view camera prefab");
	if (CameraPrefab.size() == 0)
	{
		LOG.Add("FEProject::InjectModelViewCamera: Camera prefab not found! Inserting camera manually.", "FE_LOG_LOADING", FE_LOG_WARNING);

		CameraEntity = Scene->CreateEntity("Model view camera");
		CameraEntity->AddComponent<FECameraComponent>();
	}
	else
	{
		FEPrefab* CameraPrefabToUse = CameraPrefab[0];
		std::vector<FEEntity*> AddedEntities = SCENE_MANAGER.InstantiatePrefab(CameraPrefabToUse, Scene, true);
		if (AddedEntities.empty())
		{
			LOG.Add("FEProject::InjectModelViewCamera: Camera prefab was not instantiated correctly. Inserting camera manually.", "FE_LOG_LOADING", FE_LOG_WARNING);

			CameraEntity = Scene->CreateEntity("Model view camera");
			CameraEntity->AddComponent<FECameraComponent>();
		}
		else
		{
			CameraEntity = AddedEntities[0];
		}

		if (CameraEntity == nullptr)
		{
			LOG.Add("FEProject::InjectModelViewCamera: Camera prefab was not instantiated correctly. Inserting camera manually.", "FE_LOG_LOADING", FE_LOG_WARNING);

			CameraEntity = Scene->CreateEntity("Model view camera");
			CameraEntity->AddComponent<FECameraComponent>();
		}
	}

	RESOURCE_MANAGER.SetTag(CameraEntity, EDITOR_RESOURCE_TAG);
	CAMERA_SYSTEM.SetMainCamera(CameraEntity);

	SceneIDToEditorCameraID[Scene->GetID()] = CameraEntity->GetID();

	return CameraEntity;
}

FEUUID FEProject::GetEditorCameraIDBySceneID(const FEUUID& SceneID)
{
	if (SceneIDToEditorCameraID.find(SceneID) == SceneIDToEditorCameraID.end())
	{
		LOG.Add("FEProject::GetEditorCameraIDBySceneID: Editor camera not found for scene " + UNIQUE_ID.ToString(SceneID), "FE_LOG_LOADING", FE_LOG_WARNING);
		return FEUUID();
	}

	return SceneIDToEditorCameraID[SceneID];
}

FEUUID FEProject::GetProperMainCameraIDBySceneID(const FEUUID& SceneID)
{
	if (SceneIDToProperMainCameraID.find(SceneID) == SceneIDToProperMainCameraID.end())
	{
		LOG.Add("FEProject::GetProperMainCameraIDBySceneID: Editor camera not found for scene " + UNIQUE_ID.ToString(SceneID), "FE_LOG_LOADING", FE_LOG_WARNING);
		return FEUUID();
	}

	return SceneIDToProperMainCameraID[SceneID];
}

bool FEProject::SetProperMainCameraIDBySceneID(const FEUUID& SceneID, const FEUUID& CameraID)
{
	FEScene* Scene = SCENE_MANAGER.GetSceneByID(SceneID);
	if (Scene == nullptr)
	{
		LOG.Add("FEProject::SetProperMainCameraIDBySceneID: Scene " + UNIQUE_ID.ToString(SceneID) + " not found!", "FE_LOG_LOADING", FE_LOG_WARNING);
		return false;
	}

	if (!UNIQUE_ID.IsNull(CameraID))
	{
		FEEntity* CameraEntity = Scene->GetEntity(CameraID);
		if (CameraEntity == nullptr)
		{
			LOG.Add("FEProject::SetProperMainCameraIDBySceneID: Camera " + UNIQUE_ID.ToString(CameraID) + " not found in scene " + UNIQUE_ID.ToString(SceneID), "FE_LOG_LOADING", FE_LOG_WARNING);
			return false;
		}

		if (!CameraEntity->HasComponent<FECameraComponent>())
		{
			LOG.Add("FEProject::SetProperMainCameraIDBySceneID: Entity " + UNIQUE_ID.ToString(CameraID) + " in scene " + UNIQUE_ID.ToString(SceneID) + " does not have camera component!", "FE_LOG_LOADING", FE_LOG_WARNING);
			return false;
		}
	}

	SceneIDToProperMainCameraID[SceneID] = CameraID;
	return true;
}

void FEProject::SetProperMainCamerasInsteadOfEditorCameras()
{
	auto Iterator = SceneIDToProperMainCameraID.begin();
	while (Iterator != SceneIDToProperMainCameraID.end())
	{
		FEScene* Scene = SCENE_MANAGER.GetSceneByID(Iterator->first);
		if (Scene != nullptr)
		{
			FEEntity* CurrentMainCameraEntity = CAMERA_SYSTEM.GetMainCamera(Scene);
			if (CurrentMainCameraEntity != nullptr && CurrentMainCameraEntity->GetID() != SceneIDToProperMainCameraID[Scene->GetID()])
			{
				CAMERA_SYSTEM.SetMainCamera(Scene->GetEntity(Iterator->second));
			}
		}
		Iterator++;
	}
}

void FEProject::SetEditorCamerasInsteadOfProperMainCameras()
{
	auto Iterator = SceneIDToEditorCameraID.begin();
	while (Iterator != SceneIDToEditorCameraID.end())
	{
		FEScene* Scene = SCENE_MANAGER.GetSceneByID(Iterator->first);
		if (Scene != nullptr)
		{
			FEEntity* CurrentMainCameraEntity = CAMERA_SYSTEM.GetMainCamera(Scene);
			if (CurrentMainCameraEntity != nullptr && CurrentMainCameraEntity->GetID() != SceneIDToEditorCameraID[Scene->GetID()])
			{
				CAMERA_SYSTEM.SetMainCamera(Scene->GetEntity(Iterator->second));
			}
		}
		Iterator++;
	}
}

void FEProject::SaveProperMainCameras()
{
	std::vector<FEUUID> SceneList = SCENE_MANAGER.GetSceneIDList();
	for (size_t i = 0; i < SceneList.size(); i++)
	{
		FEScene* CurrentScene = SCENE_MANAGER.GetSceneByID(SceneList[i]);
		if (CurrentScene == nullptr)
			continue;

		FEEntity* MainCameraEntity = CAMERA_SYSTEM.GetMainCamera(CurrentScene);
		if (MainCameraEntity != nullptr)
			SceneIDToProperMainCameraID[CurrentScene->GetID()] = MainCameraEntity->GetID();
	}
}

FEUUID FEProject::GetID()
{
	return ID;
}

std::vector<FEProjectPluginInfo> FEProject::GetMissingPlugins()
{
	std::vector<FEProjectPluginInfo> Result;
	const std::vector<DiscoveredPlugin>& InstalledPlugins = PLUGIN_MANAGER.GetDiscoveredPlugins();
	for (size_t i = 0; i < Plugins.size(); i++)
	{
		bool bInstalled = false;
		for (size_t j = 0; j < InstalledPlugins.size(); j++)
		{
			if (InstalledPlugins[j].Manifest.ID == Plugins[i].ID)
			{
				bInstalled = true;
				break;
			}
		}

		if (!bInstalled)
			Result.push_back(Plugins[i]);
	}

	return Result;
}

void FEProject::RemoveMissingPlugin(const FEUUID& PluginID)
{
	for (size_t i = 0; i < Plugins.size(); i++)
	{
		if (Plugins[i].ID == PluginID)
		{
			Plugins.erase(Plugins.begin() + i);
			bModified = true;
			return;
		}
	}
}

std::vector<FEUUID> FEProject::ReadPluginIDs(const std::string& ProjectFolder)
{
	std::vector<FEUUID> Result;

	Json::Value Root;
	if (!ReadProjectFile(ProjectFolder, Root) || !Root.isMember("Plugins"))
		return Result;

	for (const Json::Value& PluginData : Root["Plugins"])
		Result.push_back(UNIQUE_ID.FromString(PluginData["ID"].asString()));

	return Result;
}

bool FEProject::ReadProjectFile(const std::string& ProjectFolder, Json::Value& Root)
{
	std::ifstream ProjectFile;
	ProjectFile.open(ProjectFolder + "/Project.txt");
	if (!ProjectFile.is_open())
		return false;

	const std::string FileData((std::istreambuf_iterator<char>(ProjectFile)), std::istreambuf_iterator<char>());
	ProjectFile.close();

	JSONCPP_STRING Error;
	Json::CharReaderBuilder Builder;
	const std::unique_ptr<Json::CharReader> Reader(Builder.newCharReader());
	if (!Reader->parse(FileData.c_str(), FileData.c_str() + FileData.size(), &Root, &Error))
		return false;

	return Root.isObject() && Root.isMember("ID");
}

bool FEProject::WriteProjectFile(const std::string& ProjectFolder, const Json::Value& Root)
{
	std::ofstream ProjectFile;
	ProjectFile.open(ProjectFolder + "/Project.txt");
	if (!ProjectFile.is_open())
		return false;

	Json::StreamWriterBuilder Builder;
	ProjectFile << Json::writeString(Builder, Root);
	ProjectFile.close();
	return true;
}

FEUUID FEProject::ReadProjectID(const std::string& ProjectFolder)
{
	Json::Value Root;
	if (!ReadProjectFile(ProjectFolder, Root))
		return FEUUID();

	return UNIQUE_ID.FromString(Root["ID"].asString());
}

bool FEProject::SetNameInProjectFile(const std::string& ProjectFolder, const std::string& NewName)
{
	Json::Value Root;
	if (!ReadProjectFile(ProjectFolder, Root))
		return false;

	Root["Name"] = NewName;
	return WriteProjectFile(ProjectFolder, Root);
}

bool FEProject::SetNewIDInProjectFile(const std::string& ProjectFolder)
{
	Json::Value Root;
	if (!ReadProjectFile(ProjectFolder, Root))
		return false;

	Root["ID"] = UNIQUE_ID.ToString(UNIQUE_ID.GenerateID());
	return WriteProjectFile(ProjectFolder, Root);
}

bool FEProject::UsesPlugin(const FEUUID& PluginID) const
{
	for (size_t i = 0; i < Plugins.size(); i++)
	{
		if (Plugins[i].ID == PluginID)
			return true;
	}

	return false;
}

const std::vector<FEProjectPluginInfo>& FEProject::GetEnabledPlugins() const
{
	return Plugins;
}

// Installed plugins that given plugin or its modules depend on.
static std::vector<const DiscoveredPlugin*> GetPluginDependencies(const PluginManifest& Manifest)
{
	std::vector<const DiscoveredPlugin*> Result;
	const std::vector<DiscoveredPlugin>& InstalledPlugins = PLUGIN_MANAGER.GetDiscoveredPlugins();
	for (size_t i = 0; i < InstalledPlugins.size(); i++)
	{
		const PluginManifest& Candidate = InstalledPlugins[i].Manifest;
		if (Candidate.ID == Manifest.ID)
			continue;

		bool bDependency = std::find(Manifest.Dependencies.begin(), Manifest.Dependencies.end(), Candidate.ID) != Manifest.Dependencies.end();
		for (size_t j = 0; j < Manifest.Modules.size() && !bDependency; j++)
		{
			const std::vector<FEUUID>& ModuleDependencies = Manifest.Modules[j].Dependencies;
			for (size_t k = 0; k < Candidate.Modules.size() && !bDependency; k++)
				bDependency = std::find(ModuleDependencies.begin(), ModuleDependencies.end(), Candidate.Modules[k].ID) != ModuleDependencies.end();
		}

		if (bDependency)
			Result.push_back(&InstalledPlugins[i]);
	}

	return Result;
}

void FEProject::EnablePlugin(const PluginManifest& Manifest)
{
	if (UsesPlugin(Manifest.ID))
		return;

	Plugins.push_back({ Manifest.ID, Manifest.Name, Manifest.Version });
	bModified = true;

	const std::vector<const DiscoveredPlugin*> Dependencies = GetPluginDependencies(Manifest);
	for (size_t i = 0; i < Dependencies.size(); i++)
		EnablePlugin(Dependencies[i]->Manifest);
}

void FEProject::DisablePlugin(const FEUUID& PluginID)
{
	for (size_t i = 0; i < Plugins.size(); i++)
	{
		if (Plugins[i].ID == PluginID)
		{
			Plugins.erase(Plugins.begin() + i);
			bModified = true;
			return;
		}
	}
}

std::vector<FEUUID> FEProject::GetEnabledPluginsWithDependencies() const
{
	std::vector<FEUUID> Result;
	for (size_t i = 0; i < Plugins.size(); i++)
		Result.push_back(Plugins[i].ID);

	// Dependencies are added to the end of the list while it is processed.
	const std::vector<DiscoveredPlugin>& InstalledPlugins = PLUGIN_MANAGER.GetDiscoveredPlugins();
	for (size_t i = 0; i < Result.size(); i++)
	{
		for (size_t j = 0; j < InstalledPlugins.size(); j++)
		{
			const PluginManifest& Manifest = InstalledPlugins[j].Manifest;
			if (!(Manifest.ID == Result[i]))
				continue;

			std::vector<FEUUID> DependencyIDs = Manifest.Dependencies;
			const std::vector<const DiscoveredPlugin*> Dependencies = GetPluginDependencies(Manifest);
			for (size_t k = 0; k < Dependencies.size(); k++)
				DependencyIDs.push_back(Dependencies[k]->Manifest.ID);

			for (size_t k = 0; k < DependencyIDs.size(); k++)
			{
				if (std::find(Result.begin(), Result.end(), DependencyIDs[k]) == Result.end())
					Result.push_back(DependencyIDs[k]);
			}

			break;
		}
	}

	return Result;
}

std::vector<FEUUID> FEProject::GetEnabledDependentPlugins(const FEUUID& PluginID) const
{
	// Plugin that is not enabled could still connect enabled plugin with given one.
	std::vector<FEUUID> DependentPlugins;
	std::vector<FEUUID> IDsToCheck = { PluginID };
	const std::vector<DiscoveredPlugin>& InstalledPlugins = PLUGIN_MANAGER.GetDiscoveredPlugins();
	for (size_t i = 0; i < IDsToCheck.size(); i++)
	{
		for (size_t j = 0; j < InstalledPlugins.size(); j++)
		{
			const FEUUID& CandidateID = InstalledPlugins[j].Manifest.ID;
			if (CandidateID == PluginID || std::find(DependentPlugins.begin(), DependentPlugins.end(), CandidateID) != DependentPlugins.end())
				continue;

			const std::vector<const DiscoveredPlugin*> Dependencies = GetPluginDependencies(InstalledPlugins[j].Manifest);
			for (size_t k = 0; k < Dependencies.size(); k++)
			{
				if (Dependencies[k]->Manifest.ID == IDsToCheck[i])
				{
					DependentPlugins.push_back(CandidateID);
					IDsToCheck.push_back(CandidateID);
					break;
				}
			}
		}
	}

	std::vector<FEUUID> Result;
	for (size_t i = 0; i < DependentPlugins.size(); i++)
	{
		if (UsesPlugin(DependentPlugins[i]))
			Result.push_back(DependentPlugins[i]);
	}

	return Result;
}