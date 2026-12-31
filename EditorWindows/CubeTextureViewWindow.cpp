#include "CubeTextureViewWindow.h"

static void RenderTextWithShadow(ImDrawList* DrawList, const ImVec2 Center, const char* Text, const float FontSize)
{
	const ImVec2 TextSize = ImGui::GetFont()->CalcTextSizeA(FontSize, FLT_MAX, 0.0f, Text);
	const ImVec2 Min = ImVec2(floorf(Center.x - TextSize.x / 2.0f), floorf(Center.y - TextSize.y / 2.0f));
	DrawList->AddText(ImGui::GetFont(), FontSize, ImVec2(Min.x + 1.0f, Min.y + 1.0f), IM_COL32(0, 0, 0, 220), Text);
	DrawList->AddText(ImGui::GetFont(), FontSize, Min, IM_COL32_WHITE, Text);
}

CubeTextureViewWindow::CubeTextureViewWindow(FETexture* CubeTexture)
{
	CubeTextureID = CubeTexture->GetID();

	Size = ImVec2(1100, 720);
	Position = ImVec2(APPLICATION.GetMainWindow()->GetWidth() / 2 - Size.x / 2, APPLICATION.GetMainWindow()->GetHeight() / 2 - Size.y / 2);

	Flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoCollapse;
	bHaveCloseButton = true;
}

CubeTextureViewWindow::~CubeTextureViewWindow()
{
	DeletePictures();
}

void CubeTextureViewWindow::Open(FETexture* CubeTexture)
{
	const std::string WindowCaption = "Cube texture: " + CubeTexture->GetName() + "##" + UNIQUE_ID.ToString(CubeTexture->GetID());
	FEImGuiWindow* Window = FE_IMGUI_WINDOW_MANAGER.GetWindowByCaption(WindowCaption);
	if (Window == nullptr)
	{
		Window = new CubeTextureViewWindow(CubeTexture);
		Window->SetCaption(WindowCaption);
	}

	Window->Show();
}

void CubeTextureViewWindow::DeletePictures()
{
	delete ViewPicture;
	ViewPicture = nullptr;
	delete MapPicture;
	MapPicture = nullptr;
}

void CubeTextureViewWindow::SetFieldOfView(const float Degrees)
{
	ViewSettings.FieldOfView = glm::radians(glm::clamp(Degrees, MinimumAngle, MaximumAngle));
}

void CubeTextureViewWindow::TurnTo(const glm::vec3& Direction)
{
	const glm::vec3 UnitDirection = glm::normalize(Direction);
	ViewSettings.Pitch = glm::clamp(asinf(UnitDirection.y), -MaximumPitch, MaximumPitch);
	// Almost straight up and down yaw would jump with every pixel, so the last one stays.
	if (fabsf(UnitDirection.y) < 0.99f)
		ViewSettings.Yaw = atan2f(UnitDirection.x, -UnitDirection.z);
}

void CubeTextureViewWindow::UpdatePictureSize(FEFramebuffer*& Picture, const int Width, const int Height)
{
	if (Picture != nullptr && Picture->GetColorAttachment()->GetWidth() == Width && Picture->GetColorAttachment()->GetHeight() == Height)
		return;

	delete Picture;
	Picture = FEEditorCubeTextureRenderer::CreatePicture(Width, Height);
}

void CubeTextureViewWindow::RenderToolbar(FETexture* CubeTexture)
{
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 6.0f));
	const auto RenderLabel = [](const char* Text) {
		ImGui::AlignTextToFramePadding();
		ImGui::PushStyleColor(ImGuiCol_Text, FEEditorStyle::TextMuted);
		ImGui::TextUnformatted(Text);
		ImGui::PopStyleColor();
		ImGui::SameLine();
	};

	TextureViewWindow::RenderChannelButtons({ { "R", &bShowRed, FEEditorStyle::AxisX }, { "G", &bShowGreen, FEEditorStyle::AxisY }, { "B", &bShowBlue, FEEditorStyle::AxisZ } });

	ImGui::SameLine(0.0f, 20.0f);
	RenderLabel("Angle");
	ImGui::SetNextItemWidth(170.0f);
	float Degrees = glm::degrees(ViewSettings.FieldOfView);
	if (ImGui::SliderFloat("##Angle", &Degrees, MinimumAngle, MaximumAngle, "%.0f\xC2\xB0", ImGuiSliderFlags_AlwaysClamp))
		SetFieldOfView(Degrees);

	ImGui::SameLine(0.0f, 20.0f);
	RenderLabel("Mip");
	ImGui::SetNextItemWidth(170.0f);
	const int LastMipLevel = static_cast<int>(floorf(log2f(static_cast<float>(CubeTexture->GetWidth()))));
	ViewSettings.MipLevel = glm::clamp(ViewSettings.MipLevel, 0, LastMipLevel);
	const std::string MipText = "%d (" + std::to_string(std::max(1, CubeTexture->GetWidth() >> ViewSettings.MipLevel)) + " px)";
	ImGui::SliderInt("##Mip", &ViewSettings.MipLevel, 0, LastMipLevel, MipText.c_str(), ImGuiSliderFlags_AlwaysClamp);

	ImGui::SameLine(0.0f, 20.0f);
	ImGui::Checkbox("Sides", &bShowSides);

	ImGui::SameLine(0.0f, 20.0f);
	if (ImGui::Button(bShowMap ? "Hide map" : "Show map"))
		bShowMap = !bShowMap;

	ImGui::PopStyleVar();
	ImGui::Dummy(ImVec2(0.0f, 2.0f));

	ViewSettings.ShownChannels = glm::vec3(bShowRed ? 1.0f : 0.0f, bShowGreen ? 1.0f : 0.0f, bShowBlue ? 1.0f : 0.0f);
	ViewSettings.bShowBorders = bShowSides;
}

