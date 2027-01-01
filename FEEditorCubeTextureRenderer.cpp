#include "FEEditorCubeTextureRenderer.h"
#include "FEEditor.h"
#include "FEEditorResourceIDs.h"

FEEditorCubeTextureRenderer::FEEditorCubeTextureRenderer() {}

FEEditorCubeTextureRenderer::~FEEditorCubeTextureRenderer() {}

void FEEditorCubeTextureRenderer::InitializeResources()
{
	ViewShader = RESOURCE_MANAGER.CreateShader("FECubeTextureViewShader", RESOURCE_MANAGER.LoadGLSL("SubSystems//FocalEngine//CoreExtensions//PostProcessEffects//FE_ScreenQuad_VS.glsl").c_str(),
																		  RESOURCE_MANAGER.LoadGLSL("Resources//Materials//FE_CubeTextureView_FS.glsl").c_str(),
																		  nullptr,
																		  nullptr,
																		  nullptr,
																		  nullptr,
																		  FEEditorResourceIDs::CubeTextureViewShader);
	RESOURCE_MANAGER.SetTag(ViewShader, EDITOR_RESOURCE_TAG);
}

FEFramebuffer* FEEditorCubeTextureRenderer::CreatePicture(const int Width, const int Height)
{
	FEFramebuffer* Picture = RESOURCE_MANAGER.CreateFramebuffer();
	// Places outside of the unfolded sides and of the ball are transparent.
	Picture->SetColorAttachment(RESOURCE_MANAGER.CreateTexture(GL_RGBA, GL_RGBA, Width, Height));
	return Picture;
}

void FEEditorCubeTextureRenderer::Render(FETexture* CubeTexture, const FECubeTextureViewSettings& Settings, FEFramebuffer* Picture)
{
	if (CubeTexture == nullptr || CubeTexture->GetType() != FE_TEXTURE_TYPE::FE_TEXTURE_CUBE || Picture == nullptr)
		return;

	FETexture* Result = Picture->GetColorAttachment();
	const glm::mat3 CameraDirections = GetCameraDirections(Settings.Yaw, Settings.Pitch);

	CubeTexture->Bind(0);
	ViewShader->UpdateUniformData("ViewType", static_cast<float>(Settings.Type));
	ViewShader->UpdateUniformData("RightDirection", CameraDirections[0]);
	ViewShader->UpdateUniformData("UpDirection", CameraDirections[1]);
	ViewShader->UpdateUniformData("FrontDirection", CameraDirections[2]);
	ViewShader->UpdateUniformData("PictureSize", glm::vec2(Result->GetWidth(), Result->GetHeight()));
	ViewShader->UpdateUniformData("TangentOfHalfAngle", tanf(Settings.FieldOfView / 2.0f));
	ViewShader->UpdateUniformData("MipLevel", static_cast<float>(Settings.MipLevel));
	ViewShader->UpdateUniformData("ShownChannels", Settings.ShownChannels);
	ViewShader->UpdateUniformData("ShowBorders", Settings.bShowBorders ? 1.0f : 0.0f);
	DrawPicture(ViewShader, Picture);
	CubeTexture->UnBind();
}

void FEEditorCubeTextureRenderer::DrawPicture(const std::function<void()>& DrawFunction, FEFramebuffer* Picture)
{
	GLint PreviousFramebuffer = 0;
	GLint PreviousViewport[4];
	FE_GL_ERROR(glGetIntegerv(GL_FRAMEBUFFER_BINDING, &PreviousFramebuffer));
	FE_GL_ERROR(glGetIntegerv(GL_VIEWPORT, PreviousViewport));

	// Seamless filtering mixes pixels of neighbour sides, without it borders of the sides are visible in small mipmaps.
	const std::vector<std::pair<GLenum, bool>> NeededStates = { { GL_DEPTH_TEST, false }, { GL_CULL_FACE, false }, { GL_BLEND, false }, { GL_SCISSOR_TEST, false }, { GL_TEXTURE_CUBE_MAP_SEAMLESS, true } };
	std::vector<bool> PreviousStates;
	for (const std::pair<GLenum, bool>& State : NeededStates)
	{
		PreviousStates.push_back(glIsEnabled(State.first) == GL_TRUE);
		State.second ? glEnable(State.first) : glDisable(State.first);
	}

	Picture->Bind();
	FE_GL_ERROR(glViewport(0, 0, Picture->GetColorAttachment()->GetWidth(), Picture->GetColorAttachment()->GetHeight()));

	DrawFunction();
	Picture->UnBind();

	for (size_t i = 0; i < NeededStates.size(); i++)
		PreviousStates[i] ? glEnable(NeededStates[i].first) : glDisable(NeededStates[i].first);

	FE_GL_ERROR(glBindFramebuffer(GL_FRAMEBUFFER, PreviousFramebuffer));
	FE_GL_ERROR(glViewport(PreviousViewport[0], PreviousViewport[1], PreviousViewport[2], PreviousViewport[3]));
}

