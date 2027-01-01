#include "FEEditorShadowMapRenderer.h"
#include "FEEditor.h"
#include "FEEditorCubeTextureRenderer.h"
#include "FEEditorResourceIDs.h"

FEEditorShadowMapRenderer::FEEditorShadowMapRenderer() {}

FEEditorShadowMapRenderer::~FEEditorShadowMapRenderer() {}

void FEEditorShadowMapRenderer::InitializeResources()
{
	const std::string VertexShaderText = RESOURCE_MANAGER.LoadGLSL("SubSystems//FocalEngine//CoreExtensions//PostProcessEffects//FE_ScreenQuad_VS.glsl");
	MapShader = RESOURCE_MANAGER.CreateShader("FEShadowMapViewShader", VertexShaderText.c_str(),
																	   RESOURCE_MANAGER.LoadGLSL("Resources//Materials//FE_ShadowMapView_FS.glsl").c_str(),
																	   nullptr,
																	   nullptr,
																	   nullptr,
																	   nullptr,
																	   FEEditorResourceIDs::ShadowMapViewShader);
	RESOURCE_MANAGER.SetTag(MapShader, EDITOR_RESOURCE_TAG);

	SceneColorsShader = RESOURCE_MANAGER.CreateShader("FEShadowMapSceneColorsShader", VertexShaderText.c_str(),
																					  RESOURCE_MANAGER.LoadGLSL("Resources//Materials//FE_ShadowMapSceneColors_FS.glsl").c_str(),
																					  nullptr,
																					  nullptr,
																					  nullptr,
																					  nullptr,
																					  FEEditorResourceIDs::ShadowMapSceneColorsShader);
	RESOURCE_MANAGER.SetTag(SceneColorsShader, EDITOR_RESOURCE_TAG);
}

glm::vec2 FEEditorShadowMapRenderer::GetSizeInCells(const bool bDirectional)
{
	return bDirectional ? glm::vec2(2.0f, 2.0f) : glm::vec2(4.0f, 3.0f);
}

ImU32 FEEditorShadowMapRenderer::GetPartColor(const bool bDirectional, const int Part)
{
	static const ImU32 SideColors[] = { IM_COL32(0xD9, 0x53, 0x4F, 255), IM_COL32(0xF2, 0xA5, 0xA1, 255), IM_COL32(0x4F, 0xAE, 0x54, 255),
										IM_COL32(0xA9, 0xDF, 0xA6, 255), IM_COL32(0x3F, 0x86, 0xDC, 255), IM_COL32(0xA8, 0xCB, 0xF5, 255) };
	static const ImU32 CascadeColors[] = { IM_COL32(0xE0, 0x57, 0x4F, 255), IM_COL32(0x5F, 0xB8, 0x5F, 255), IM_COL32(0x4A, 0x90, 0xE2, 255), IM_COL32(0xE2, 0xB9, 0x3B, 255) };
	return bDirectional ? CascadeColors[Part % 4] : SideColors[Part];
}

void FEEditorShadowMapRenderer::RenderMap(const FEShadowMapDescription& ShadowMap, const FEShadowMapViewType ViewType, const glm::vec2 ShownRange, const glm::vec2 CenterInCells, const float CellSize, FEFramebuffer* Picture)
{
	std::vector<FETexture*> Textures = { ShadowMap.CubeDepth };
	Textures.insert(Textures.end(), std::begin(ShadowMap.CascadeDepth), std::end(ShadowMap.CascadeDepth));
	for (size_t i = 0; i < Textures.size(); i++)
	{
		if (Textures[i] != nullptr)
			Textures[i]->Bind(static_cast<unsigned int>(i));
	}

	MapShader->UpdateUniformData("ViewType", static_cast<float>(ViewType));
	MapShader->UpdateUniformData("IsDirectional", ShadowMap.bDirectional ? 1.0f : 0.0f);
	MapShader->UpdateUniformData("PictureSize", glm::vec2(Picture->GetColorAttachment()->GetWidth(), Picture->GetColorAttachment()->GetHeight()));
	MapShader->UpdateUniformData("CenterInCells", CenterInCells);
	MapShader->UpdateUniformData("CellSize", CellSize);
	MapShader->UpdateUniformData("PixelsInCell", static_cast<float>(ShadowMap.PixelsInPart));
	MapShader->UpdateUniformData("IsCellRendered", std::vector<float>(std::begin(ShadowMap.bRenderedParts), std::end(ShadowMap.bRenderedParts)));
	MapShader->UpdateUniformData("ShownRange", ShownRange);
	MapShader->UpdateUniformData("NearPlane", ShadowMap.NearPlane);
	MapShader->UpdateUniformData("FarPlane", ShadowMap.FarPlane);
	MapShader->UpdateUniformData("ConeDirection", ShadowMap.LightDirection);
	MapShader->UpdateUniformData("ConeCos", ShadowMap.ConeCos);
	MapShader->UpdateUniformData("CascadeStart", std::vector<glm::vec3>(std::begin(ShadowMap.CascadeStart), std::end(ShadowMap.CascadeStart)));
	MapShader->UpdateUniformData("CascadeEnd", std::vector<glm::vec3>(std::begin(ShadowMap.CascadeEnd), std::end(ShadowMap.CascadeEnd)));
	FEEditorCubeTextureRenderer::DrawPicture(MapShader, Picture);

	for (FETexture* Texture : Textures)
	{
		if (Texture != nullptr)
			Texture->UnBind();
	}
}