void CubeTextureViewWindow::RenderSideNames(ImDrawList* DrawList, const ImVec2 ViewMin, const ImVec2 ViewSize) const
{
	const glm::mat3 CameraDirections = FEEditorCubeTextureRenderer::GetCameraDirections(ViewSettings.Yaw, ViewSettings.Pitch);
	const float PixelsPerUnit = ViewSize.y / 2.0f / tanf(ViewSettings.FieldOfView / 2.0f);
	for (int i = 0; i < 6; i++)
	{
		const glm::vec3 PositionInView = FEEditorCubeTextureRenderer::GetSideDirection(i) * CameraDirections;
		// Side is behind the camera.
		if (PositionInView.z < 0.05f)
			continue;

		const ImVec2 Center = ImVec2(ViewMin.x + ViewSize.x / 2.0f + PositionInView.x / PositionInView.z * PixelsPerUnit,
									 ViewMin.y + ViewSize.y / 2.0f - PositionInView.y / PositionInView.z * PixelsPerUnit);
		const std::string Name = std::string(FEEditorCubeTextureRenderer::GetSideName(i)) + " " + FEEditorCubeTextureRenderer::GetSidePlaceName(i);
		RenderTextWithShadow(DrawList, Center, Name.c_str(), ImGui::GetFontSize());
	}
}

