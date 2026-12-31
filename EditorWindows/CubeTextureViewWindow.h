#pragma once

#include "TextureViewWindow.h"
#include "../FEEditorCubeTextureRenderer.h"

class CubeTextureViewWindow : public FEImGuiWindow
{
	FEUUID CubeTextureID;

	FECubeTextureViewSettings ViewSettings;
	bool bShowRed = true;
	bool bShowGreen = true;
	bool bShowBlue = true;
	bool bShowSides = true;
	bool bShowMap = true;
	bool bMapIsDragged = false;

	FEFramebuffer* ViewPicture = nullptr;
	FEFramebuffer* MapPicture = nullptr;

	static constexpr float DetailsPanelWidth = 400.0f;
	static constexpr float MinimumAngle = 20.0f;
	static constexpr float MaximumAngle = 130.0f;
	static constexpr float MaximumPitch = 1.55f;

	void SetFieldOfView(float Degrees);
	void TurnTo(const glm::vec3& Direction);

	void RenderToolbar(FETexture* CubeTexture);
	void RenderView(FETexture* CubeTexture, ImVec2 ViewSize);
	void RenderSideNames(ImDrawList* DrawList, ImVec2 ViewMin, ImVec2 ViewSize) const;
	void RenderMap(FETexture* CubeTexture, ImDrawList* DrawList, ImVec2 MapMin, float CellSize, ImVec2 ViewSize);
	void RenderDetailsPanel(FETexture* CubeTexture, ImVec2 PanelSize);

	static void UpdatePictureSize(FEFramebuffer*& Picture, int Width, int Height);
	void DeletePictures();

	CubeTextureViewWindow(FETexture* CubeTexture);
	~CubeTextureViewWindow();
public:
	static void Open(FETexture* CubeTexture);

	void Render() override;
};