void FEEditorCubeTextureRenderer::DrawPicture(FEShader* Shader, FEFramebuffer* Picture)
{
	DrawPicture([&]() {
		Shader->Start();
		Shader->LoadUniformsDataToGPU();

		FEMesh* ScreenQuad = RESOURCE_MANAGER.GetMesh(FEEngineResourceIDs::PlaneMesh);
		FE_GL_ERROR(glBindVertexArray(ScreenQuad->GetVaoID()));
		FE_GL_ERROR(glEnableVertexAttribArray(0));
		FE_GL_ERROR(glDrawElements(GL_TRIANGLES, ScreenQuad->GetVertexCount(), GL_UNSIGNED_INT, nullptr));
		FE_GL_ERROR(glDisableVertexAttribArray(0));
		FE_GL_ERROR(glBindVertexArray(0));

		Shader->Stop();
	}, Picture);
}

glm::mat3 FEEditorCubeTextureRenderer::GetCameraDirections(const float Yaw, const float Pitch)
{
	const glm::vec3 Right = glm::vec3(cosf(Yaw), 0.0f, sinf(Yaw));
	const glm::vec3 Up = glm::vec3(-sinf(Yaw) * sinf(Pitch), cosf(Pitch), cosf(Yaw) * sinf(Pitch));
	const glm::vec3 Front = glm::vec3(sinf(Yaw) * cosf(Pitch), sinf(Pitch), -cosf(Yaw) * cosf(Pitch));
	return glm::mat3(Right, Up, Front);
}

glm::vec2 FEEditorCubeTextureRenderer::GetUnfoldedPosition(const glm::vec3& Direction)
{
	const int SideIndex = GetSideIndex(Direction);
	const glm::vec3 Place = Direction / glm::abs(Direction[SideIndex / 2]);
	// From -1 to 1 to the right and down.
	glm::vec2 Cell = glm::vec2(0.0f);
	glm::vec2 PositionInCell = glm::vec2(0.0f);
	switch (SideIndex)
	{
		case 0:
			Cell = glm::vec2(2.0f, 1.0f);
			PositionInCell = glm::vec2(Place.z, -Place.y);
			break;
		case 1:
			Cell = glm::vec2(0.0f, 1.0f);
			PositionInCell = glm::vec2(-Place.z, -Place.y);
			break;
		case 2:
			Cell = glm::vec2(1.0f, 0.0f);
			PositionInCell = glm::vec2(Place.x, -Place.z);
			break;
		case 3:
			Cell = glm::vec2(1.0f, 2.0f);
			PositionInCell = glm::vec2(Place.x, Place.z);
			break;
		case 4:
			Cell = glm::vec2(3.0f, 1.0f);
			PositionInCell = glm::vec2(-Place.x, -Place.y);
			break;
		default:
			Cell = glm::vec2(1.0f, 1.0f);
			PositionInCell = glm::vec2(Place.x, -Place.y);
			break;
	}

	return Cell + PositionInCell * 0.5f + 0.5f;
}

bool FEEditorCubeTextureRenderer::GetDirectionOfUnfoldedPosition(const glm::vec2 PositionInCells, glm::vec3& OutDirection)
{
	const glm::ivec2 Cell = glm::ivec2(glm::floor(PositionInCells));
	if (Cell.x < 0 || Cell.x > 3 || Cell.y < 0 || Cell.y > 2 || (Cell.x != 1 && Cell.y != 1))
		return false;

	const float Right = (PositionInCells.x - Cell.x) * 2.0f - 1.0f;
	const float Up = 1.0f - (PositionInCells.y - Cell.y) * 2.0f;
	if (Cell.y == 0)
	{
		OutDirection = glm::vec3(Right, 1.0f, Up);
	}
	else if (Cell.y == 2)
	{
		OutDirection = glm::vec3(Right, -1.0f, -Up);
	}
	else if (Cell.x == 0)
	{
		OutDirection = glm::vec3(-1.0f, Up, -Right);
	}
	else if (Cell.x == 1)
	{
		OutDirection = glm::vec3(Right, Up, -1.0f);
	}
	else if (Cell.x == 2)
	{
		OutDirection = glm::vec3(1.0f, Up, Right);
	}
	else
	{
		OutDirection = glm::vec3(-Right, Up, 1.0f);
	}

	return true;
}

int FEEditorCubeTextureRenderer::GetSideIndex(const glm::vec3& Direction)
{
	const glm::vec3 Size = glm::abs(Direction);
	int Axis = 2;
	if (Size.x >= Size.y && Size.x >= Size.z)
	{
		Axis = 0;
	}
	else if (Size.y >= Size.z)
	{
		Axis = 1;
	}

	return Axis * 2 + (Direction[Axis] < 0.0f ? 1 : 0);
}

glm::vec3 FEEditorCubeTextureRenderer::GetSideDirection(const int SideIndex)
{
	glm::vec3 Result = glm::vec3(0.0f);
	Result[SideIndex / 2] = SideIndex % 2 == 0 ? 1.0f : -1.0f;
	return Result;
}

const char* FEEditorCubeTextureRenderer::GetSideName(const int SideIndex)
{
	static const char* Names[] = { "+X", "-X", "+Y", "-Y", "+Z", "-Z" };
	return Names[SideIndex];
}

const char* FEEditorCubeTextureRenderer::GetSidePlaceName(const int SideIndex)
{
	static const char* Names[] = { "right", "left", "up", "down", "back", "front" };
	return Names[SideIndex];
}