void CubeTextureViewWindow::RenderMap(FETexture* CubeTexture, ImDrawList* DrawList, const ImVec2 MapMin, const float CellSize, const ImVec2 ViewSize)
{
	const ImVec2 MapMax = ImVec2(MapMin.x + CellSize * 4.0f, MapMin.y + CellSize * 3.0f);
	UpdatePictureSize(MapPicture, static_cast<int>(CellSize) * 4, static_cast<int>(CellSize) * 3);
	FECubeTextureViewSettings MapSettings = ViewSettings;
	MapSettings.Type = FECubeTextureViewType::UnfoldedSides;
	CUBE_TEXTURE_RENDERER.Render(CubeTexture, MapSettings, MapPicture);

	const float Margin = 6.0f;
	const ImVec2 BackgroundMin = ImVec2(MapMin.x - Margin, MapMin.y - Margin);
	const ImVec2 BackgroundMax = ImVec2(MapMax.x + Margin, MapMax.y + Margin);
	DrawList->AddRectFilled(BackgroundMin, BackgroundMax, IM_COL32(0x16, 0x18, 0x1C, 170), 6.0f);
	DrawList->AddImage(MapPicture->GetColorAttachment()->GetTextureID(), MapMin, MapMax, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));

	// Outline of the visible part, it is broken where neighbour places are in different cells of the map.
	std::vector<ImVec2> Line;
	const auto FinishLine = [&]() {
		if (Line.size() > 1)
		{
			DrawList->AddPolyline(Line.data(), static_cast<int>(Line.size()), IM_COL32(0, 0, 0, 170), ImDrawFlags_None, 5.0f);
			DrawList->AddPolyline(Line.data(), static_cast<int>(Line.size()), FEEditorStyle::Accent, ImDrawFlags_None, 2.5f);
		}
		Line.clear();
	};

	const auto GetPositionOnMap = [&](const glm::vec3& Direction) {
		const glm::vec2 PositionInCells = FEEditorCubeTextureRenderer::GetUnfoldedPosition(Direction);
		return ImVec2(MapMin.x + PositionInCells.x * CellSize, MapMin.y + PositionInCells.y * CellSize);
	};

	const glm::mat3 CameraDirections = FEEditorCubeTextureRenderer::GetCameraDirections(ViewSettings.Yaw, ViewSettings.Pitch);
	const float HalfHeight = tanf(ViewSettings.FieldOfView / 2.0f);
	const float HalfWidth = HalfHeight * ViewSize.x / ViewSize.y;
	const glm::vec2 Corners[] = { glm::vec2(-HalfWidth, HalfHeight), glm::vec2(HalfWidth, HalfHeight), glm::vec2(HalfWidth, -HalfHeight), glm::vec2(-HalfWidth, -HalfHeight) };
	const int StepCount = 60;
	DrawList->PushClipRect(BackgroundMin, BackgroundMax, true);
	for (int i = 0; i <= StepCount * 4; i++)
	{
		const int Edge = (i / StepCount) % 4;
		const glm::vec2 PlaceOnEdge = glm::mix(Corners[Edge], Corners[(Edge + 1) % 4], static_cast<float>(i % StepCount) / StepCount);
		const ImVec2 PositionOnMap = GetPositionOnMap(CameraDirections * glm::vec3(PlaceOnEdge, 1.0f));
		if (!Line.empty() && (fabsf(PositionOnMap.x - Line.back().x) > CellSize / 4.0f || fabsf(PositionOnMap.y - Line.back().y) > CellSize / 4.0f))
			FinishLine();

		Line.push_back(PositionOnMap);
	}
	FinishLine();

	const ImVec2 ViewCenter = GetPositionOnMap(CameraDirections[2]);
	DrawList->AddCircleFilled(ViewCenter, 5.0f, IM_COL32(0, 0, 0, 170));
	DrawList->AddCircleFilled(ViewCenter, 3.5f, FEEditorStyle::Accent);

	if (bShowSides)
	{
		// In the corner of a side, because its center is where the dot often is.
		for (int i = 0; i < 6; i++)
		{
			const ImVec2 SideCenter = GetPositionOnMap(FEEditorCubeTextureRenderer::GetSideDirection(i));
			RenderTextWithShadow(DrawList, ImVec2(SideCenter.x - CellSize / 2.0f + 16.0f, SideCenter.y - CellSize / 2.0f + 13.0f), FEEditorCubeTextureRenderer::GetSideName(i), 16.0f);
		}
	}
	DrawList->PopClipRect();
}