glm::vec2 FEEditorShadowMapRenderer::GetDistanceRange(const FEShadowMapDescription& ShadowMap)
{
	const int PixelsInCell = 16;
	const int Width = PixelsInCell * 4;
	const int Height = PixelsInCell * 3;
	if (DistancePicture == nullptr)
	{
		DistancePicture = RESOURCE_MANAGER.CreateFramebuffer();
		DistancePicture->SetColorAttachment(RESOURCE_MANAGER.CreateTexture(GL_RGBA32F, GL_RGBA, Width, Height));
	}

	RenderMap(ShadowMap, FEShadowMapViewType::DistanceAsNumber, glm::vec2(0.0f, 1.0f), glm::vec2(2.0f, 1.5f), PixelsInCell, DistancePicture);

	std::vector<glm::vec4> Pixels(Width * Height);
	DistancePicture->GetColorAttachment()->Bind(0);
	FE_GL_ERROR(glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_FLOAT, Pixels.data()));
	DistancePicture->GetColorAttachment()->UnBind();

	glm::vec2 Range = glm::vec2(FLT_MAX, -FLT_MAX);
	for (const glm::vec4& Pixel : Pixels)
	{
		if (Pixel.w < 0.5f)
			continue;

		Range.x = std::min(Range.x, Pixel.x);
		Range.y = std::max(Range.y, Pixel.x);
	}

	return Range.x > Range.y ? glm::vec2(0.0f, 1.0f) : Range;
}

void FEEditorShadowMapRenderer::RenderSceneColors(const FEShadowMapDescription& ShadowMap, FEEntity* CameraEntity, FEFramebuffer* Picture)
{
	FEGBuffer* GBuffer = RENDERER.GetCameraRenderingData(CameraEntity)->GBuffer;
	FETexture* Textures[] = { RENDERER.GetCameraResult(CameraEntity), GBuffer->Positions, GBuffer->GFrameBuffer->GetDepthAttachment() };
	for (unsigned int i = 0; i < 3; i++)
		Textures[i]->Bind(i);

	std::vector<glm::vec3> PartColors;
	for (int i = 0; i < 6; i++)
	{
		const ImVec4 Color = FEEditorStyle::ToVec4(GetPartColor(ShadowMap.bDirectional, i));
		PartColors.push_back(glm::vec3(Color.x, Color.y, Color.z));
	}

	SceneColorsShader->UpdateUniformData("PartColors", PartColors);
	SceneColorsShader->UpdateUniformData("IsDirectional", ShadowMap.bDirectional ? 1.0f : 0.0f);
	SceneColorsShader->UpdateUniformData("LightPosition", ShadowMap.LightPosition);
	SceneColorsShader->UpdateUniformData("FarPlane", ShadowMap.FarPlane);
	SceneColorsShader->UpdateUniformData("ConeDirection", ShadowMap.LightDirection);
	SceneColorsShader->UpdateUniformData("ConeCos", ShadowMap.ConeCos);
	SceneColorsShader->UpdateUniformData("LightView", ShadowMap.LightView);
	SceneColorsShader->UpdateUniformData("CascadeStart", std::vector<glm::vec3>(std::begin(ShadowMap.CascadeStart), std::end(ShadowMap.CascadeStart)));
	SceneColorsShader->UpdateUniformData("CascadeEnd", std::vector<glm::vec3>(std::begin(ShadowMap.CascadeEnd), std::end(ShadowMap.CascadeEnd)));
	SceneColorsShader->UpdateUniformData("CascadeReach", std::vector<float>(std::begin(ShadowMap.CascadeReach), std::end(ShadowMap.CascadeReach)));
	SceneColorsShader->UpdateUniformData("CascadesCameraPosition", ShadowMap.CascadesCameraPosition);
	SceneColorsShader->UpdateUniformData("CascadeBorder", ShadowMap.CascadeBorder);
	FEEditorCubeTextureRenderer::DrawPicture(SceneColorsShader, Picture);

	for (FETexture* Texture : Textures)
		Texture->UnBind();
}