#pragma once

#include "../FEngine.h"
using namespace FocalEngine;

enum class FEShadowMapViewType
{
	Shapes = 0,
	Distance = 1,
	RawDepth = 2,
	// Red channel is distance in meters, alpha is 0.0 where the map is empty.
	DistanceAsNumber = 3
};

// Shadow map of one light. Its parts are six sides of a cube for point and spot lights, and up to four cascades for a directional light.
struct FEShadowMapDescription
{
	bool bDirectional = false;
	int PixelsInPart = 0;
	bool bRenderedParts[6] = {};

	FETexture* CubeDepth = nullptr;
	glm::vec3 LightPosition = glm::vec3(0.0f);
	glm::vec3 LightDirection = glm::vec3(0.0f, 0.0f, -1.0f);
	float NearPlane = 0.0f;
	float FarPlane = 0.0f;
	// Everything is inside of the cone of a point light.
	float ConeCos = -2.0f;

	FETexture* CascadeDepth[4] = {};
	glm::mat4 LightView = glm::mat4(1.0f);
	// Corners of cascades in the view space of the light: first one has no depth, second one has the largest depth.
	glm::vec3 CascadeStart[4] = {};
	glm::vec3 CascadeEnd[4] = {};
	float CascadeReach[4] = {};
	glm::vec3 CascadesCameraPosition = glm::vec3(0.0f);
	// Part of a cascade at its borders that is not used.
	float CascadeBorder = 0.0f;
};

// Draws shadow maps for the shadow map window.
class FEEditorShadowMapRenderer
{
public:
	SINGLETON_PUBLIC_PART(FEEditorShadowMapRenderer)

	void InitializeResources();

	// Nearest and farthest distance from the light that is in the map.
	glm::vec2 GetDistanceRange(const FEShadowMapDescription& ShadowMap);
	// Cells of the map are sides of the cube as in FEEditorCubeTextureRenderer or 2 x 2 cascades.
	void RenderMap(const FEShadowMapDescription& ShadowMap, FEShadowMapViewType ViewType, glm::vec2 ShownRange, glm::vec2 CenterInCells, float CellSize, FEFramebuffer* Picture);
	// Surfaces of the scene in colors of the parts of the map.
	void RenderSceneColors(const FEShadowMapDescription& ShadowMap, FEEntity* CameraEntity, FEFramebuffer* Picture);

	static glm::vec2 GetSizeInCells(bool bDirectional);
	static ImU32 GetPartColor(bool bDirectional, int Part);
private:
	SINGLETON_PRIVATE_PART(FEEditorShadowMapRenderer)

	FEShader* MapShader = nullptr;
	FEShader* SceneColorsShader = nullptr;
	FEFramebuffer* DistancePicture = nullptr;
};

#define SHADOW_MAP_RENDERER FEEditorShadowMapRenderer::GetInstance()