void CubeTextureViewWindow::RenderView(FETexture* CubeTexture, const ImVec2 ViewSize)
{
	const ImVec2 ViewMin = ImGui::GetCursorScreenPos();
	const ImVec2 ViewMax = ImVec2(ViewMin.x + ViewSize.x, ViewMin.y + ViewSize.y);

	// Map takes up to 300 pixels in the left bottom corner.
	const float CellSize = floorf(std::min(300.0f, std::min(ViewSize.x * 0.45f, ViewSize.y * 0.6f)) / 4.0f);
	const ImVec2 MapMin = ImVec2(ViewMin.x + 18.0f, ViewMax.y - 18.0f - CellSize * 3.0f);
	const glm::vec2 MouseInCells = glm::vec2(ImGui::GetMousePos().x - MapMin.x, ImGui::GetMousePos().y - MapMin.y) / CellSize;
	const bool bMouseOverMap = bShowMap && MouseInCells.x >= 0.0f && MouseInCells.x < 4.0f && MouseInCells.y >= 0.0f && MouseInCells.y < 3.0f;

	ImGui::InvisibleButton("##CubeTextureView", ViewSize);
	if (ImGui::IsItemActivated())
		bMapIsDragged = bMouseOverMap;

	if (ImGui::IsItemActive())
	{
		glm::vec3 DirectionUnderMouse;
		if (!bMapIsDragged)
		{
			const float RadiansPerPixel = ViewSettings.FieldOfView / ViewSize.y;
			ViewSettings.Yaw -= ImGui::GetIO().MouseDelta.x * RadiansPerPixel;
			ViewSettings.Pitch = glm::clamp(ViewSettings.Pitch + ImGui::GetIO().MouseDelta.y * RadiansPerPixel, -MaximumPitch, MaximumPitch);
		}
		else if (FEEditorCubeTextureRenderer::GetDirectionOfUnfoldedPosition(MouseInCells, DirectionUnderMouse))
		{
			TurnTo(DirectionUnderMouse);
		}
	}

	if (ImGui::IsItemHovered())
	{
		if (ImGui::GetIO().MouseWheel != 0.0f)
			SetFieldOfView(glm::degrees(ViewSettings.FieldOfView) - ImGui::GetIO().MouseWheel * 5.0f);

		if (bMouseOverMap)
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
	}

	UpdatePictureSize(ViewPicture, static_cast<int>(ViewSize.x), static_cast<int>(ViewSize.y));
	CUBE_TEXTURE_RENDERER.Render(CubeTexture, ViewSettings, ViewPicture);

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->PushClipRect(ViewMin, ViewMax, true);
	DrawList->AddImage(ViewPicture->GetColorAttachment()->GetTextureID(), ViewMin, ViewMax, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
	if (bShowSides)
		RenderSideNames(DrawList, ViewMin, ViewSize);

	if (bShowMap)
		RenderMap(CubeTexture, DrawList, MapMin, CellSize, ViewSize);

	DrawList->PopClipRect();
	DrawList->AddRect(ViewMin, ViewMax, FEEditorStyle::CardBorder);
}

void CubeTextureViewWindow::RenderDetailsPanel(FETexture* CubeTexture, const ImVec2 PanelSize)
{
	ImGui::PushStyleColor(ImGuiCol_ChildBg, FEEditorStyle::Card);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));
	ImGui::BeginChild("##CubeTextureViewDetails", PanelSize, ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);

	const float LabelWidth = 110.0f;
	const GLint InternalFormat = CubeTexture->GetInternalFormat();
	const std::string ID = UNIQUE_ID.ToString(CubeTexture->GetID());
	const std::string SideSize = GetNumberWithSeparators(CubeTexture->GetWidth());

	TextureViewWindow::RenderPanelTitle("Cube texture");
	TextureViewWindow::RenderFactRow("Name", CubeTexture->GetName(), LabelWidth);
	TextureViewWindow::RenderFactRow("ID", ID, LabelWidth, ID + "\nClick to copy", true);
	if (ImGui::IsItemClicked())
		ImGui::SetClipboardText(ID.c_str());

	TextureViewWindow::RenderFactRow("Size", SideSize + " x " + SideSize + ", 6 sides", LabelWidth);
	TextureViewWindow::RenderFactRow("Format", TextureViewWindow::GetFormatName(InternalFormat), LabelWidth, FETexture::TextureInternalFormatToString(InternalFormat));
	TextureViewWindow::RenderFactRow("In memory", TextureViewWindow::ReadableSize(CubeTexture->GetMemorySize()), LabelWidth, "All sides with their mipmaps");

	const int SideIndex = FEEditorCubeTextureRenderer::GetSideIndex(FEEditorCubeTextureRenderer::GetCameraDirections(ViewSettings.Yaw, ViewSettings.Pitch)[2]);
	TextureViewWindow::RenderFactRow("Looks at", std::string(FEEditorCubeTextureRenderer::GetSideName(SideIndex)) + ", " + FEEditorCubeTextureRenderer::GetSidePlaceName(SideIndex), LabelWidth);

	ImGui::Dummy(ImVec2(0.0f, 6.0f));
	TextureViewWindow::RenderPanelTitle("Sampling");

	const char* FilterOptions[] = { "Nearest", "Linear" };
	RenderRowLabel("Filtering", LabelWidth);
	ImGui::SetNextItemWidth(-1.0f);
	int CurrentFilter = static_cast<int>(CubeTexture->GetFilterType());
	if (ImGui::Combo("##Filtering", &CurrentFilter, FilterOptions, IM_ARRAYSIZE(FilterOptions)))
	{
		CubeTexture->SetFilterType(static_cast<FE_TEXTURE_MINMAG_FILTER_TYPE>(CurrentFilter));
		// SetFilterType turns mipmaps off.
		CubeTexture->SetMipmapFilterType(CubeTexture->GetMipmapFilterType());
		TextureViewWindow::MarkTextureAsModified(CubeTexture);
	}

	ImGui::EndChild();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();
}

void CubeTextureViewWindow::Render()
{
	FEImGuiWindow::Render();

	if (!IsVisible())
		return;

	FETexture* CubeTexture = RESOURCE_MANAGER.GetTexture(CubeTextureID);
	if (CubeTexture == nullptr || GetUserRequestedClose())
	{
		Close();
		DeletePictures();
		FEImGuiWindow::OnRenderEnd();
		return;
	}

	RenderToolbar(CubeTexture);

	const ImVec2 ContentArea = ImGui::GetContentRegionAvail();
	const ImVec2 ViewSize = ImVec2(floorf(std::max(64.0f, ContentArea.x - DetailsPanelWidth - 8.0f)), floorf(std::max(64.0f, ContentArea.y)));
	RenderView(CubeTexture, ViewSize);
	ImGui::SameLine(0.0f, 8.0f);
	RenderDetailsPanel(CubeTexture, ImVec2(DetailsPanelWidth, ViewSize.y));

	FEImGuiWindow::OnRenderEnd();
}