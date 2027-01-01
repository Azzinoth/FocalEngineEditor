#pragma once

#include "TextureViewWindow.h"
#include "../FEEditorCubeTextureRenderer.h"
#include "../FEEditorShadowMapRenderer.h"

class ShadowMapWindow : public FEImGuiWindow
{
	// Place that was picked in the map or in the scene.
	struct PickedPlace
	{
		bool bPicked = false;
		bool bInScene = false;
		glm::vec2 PositionInCells = glm::vec2(0.0f);
		glm::vec3 ScenePosition = glm::vec3(0.0f);
		glm::vec3 SceneNormal = glm::vec3(0.0f);
	};

	struct PlaceInfo
	{
		std::string Result;

		// Side of the cube or cascade, -1 if the place is not in the map.
		int Part = -1;
		glm::ivec2 Pixel = glm::ivec2(0);
		glm::vec2 PixelCenterInCells = glm::vec2(0.0f);
		float PixelSize = 0.0f;

		// Ray of light that goes through the pixel.
		glm::vec3 RayStart = glm::vec3(0.0f);
		glm::vec3 RayEnd = glm::vec3(0.0f);

		// Surface that is written in the map.
		float Depth = 1.0f;
		bool bHasSurface = false;
		glm::vec3 SurfacePosition = glm::vec3(0.0f);
		float SurfaceDistance = 0.0f;

		bool bInScene = false;
		bool bLit = false;
		const char* SceneLabel = "";
		glm::vec3 ScenePosition = glm::vec3(0.0f);
		float SceneDistance = 0.0f;
	};

	FEUUID SceneID;
	FEUUID LightID;
	FEShadowMapDescription ShadowMap;
	glm::vec2 DistanceRange = glm::vec2(0.0f, 1.0f);

	FEShadowMapViewType ViewType = FEShadowMapViewType::Shapes;
	bool bShowArea = true;
	bool bShowSceneColors = false;
	bool bPickInScene = false;
	float Zoom = 1.0f;
	glm::vec2 CenterInCells = glm::vec2(0.0f);

	PickedPlace PlaceUnderMouseInMap;
	PickedPlace PlaceUnderMouseInScene;
	PickedPlace KeptPlace;
	// Mouse is still over the map after a click, it is ignored until it moves.
	bool bMovedWithKeys = false;
	PlaceInfo CurrentPlace;

	std::vector<FELine> SceneLines;
	glm::vec3 FrozenCameraCorners[4] = {};

	FEFramebuffer* MapPicture = nullptr;
	FEFramebuffer* SceneColorsPicture = nullptr;

	static constexpr float MaximumZoom = 256.0f;

	FEEntity* GetLight() const;
	void ReleaseResources();
	// Returns text for the user if there is no map to show.
	std::string UpdateShadowMap(FEEntity* LightEntity);
	void SetCascadesFrozen(bool NewValue);

	float ReadDepth(int Part, const glm::vec3& PositionInPart) const;
	glm::vec3 GetScenePosition(int Part, const glm::vec3& PositionInPart) const;
	bool ReadPixel(glm::vec2 PositionInCells, PlaceInfo& Info) const;
	PlaceInfo GetPlaceInfo(const PickedPlace& Place) const;
	PlaceInfo GetScenePlaceInfo(const PickedPlace& Place) const;

	void RenderToolbar();
	void RenderMap(ImVec2 CanvasSize, const std::string& Message);
	void RenderLegend();
	void RenderFacts();

	void AddPyramidLines(const glm::vec3& Top, const glm::vec3 (&Corners)[4], ImU32 Color, float Width);
	void UpdateSceneLines();
public:
	ShadowMapWindow();

	void Open(FEEntity* LightEntity);
	void Render() override;

	// Scene window calls it after the picture of the scene was drawn.
	void RenderSceneOverlay(FEScene* Scene, const ImRect& View);
	bool IsPickingInScene(FEScene* Scene) const;
};
inline ShadowMapWindow ShadowMapWindowObject;