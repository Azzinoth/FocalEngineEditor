#pragma once

#include "../FEngine.h"
using namespace FocalEngine;

enum class FECubeTextureViewType
{
	LookAround = 0,
	UnfoldedSides = 1,
	MirrorBall = 2
};

struct FECubeTextureViewSettings
{
	FECubeTextureViewType Type = FECubeTextureViewType::LookAround;
	// Angles are in radians, with zero yaw and pitch camera looks at -Z.
	float Yaw = 0.0f;
	float Pitch = 0.0f;
	float FieldOfView = glm::radians(80.0f);
	int MipLevel = 0;
	glm::vec3 ShownChannels = glm::vec3(1.0f);
	bool bShowBorders = false;
};

// Draws cube textures for windows and previews.
class FEEditorCubeTextureRenderer
{
public:
	SINGLETON_PUBLIC_PART(FEEditorCubeTextureRenderer)

	void InitializeResources();

	static FEFramebuffer* CreatePicture(int Width, int Height);
	void Render(FETexture* CubeTexture, const FECubeTextureViewSettings& Settings, FEFramebuffer* Picture);
	// Calls a function that draws into the picture. State of OpenGL is restored after it.
	static void DrawPicture(const std::function<void()>& DrawFunction, FEFramebuffer* Picture);
	// Fills the whole picture with a shader, its uniforms and textures should be set before.
	static void DrawPicture(FEShader* Shader, FEFramebuffer* Picture);

	// Columns are right, up and front directions of the camera.
	static glm::mat3 GetCameraDirections(float Yaw, float Pitch);
	// Unfolded sides are a cross of 4 x 3 cells, position is in cells from the top left corner.
	static glm::vec2 GetUnfoldedPosition(const glm::vec3& Direction);
	// Returns false for the empty corners of the cross.
	static bool GetDirectionOfUnfoldedPosition(glm::vec2 PositionInCells, glm::vec3& OutDirection);
	// Names of sides are in order of OpenGL: +X, -X, +Y, -Y, +Z, -Z.
	static int GetSideIndex(const glm::vec3& Direction);
	static glm::vec3 GetSideDirection(int SideIndex);
	static const char* GetSideName(int SideIndex);
	static const char* GetSidePlaceName(int SideIndex);
private:
	SINGLETON_PRIVATE_PART(FEEditorCubeTextureRenderer)

	FEShader* ViewShader = nullptr;
};

#define CUBE_TEXTURE_RENDERER FEEditorCubeTextureRenderer::GetInstance()