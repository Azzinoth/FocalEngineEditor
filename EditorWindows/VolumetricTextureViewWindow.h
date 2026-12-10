#pragma once

#include "CombineChannelsToTexturePopUp.h"
#include "SceneWindow/FEAssetViewWindow.h"

class VolumetricTextureViewWindow : public FEAssetViewWindow
{
	friend class FEPrefabEditorManager;

	FEUUID TextureToViewID;
	FEUUID ViewCameraID;

	std::string ConvertStatusMessage;
	bool bConvertSucceeded = false;

	FENewMaterial* MaterialFor3DTextures = nullptr;

	void RenderInfoOverlay();

	~VolumetricTextureViewWindow();

	ImGuiButton* CloseButton = nullptr;
public:
	VolumetricTextureViewWindow(FETexture* TextureToView);
	void Render() override;
};