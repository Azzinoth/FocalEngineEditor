#include "FEEditorSceneIconManager.h"
#include "FEEditor.h"
#include "FEEditorResourceIDs.h"

// Shader of icons uses only position of an instance. Scale is tiny, so entity with instances is never picked by a click in the scene.
// Shader reads the larger scale as a mark of a selected owner.
static const float InstanceScale = 0.001f;
static const float InstanceScaleOfSelectedOwner = 0.002f;

FEEditorSceneIconManager::FEEditorSceneIconManager() {}
FEEditorSceneIconManager::~FEEditorSceneIconManager() {}

void FEEditorSceneIconManager::InitializeResources()
{
	IconShader = RESOURCE_MANAGER.CreateShader("FESceneIconShader", RESOURCE_MANAGER.LoadGLSL("Resources//Materials//FE_SceneIcon_INSTANCED_VS.glsl").c_str(),
																	RESOURCE_MANAGER.LoadGLSL("Resources//Materials//FE_SceneIcon_FS.glsl").c_str(),
																	nullptr,
																	nullptr,
																	nullptr,
																	nullptr,
																	FEEditorResourceIDs::SceneIconShader);
	RESOURCE_MANAGER.SetTag(IconShader, EDITOR_RESOURCE_TAG);

	Groups = {
		{ "Lights", &typeid(FELightComponent) },
		{ "Cameras", &typeid(FECameraComponent) },
		{ "Particles", &typeid(FEParticleComponent) }
	};

	const auto GetEntitiesWithLight = [](FEScene* Scene) { return Scene->GetEntityIDListWithComponent<FELightComponent>(); };
	for (const FE_LIGHT_TYPE LightType : { FE_DIRECTIONAL_LIGHT, FE_POINT_LIGHT, FE_SPOT_LIGHT })
	{
		AddKind(0, SCENE_GRAPH_WINDOW.GetLightIcon(LightType), GetEntitiesWithLight, [LightType](FEEntity* Entity) {
			return Entity->GetComponent<FELightComponent>().GetType() == LightType;
		});
	}

	AddKind(1, SCENE_GRAPH_WINDOW.GetComponentIcon(typeid(FECameraComponent)), [](FEScene* Scene) { return Scene->GetEntityIDListWithComponent<FECameraComponent>(); });
	AddKind(2, SCENE_GRAPH_WINDOW.GetComponentIcon(typeid(FEParticleComponent)), [](FEScene* Scene) { return Scene->GetEntityIDListWithComponent<FEParticleComponent>(); });

	LoadSettings();
}

void FEEditorSceneIconManager::AddKind(const size_t GroupIndex, FETexture* Icon, std::function<std::vector<FEUUID>(FEScene*)> GetEntitiesThatCouldHaveIcon, std::function<bool(FEEntity*)> HasIcon)
{
	const std::string Name = "SceneIcon_" + std::to_string(Kinds.size());
	const ImVec4 Color = FEEditorStyle::ToVec4(FEEditorStyle::GetComponentColor(*Groups[GroupIndex].ComponentType));

	FEMaterial* Material = RESOURCE_MANAGER.CreateMaterial(Name + "_Material");
	Material->Shader = IconShader;
	Material->SetAlbedoMap(Icon);
	Material->SetBaseColor(glm::vec3(Color.x, Color.y, Color.z));
	RESOURCE_MANAGER.SetTag(Material, EDITOR_RESOURCE_TAG);

	IconKind NewKind;
	NewKind.GroupIndex = GroupIndex;
	NewKind.GameModel = RESOURCE_MANAGER.CreateGameModel(RESOURCE_MANAGER.GetMesh(FEEngineResourceIDs::PlaneMesh), Material, Name + "_GameModel");
	RESOURCE_MANAGER.SetTag(NewKind.GameModel, EDITOR_RESOURCE_TAG);
	NewKind.GetEntitiesThatCouldHaveIcon = GetEntitiesThatCouldHaveIcon;
	NewKind.HasIcon = HasIcon;
	Kinds.push_back(NewKind);
}

FEEntity* FEEditorSceneIconManager::CreateEntityWithInstances(FEScene* Scene, const IconKind& Kind)
{
	FEEntity* NewEntity = Scene->CreateEntity(Kind.GameModel->GetName());
	RESOURCE_MANAGER.SetTag(NewEntity, EDITOR_RESOURCE_TAG);

	NewEntity->AddComponent<FEGameModelComponent>(Kind.GameModel);
	FEGameModelComponent& GameModelComponent = NewEntity->GetComponent<FEGameModelComponent>();
	GameModelComponent.SetCastShadows(false);
	GameModelComponent.SetReceivingShadows(false);
	GameModelComponent.SetIsPostprocessApplied(false);

	NewEntity->AddComponent<FEInstancedComponent>();
	NewEntity->GetComponent<FEInstancedComponent>().SetCullingType(FE_CULLING_NONE);
	return NewEntity;
}

