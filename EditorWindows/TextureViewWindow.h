#pragma once

#include "PrefabEditorManager.h"

class TextureViewWindow : public FEImGuiWindow
{
	FETexture* TextureToView = nullptr;
	FEUUID SourceTextureObjectID;

	// 2D flipbook => 3D texture conversion.
	int ConvertColumns = 1;
	int ConvertRows = 1;
	std::string ConvertStatusMessage;
	bool bConvertSucceeded = false;
	bool bConvertToCubeFailed = false;

	// If texture is not 8-bit, we should display range that is actually used in the texture, otherwise the image will look completely black or white.
	FETexture* DisplayTexture = nullptr;
	bool bUsesDisplayRange = false;
	float DataMinValue = 0.0f;
	float DataMaxValue = 1.0f;
	float DisplayMinValue = 0.0f;
	float DisplayMaxValue = 1.0f;

	bool bShowRed = true;
	bool bShowGreen = true;
	bool bShowBlue = true;
	bool bShowAlpha = false;

	float ZoomFactor = 1.0f;
	bool bFitToWindow = true;
	ImVec2 PanOffset = ImVec2(0.0f, 0.0f);

	static constexpr float DetailsPanelWidth = 400.0f;
	static constexpr float MinimumZoom = 0.05f;
	static constexpr float MaximumZoom = 16.0f;

	void RenderToolbar();
	void RenderImageCanvas(const ImVec2& CanvasSize);
	void RenderDetailsPanel(const ImVec2& PanelSize);

	void BuildDisplayTexture(FETexture* RawDataSource);
	void RebuildDisplayTexture(FETexture* RawDataSource);
	FETexture* GetRawDataSourceTexture() const;

public:
	TextureViewWindow(FETexture* InTextureToView);
	~TextureViewWindow();

	void Render() override;

	static void MarkTextureAsModified(FETexture* Texture);
	static std::string ReadableSize(size_t Bytes);
	static std::string GetFormatName(GLint InternalFormat);

	struct ChannelButton
	{
		const char* Name;
		bool* bShown;
		ImU32 Color;
	};
	static void RenderChannelButtons(const std::vector<ChannelButton>& Channels);

	// Rows of the panels of the texture windows.
	static void RenderPanelTitle(const char* Title);
	static void RenderFactRow(const char* Label, const std::string& Value, float LabelWidth, const std::string& ToolTip = "", bool bSmallValue = false);
};