bool FEEditorSceneIconManager::IsKindShown(const size_t KindIndex) const
{
	return bShowIcons && Groups[Kinds[KindIndex].GroupIndex].bShown;
}

void FEEditorSceneIconManager::SetIconsHiddenInScene(FEScene* Scene, const bool bHidden)
{
	auto SceneIterator = PerSceneData.find(Scene->GetID());
	if (SceneIterator == PerSceneData.end())
		return;

	for (size_t i = 0; i < SceneIterator->second.size(); i++)
	{
		FEEntity* EntityWithInstances = Scene->GetEntity(SceneIterator->second[i].EntityWithInstancesID);
		if (EntityWithInstances != nullptr)
			EntityWithInstances->SetComponentVisible(ComponentVisibilityType::GAME_MODEL, !bHidden && IsKindShown(i));
	}
}

void FEEditorSceneIconManager::Update()
{
	IconShader->UpdateUniformData("IconSizeInPixels", IconSizeInPixels);
	IconShader->UpdateUniformData("IconsAreOnTop", bIconsAreOnTop ? 1.0f : 0.0f);

	auto SceneIterator = PerSceneData.begin();
	while (SceneIterator != PerSceneData.end())
	{
		if (SCENE_MANAGER.GetSceneByID(SceneIterator->first) == nullptr)
		{
			SceneIterator = PerSceneData.erase(SceneIterator);
		}
		else
		{
			SceneIterator++;
		}
	}

	const std::vector<FEEditorSceneWindow*>& SceneWindows = EDITOR_SCENE_WINDOW_MANAGER.GetAllSceneWindows();
	for (size_t i = 0; i < SceneWindows.size(); i++)
	{
		FEScene* Scene = SceneWindows[i]->GetScene();
		if (Scene != nullptr && Scene->HasFlag(FESceneFlag::EditorMode))
			UpdateScene(Scene);
	}
}

void FEEditorSceneIconManager::UpdateScene(FEScene* Scene)
{
	std::vector<IconsOfKindInScene>& SceneData = PerSceneData[Scene->GetID()];
	SceneData.resize(Kinds.size());
	const FEEntity* SelectedEntity = SELECTED.GetSelected(Scene);

	for (size_t i = 0; i < Kinds.size(); i++)
	{
		FEEntity* EntityWithInstances = Scene->GetEntity(SceneData[i].EntityWithInstancesID);
		if (EntityWithInstances != nullptr)
			EntityWithInstances->SetComponentVisible(ComponentVisibilityType::GAME_MODEL, IsKindShown(i));

		if (!IsKindShown(i))
			continue;

		std::vector<ShownIcon> CurrentIcons;
		const std::vector<FEUUID> EntityIDList = Kinds[i].GetEntitiesThatCouldHaveIcon(Scene);
		for (size_t j = 0; j < EntityIDList.size(); j++)
		{
			FEEntity* Entity = Scene->GetEntity(EntityIDList[j]);
			if (Entity == nullptr || Entity->GetTag() == EDITOR_RESOURCE_TAG)
				continue;

			if (Kinds[i].HasIcon != nullptr && !Kinds[i].HasIcon(Entity))
				continue;

			CurrentIcons.push_back({ EntityIDList[j], Entity->GetComponent<FETransformComponent>().GetPosition(FE_WORLD_SPACE), Entity == SelectedEntity });
		}

		// Entity with instances is created with the first icon, so scenes of asset windows stay without it.
		if (EntityWithInstances == nullptr)
		{
			if (CurrentIcons.empty())
				continue;

			EntityWithInstances = CreateEntityWithInstances(Scene, Kinds[i]);
			SceneData[i].EntityWithInstancesID = EntityWithInstances->GetID();
			SceneData[i].Shown.clear();
		}

		if (CurrentIcons == SceneData[i].Shown)
			continue;

		INSTANCED_RENDERING_SYSTEM.ClearInstance(EntityWithInstances);
		for (size_t j = 0; j < CurrentIcons.size(); j++)
		{
			const float Scale = CurrentIcons[j].bOwnerIsSelected ? InstanceScaleOfSelectedOwner : InstanceScale;
			INSTANCED_RENDERING_SYSTEM.AddIndividualInstance(EntityWithInstances, glm::scale(glm::translate(glm::mat4(1.0f), CurrentIcons[j].Position), glm::vec3(Scale)));
		}

		SceneData[i].Shown = CurrentIcons;
	}
}

FEEntity* FEEditorSceneIconManager::GetOwnerOfIconUnderMouse(FEScene* Scene)
{
	auto SceneIterator = PerSceneData.find(Scene->GetID());
	if (SceneIterator == PerSceneData.end())
		return nullptr;

	FEEntity* CameraEntity = CAMERA_SYSTEM.GetMainCamera(Scene);
	FEViewport* Viewport = CAMERA_SYSTEM.GetMainCameraViewport(Scene);
	if (CameraEntity == nullptr || Viewport == nullptr)
		return nullptr;

	FECameraComponent& CameraComponent = CameraEntity->GetComponent<FECameraComponent>();
	const float Width = static_cast<float>(CameraComponent.GetRenderTargetWidth());
	const float Height = static_cast<float>(CameraComponent.GetRenderTargetHeight());
	const float MouseX = static_cast<float>(EDITOR.GetMouseX() - Viewport->GetX());
	const float MouseY = static_cast<float>(EDITOR.GetMouseY() - Viewport->GetY());
	if (MouseX < 0.0f || MouseY < 0.0f || MouseX >= Width || MouseY >= Height)
		return nullptr;

	// Distance from the camera to what is drawn under the mouse, to know if an icon is hidden behind it.
	float DistanceToSceneUnderMouse = FLT_MAX;
	if (!bIconsAreOnTop)
	{
		float Depth = 1.0f;
		FEFramebuffer* SceneFramebuffer = RENDERER.GetCameraRenderingData(CameraEntity)->SceneToTextureFB;
		SceneFramebuffer->Bind();
		FE_GL_ERROR(glReadPixels(static_cast<GLint>(MouseX), static_cast<GLint>(Height - 1.0f - MouseY), 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &Depth));
		SceneFramebuffer->UnBind();

		const float Near = CameraComponent.GetNearPlane();
		const float Far = CameraComponent.GetFarPlane();
		DistanceToSceneUnderMouse = 2.0f * Near * Far / (Far + Near - (Depth * 2.0f - 1.0f) * (Far - Near));
	}

	FEEntity* Result = nullptr;
	float DistanceToNearestIcon = FLT_MAX;
	const std::vector<IconsOfKindInScene>& SceneData = SceneIterator->second;
	for (size_t i = 0; i < SceneData.size(); i++)
	{
		if (!IsKindShown(i))
			continue;

		for (size_t j = 0; j < SceneData[i].Shown.size(); j++)
		{
			const glm::vec4 PositionInView = CameraComponent.GetViewMatrix() * glm::vec4(SceneData[i].Shown[j].Position, 1.0f);
			const float DistanceToIcon = -PositionInView.z;
			// An icon writes its own depth, so a small difference is allowed.
			if (DistanceToIcon < CameraComponent.GetNearPlane() || DistanceToIcon >= DistanceToNearestIcon || DistanceToIcon > DistanceToSceneUnderMouse * 1.01f)
				continue;

			const glm::vec4 PositionInClipSpace = CameraComponent.GetProjectionMatrix() * PositionInView;
			const float IconX = (PositionInClipSpace.x / PositionInClipSpace.w * 0.5f + 0.5f) * Width;
			const float IconY = (0.5f - PositionInClipSpace.y / PositionInClipSpace.w * 0.5f) * Height;
			if (abs(IconX - MouseX) > IconSizeInPixels / 2.0f || abs(IconY - MouseY) > IconSizeInPixels / 2.0f)
				continue;

			FEEntity* Owner = Scene->GetEntity(SceneData[i].Shown[j].OwnerID);
			if (Owner == nullptr)
				continue;

			Result = Owner;
			DistanceToNearestIcon = DistanceToIcon;
		}
	}

	return Result;
}

void FEEditorSceneIconManager::LoadSettings()
{
	const Json::Value Settings = EDITOR.GetSettingsSection("SceneIcons");
	if (!Settings.isObject())
		return;

	bShowIcons = Settings.get("ShowIcons", bShowIcons).asBool();
	for (size_t i = 0; i < Groups.size(); i++)
		Groups[i].bShown = Settings["ShownGroups"].get(Groups[i].Name, Groups[i].bShown).asBool();

	IconSizeInPixels = std::clamp(Settings.get("IconSizeInPixels", IconSizeInPixels).asFloat(), MinIconSizeInPixels, MaxIconSizeInPixels);
	bIconsAreOnTop = Settings.get("IconsAreOnTop", bIconsAreOnTop).asBool();
}

void FEEditorSceneIconManager::SaveSettings() const
{
	Json::Value Settings;
	Settings["ShowIcons"] = bShowIcons;
	for (size_t i = 0; i < Groups.size(); i++)
		Settings["ShownGroups"][Groups[i].Name] = Groups[i].bShown;

	Settings["IconSizeInPixels"] = IconSizeInPixels;
	Settings["IconsAreOnTop"] = bIconsAreOnTop;

	EDITOR.SaveSettingsSection("SceneIcons", Settings);
}