#include "CurveAndGradientEditorWidgets.h"
#include "../FEEditor.h"

static const ImU32 DarkOutlineColor = IM_COL32(0x0C, 0x0D, 0x10, 255);
// Keys at the ends of the time axis are fully inside of an editor.
static const float TimeAxisPadding = 8.0f;
static const float AxisFontSize = 13.0f;
static const float DistanceToGrabKey = 8.0f;

static float TimeToX(const float Time, const float MinX, const float Width)
{
	return floorf(MinX + TimeAxisPadding + Time * (Width - TimeAxisPadding * 2.0f)) + 0.5f;
}

static float XToTime(const float X, const float MinX, const float Width)
{
	return std::clamp((X - MinX - TimeAxisPadding) / (Width - TimeAxisPadding * 2.0f), 0.0f, 1.0f);
}

static std::vector<ImVec2> GetCurveLinePoints(const FECurve& Curve, const ImVec2 Min, const ImVec2 Size, const float ValueRange, const float VerticalPadding)
{
	std::vector<ImVec2> Points;
	if (Curve.GetKeyCount() == 0)
		return Points;

	const auto ValueToY = [&](const float Value) { return Min.y + Size.y - VerticalPadding - Value / ValueRange * (Size.y - VerticalPadding * 2.0f); };
	Points.push_back(ImVec2(Min.x, ValueToY(Curve.GetKey(0).Value)));
	for (size_t i = 0; i < Curve.GetKeyCount(); i++)
	{
		const FECurveKey Key = Curve.GetKey(i);
		const float KeyX = TimeToX(Key.Time, Min.x, Size.x);
		Points.push_back(ImVec2(KeyX, ValueToY(Key.Value)));
		if (i + 1 == Curve.GetKeyCount())
			break;

		const FECurveKey NextKey = Curve.GetKey(i + 1);
		const float NextKeyX = TimeToX(NextKey.Time, Min.x, Size.x);
		if (Key.InterpolationToNextKey == FEEasingFunction::Constant)
		{
			Points.push_back(ImVec2(NextKeyX, ValueToY(Key.Value)));
		}
		else
		{
			const float DistanceBetweenPoints = 3.0f;
			for (float X = KeyX + DistanceBetweenPoints; X < NextKeyX; X += DistanceBetweenPoints)
				Points.push_back(ImVec2(X, ValueToY(glm::mix(Key.Value, NextKey.Value, FEEasing::GetEasedFactor(Key.InterpolationToNextKey, (X - KeyX) / (NextKeyX - KeyX))))));
		}
	}

	Points.push_back(ImVec2(Min.x + Size.x, Points.back().y));
	return Points;
}

static void RenderCurveLine(const std::vector<ImVec2>& Points, const float ZeroValueY, const float Thickness)
{
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	const ImU32 FillColor = (FEEditorStyle::Accent & ~IM_COL32_A_MASK) | (static_cast<ImU32>(42) << IM_COL32_A_SHIFT);
	// Anti-aliasing would leave seams between the parts of the fill.
	const ImDrawListFlags FlagsBeforeFill = DrawList->Flags;
	DrawList->Flags &= ~ImDrawListFlags_AntiAliasedFill;
	for (size_t i = 1; i < Points.size(); i++)
	{
		const ImVec2 AreaUnderLine[4] = { Points[i - 1], Points[i], ImVec2(Points[i].x, ZeroValueY), ImVec2(Points[i - 1].x, ZeroValueY) };
		DrawList->AddConvexPolyFilled(AreaUnderLine, 4, FillColor);
	}

	DrawList->Flags = FlagsBeforeFill;

	DrawList->AddPolyline(Points.data(), static_cast<int>(Points.size()), FEEditorStyle::Text, ImDrawFlags_None, Thickness);
}

static void RenderTimeAxisNames(const ImVec2 Min, const float Width, const char* TimeStartName, const char* TimeEndName)
{
	RenderTextAt(ImVec2(Min.x + TimeAxisPadding - 2.0f, Min.y), FEEditorStyle::TextDisabled, TimeStartName, AxisFontSize);
	RenderTextAt(ImVec2(Min.x + Width - TimeAxisPadding + 2.0f - GetTextWidth(TimeEndName, AxisFontSize), Min.y), FEEditorStyle::TextDisabled, TimeEndName, AxisFontSize);
	ImGui::Dummy(ImVec2(Width, AxisFontSize + 2.0f));
}

static void RenderCheckerboard(const ImVec2 Min, const ImVec2 Max)
{
	const float CellSize = 7.0f;
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, Max, IM_COL32(0x3A, 0x3D, 0x44, 255));
	DrawList->PushClipRect(Min, Max, true);
	for (int Row = 0; Min.y + static_cast<float>(Row) * CellSize < Max.y; Row++)
	{
		for (int Column = Row % 2; Min.x + static_cast<float>(Column) * CellSize < Max.x; Column += 2)
		{
			const ImVec2 CellMin = ImVec2(Min.x + static_cast<float>(Column) * CellSize, Min.y + static_cast<float>(Row) * CellSize);
			DrawList->AddRectFilled(CellMin, ImVec2(CellMin.x + CellSize, CellMin.y + CellSize), IM_COL32(0x5C, 0x60, 0x68, 255));
		}
	}

	DrawList->PopClipRect();
}

// Gradient with its alpha over a checkerboard. Time 0 is at TimeStartX, time 1 at TimeEndX.
static void RenderGradientBar(const FEGradient& Gradient, const ImVec2 Min, const ImVec2 Max, const float TimeStartX, const float TimeEndX, const glm::vec4 ColorMultiplier = glm::vec4(1.0f))
{
	const float StripWidth = 2.0f;
	RenderCheckerboard(Min, Max);
	for (float X = Min.x; X < Max.x; X += StripWidth)
	{
		const glm::vec4 Color = ColorMultiplier * Gradient.GetColor(std::clamp((X + StripWidth / 2.0f - TimeStartX) / (TimeEndX - TimeStartX), 0.0f, 1.0f));
		ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(X, Min.y), ImVec2(std::min(X + StripWidth, Max.x), Max.y), ImGui::ColorConvertFloat4ToU32(ImVec4(Color.x, Color.y, Color.z, Color.w)));
	}
}

static void RenderFieldName(const char* Name, const bool bFirstInLine)
{
	if (!bFirstInLine)
		ImGui::SameLine(0.0f, 16.0f);

	ImGui::AlignTextToFramePadding();
	ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextMuted), "%s", Name);
	ImGui::SameLine(0.0f, 8.0f);
}

// Line of an easing function, from this key at the left to the next key at the right.
static void RenderEasingPicture(const FEEasingFunction Function, const ImVec2 Min, const ImVec2 Size, const ImU32 LineColor, const float LineThickness, const bool bWithLinesOfZeroAndOne)
{
	// Values from 0 to 1 take the middle of the height, the rest is for functions that go outside.
	const float PlaceForOvershoot = Size.y * 0.24f;
	const float SidePadding = 3.0f;
	const ImVec2 Max = ImVec2(Min.x + Size.x, Min.y + Size.y);
	const auto ValueToY = [&](const float Value) { return Max.y - PlaceForOvershoot - Value * (Size.y - PlaceForOvershoot * 2.0f); };

	std::vector<ImVec2> Points;
	for (float X = SidePadding; X <= Size.x - SidePadding; X += 1.0f)
		Points.push_back(ImVec2(Min.x + X, ValueToY(FEEasing::GetEasedFactor(Function, (X - SidePadding) / (Size.x - SidePadding * 2.0f)))));

	// Constant keeps the value of this key, the line goes up only at the next key.
	if (Function == FEEasingFunction::Constant)
		Points.push_back(ImVec2(Points.back().x, ValueToY(1.0f)));

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, Max, FEEditorStyle::Background, 3.0f);
	if (bWithLinesOfZeroAndOne)
	{
		DrawList->AddLine(ImVec2(Min.x + 1.0f, ValueToY(0.0f)), ImVec2(Max.x - 1.0f, ValueToY(0.0f)), FEEditorStyle::CardBorder);
		DrawList->AddLine(ImVec2(Min.x + 1.0f, ValueToY(1.0f)), ImVec2(Max.x - 1.0f, ValueToY(1.0f)), FEEditorStyle::CardBorder);
		DrawList->AddRect(Min, Max, FEEditorStyle::CardBorder, 3.0f);
	}

	DrawList->AddPolyline(Points.data(), static_cast<int>(Points.size()), LineColor, ImDrawFlags_None, LineThickness);
}

static const ImVec2 EasingCellPictureSize = ImVec2(52.0f, 24.0f);
static const float EasingCellPadding = 3.0f;

// Small picture of an easing function that can be clicked, with its name at the right if NameWidth is not 0.
static void RenderEasingCell(const FEEasingFunction Function, FEEasingFunction& SelectedFunction, FEEasingFunction& FunctionUnderMouse, const float NameWidth)
{
	const ImVec2 Min = ImGui::GetCursorScreenPos();
	const ImVec2 CellSize = ImVec2(EasingCellPictureSize.x + EasingCellPadding * 2.0f + NameWidth, EasingCellPictureSize.y + EasingCellPadding * 2.0f);
	ImGui::PushID(static_cast<int>(Function));
	if (ImGui::Selectable("##EasingFunction", Function == SelectedFunction, ImGuiSelectableFlags_None, CellSize))
		SelectedFunction = Function;
	ImGui::PopID();

	if (ImGui::IsItemHovered())
		FunctionUnderMouse = Function;

	RenderEasingPicture(Function, ImVec2(Min.x + EasingCellPadding, Min.y + EasingCellPadding), EasingCellPictureSize, Function == SelectedFunction ? FEEditorStyle::Accent : FEEditorStyle::Text, 1.5f, false);
	if (NameWidth != 0.0f)
		RenderTextAt(ImVec2(Min.x + CellSize.x - NameWidth + 8.0f, Min.y + (CellSize.y - ImGui::GetFontSize()) / 2.0f), FEEditorStyle::Text, FEEasing::GetFunctionName(Function).c_str(), ImGui::GetFontSize());
}

static bool RenderInterpolationList(FEEasingFunction& Interpolation)
{
	const FEEasingFunction PreviousInterpolation = Interpolation;
	RenderFieldName("To next key", false);
	ImGui::SetNextItemWidth(190.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 8.0f));
	if (ImGui::BeginCombo("##Interpolation", FEEasing::GetFunctionName(Interpolation).c_str(), ImGuiComboFlags_HeightLargest))
	{
		const float FamilyNameWidth = 104.0f;
		const float CellSpacing = 4.0f;
		const ImVec2 CellSize = ImVec2(EasingCellPictureSize.x + EasingCellPadding * 2.0f, EasingCellPictureSize.y + EasingCellPadding * 2.0f);
		const ImVec2 BigPictureSize = ImVec2(250.0f, 190.0f);
		// Function under the mouse is shown big, the selected one if the mouse is not over a function.
		FEEasingFunction FunctionOfBigPicture = Interpolation;
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(CellSpacing, CellSpacing));

		// Constant and Linear have their names, the other functions are in a table: a row for each family, columns In, Out and In-out.
		ImGui::BeginGroup();
		RenderEasingCell(FEEasingFunction::Constant, Interpolation, FunctionOfBigPicture, 84.0f);
		ImGui::SameLine();
		RenderEasingCell(FEEasingFunction::Linear, Interpolation, FunctionOfBigPicture, 84.0f);

		ImGui::Dummy(ImVec2(FamilyNameWidth + (CellSize.x + CellSpacing) * 3.0f, AxisFontSize + 5.0f));
		const ImVec2 ColumnNamesMin = ImGui::GetItemRectMin();
		const char* ColumnNames[3] = { "In", "Out", "In-out" };
		for (int i = 0; i < 3; i++)
		{
			const float ColumnX = ColumnNamesMin.x + FamilyNameWidth + CellSpacing + (CellSize.x + CellSpacing) * static_cast<float>(i);
			RenderTextAt(ImVec2(ColumnX + (CellSize.x - GetTextWidth(ColumnNames[i], AxisFontSize)) / 2.0f, ColumnNamesMin.y + 4.0f), FEEditorStyle::TextDisabled, ColumnNames[i], AxisFontSize);
		}

		for (size_t FirstFunctionOfFamily = static_cast<size_t>(FEEasingFunction::SineIn); FirstFunctionOfFamily < FEEasing::GetFunctionCount(); FirstFunctionOfFamily += 3)
		{
			// Name of a family is the name of its functions without the last word.
			std::string FamilyName = FEEasing::GetFunctionName(static_cast<FEEasingFunction>(FirstFunctionOfFamily));
			FamilyName = FamilyName.substr(0, FamilyName.rfind(' '));
			ImGui::Dummy(ImVec2(FamilyNameWidth, CellSize.y));
			RenderTextAt(ImVec2(ImGui::GetItemRectMin().x + 2.0f, ImGui::GetItemRectMin().y + (CellSize.y - ImGui::GetFontSize()) / 2.0f), FEEditorStyle::TextMuted, FamilyName.c_str(), ImGui::GetFontSize());
			for (size_t i = 0; i < 3; i++)
			{
				ImGui::SameLine();
				RenderEasingCell(static_cast<FEEasingFunction>(FirstFunctionOfFamily + i), Interpolation, FunctionOfBigPicture, 0.0f);
			}
		}

		ImGui::EndGroup();

		ImGui::SameLine(0.0f, 12.0f);
		ImGui::BeginGroup();
		ImGui::TextUnformatted(FEEasing::GetFunctionName(FunctionOfBigPicture).c_str());
		ImGui::Dummy(BigPictureSize);
		RenderEasingPicture(FunctionOfBigPicture, ImGui::GetItemRectMin(), BigPictureSize, FEEditorStyle::Text, 2.0f, true);
		ImGui::Dummy(ImVec2(BigPictureSize.x, AxisFontSize));
		RenderTextAt(ImGui::GetItemRectMin(), FEEditorStyle::TextDisabled, "this key", AxisFontSize);
		RenderTextAt(ImVec2(ImGui::GetItemRectMax().x - GetTextWidth("next key", AxisFontSize), ImGui::GetItemRectMin().y), FEEditorStyle::TextDisabled, "next key", AxisFontSize);
		ImGui::EndGroup();

		ImGui::PopStyleVar();
		ImGui::EndCombo();
	}

	ImGui::PopStyleVar();
	return Interpolation != PreviousInterpolation;
}

static bool RenderNoKeyIsSelected(const size_t KeyCount, const int SelectedKeyIndex)
{
	if (SelectedKeyIndex >= 0 && SelectedKeyIndex < static_cast<int>(KeyCount))
		return false;

	ImGui::AlignTextToFramePadding();
	ImGui::TextColored(FEEditorStyle::ToVec4(FEEditorStyle::TextDisabled), "Click a key to edit it");
	return true;
}

// Key gets a new index when a change of its time moves it past another key.
static bool RenderCurveKeyFields(FECurve& Curve, int& KeyIndex, const char* ValueName, const float HighestValue)
{
	if (RenderNoKeyIsSelected(Curve.GetKeyCount(), KeyIndex))
		return false;

	FECurveKey Key = Curve.GetKey(KeyIndex);
	RenderFieldName("Time", true);
	ImGui::SetNextItemWidth(70.0f);
	bool bChanged = ImGui::DragFloat("##Time", &Key.Time, 0.005f, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);

	RenderFieldName(ValueName, false);
	ImGui::SetNextItemWidth(70.0f);
	bChanged |= ImGui::DragFloat("##Value", &Key.Value, 0.005f, 0.0f, HighestValue, "%.2f", ImGuiSliderFlags_AlwaysClamp);
	bChanged |= RenderInterpolationList(Key.InterpolationToNextKey);

	if (bChanged)
		KeyIndex = static_cast<int>(Curve.SetKey(KeyIndex, Key));

	return bChanged;
}

// Top of the value axis: at least 1, and with some place above the highest key, so it can be dragged higher.
static float GetValueRange(const FECurve& Curve)
{
	float HighestValue = 0.0f;
	for (size_t i = 0; i < Curve.GetKeyCount(); i++)
		HighestValue = std::max(HighestValue, Curve.GetKey(i).Value);

	return std::max(1.0f, ceilf(HighestValue * 1.25f * 2.0f) / 2.0f);
}

void CurveEditorWidget::RenderPreview(const FECurve& Curve, const ImVec2 Min, const ImVec2 Size)
{
	const ImVec2 Max = ImVec2(Min.x + Size.x, Min.y + Size.y);
	const float VerticalPadding = 5.0f;
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, Max, FEEditorStyle::Background, 3.0f);
	DrawList->PushClipRect(Min, Max, true);
	// Line is made for a wider area, so the times 0 and 1 are at the edges of the preview.
	RenderCurveLine(GetCurveLinePoints(Curve, ImVec2(Min.x - TimeAxisPadding, Min.y), ImVec2(Size.x + TimeAxisPadding * 2.0f, Size.y), GetValueRange(Curve), VerticalPadding), Max.y - VerticalPadding, 1.5f);
	DrawList->PopClipRect();
}

bool CurveEditorWidget::Render(const char* ID, FECurve& Curve, const float Width, const float Height, const char* TimeStartName, const char* TimeEndName, const char* ValueLineFormat, const float ResultMultiplier)
{
	const ImVec2 Min = ImGui::GetCursorScreenPos();
	const ImVec2 Max = ImVec2(Min.x + Width, Min.y + Height);
	const float VerticalPadding = 10.0f;
	// Range does not change while a key is dragged, else the key would not stay under the mouse.
	const float ValueRange = DraggedKeyIndex != -1 ? ValueRangeWhileDragging : GetValueRange(Curve);
	const auto ValueToY = [&](const float Value) { return floorf(Max.y - VerticalPadding - Value / ValueRange * (Height - VerticalPadding * 2.0f)) + 0.5f; };
	const auto YToValue = [&](const float Y) { return std::clamp((Max.y - VerticalPadding - Y) / (Height - VerticalPadding * 2.0f), 0.0f, 1.0f) * ValueRange; };
	bool bChanged = false;

	ImGui::InvisibleButton(ID, ImVec2(Width, Height));
	const bool bHovered = ImGui::IsItemHovered();
	const ImVec2 Mouse = ImGui::GetIO().MousePos;

	int KeyUnderMouse = -1;
	for (int i = 0; bHovered && i < static_cast<int>(Curve.GetKeyCount()); i++)
	{
		const FECurveKey Key = Curve.GetKey(i);
		if (fabsf(Mouse.x - TimeToX(Key.Time, Min.x, Width)) <= DistanceToGrabKey && fabsf(Mouse.y - ValueToY(Key.Value)) <= DistanceToGrabKey)
			KeyUnderMouse = i;
	}

	if (KeyUnderMouse != -1 && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
	{
		SelectedKeyIndex = KeyUnderMouse;
		DraggedKeyIndex = KeyUnderMouse;
		ValueRangeWhileDragging = ValueRange;
	}

	if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
		DraggedKeyIndex = -1;

	if (DraggedKeyIndex != -1 && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 1.0f))
	{
		FECurveKey Key = Curve.GetKey(DraggedKeyIndex);
		Key.Time = XToTime(Mouse.x, Min.x, Width);
		Key.Value = YToValue(Mouse.y);
		DraggedKeyIndex = static_cast<int>(Curve.SetKey(DraggedKeyIndex, Key));
		SelectedKeyIndex = DraggedKeyIndex;
		bChanged = true;
	}

	if (bHovered && KeyUnderMouse == -1 && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
	{
		FECurveKey NewKey;
		NewKey.Time = XToTime(Mouse.x, Min.x, Width);
		NewKey.Value = YToValue(Mouse.y);
		SelectedKeyIndex = static_cast<int>(Curve.AddKey(NewKey));
		bChanged = true;
	}

	// A curve without keys has no value, so the last key stays.
	if (KeyUnderMouse != -1 && Curve.GetKeyCount() > 1 && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
	{
		Curve.RemoveKey(KeyUnderMouse);
		SelectedKeyIndex = -1;
		DraggedKeyIndex = -1;
		bChanged = true;
	}

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddRectFilled(Min, Max, FEEditorStyle::Background, 3.0f);
	for (const float Time : { 0.25f, 0.5f, 0.75f })
		DrawList->AddLine(ImVec2(TimeToX(Time, Min.x, Width), Min.y + 1.0f), ImVec2(TimeToX(Time, Min.x, Width), Max.y - 1.0f), FEEditorStyle::Card);

	// Lines of the values 0 and 1, and of the top of the range.
	std::vector<float> ValuesWithLines = { 0.0f, 1.0f };
	if (ValueRange != 1.0f)
		ValuesWithLines.push_back(ValueRange);

	for (const float Value : ValuesWithLines)
	{
		char ValueText[32] = {};
		sprintf_s(ValueText, Value == 0.0f ? "%g" : ValueLineFormat, Value, Value * ResultMultiplier);
		// Text of the top line is under it, there is no place above.
		const float TextY = Value == ValueRange ? ValueToY(Value) + 1.0f : ValueToY(Value) - AxisFontSize - 1.0f;
		DrawList->AddLine(ImVec2(Min.x + 1.0f, ValueToY(Value)), ImVec2(Max.x - 1.0f, ValueToY(Value)), Value == 1.0f ? FEEditorStyle::TextDisabled : FEEditorStyle::CardBorder);
		RenderTextAt(ImVec2(Max.x - 6.0f - GetTextWidth(ValueText, AxisFontSize), TextY), FEEditorStyle::TextDisabled, ValueText, AxisFontSize);
	}

	DrawList->PushClipRect(Min, Max, true);
	RenderCurveLine(GetCurveLinePoints(Curve, Min, ImVec2(Width, Height), ValueRange, VerticalPadding), ValueToY(0.0f), 2.0f);
	DrawList->PopClipRect();
	DrawList->AddRect(Min, Max, FEEditorStyle::CardBorder, 3.0f);

	for (int i = 0; i < static_cast<int>(Curve.GetKeyCount()); i++)
	{
		const FECurveKey Key = Curve.GetKey(i);
		const ImVec2 Center = ImVec2(TimeToX(Key.Time, Min.x, Width), ValueToY(Key.Value));
		const bool bSelected = i == SelectedKeyIndex;
		DrawList->AddCircleFilled(Center, bSelected ? 6.5f : 5.0f, bSelected ? FEEditorStyle::Accent : FEEditorStyle::Panel);
		DrawList->AddCircle(Center, bSelected ? 6.5f : 5.0f, FEEditorStyle::Text, 0, 1.5f);
	}

	RenderTimeAxisNames(ImVec2(Min.x, Max.y + 4.0f), Width, TimeStartName, TimeEndName);
	return bChanged;
}

bool CurveEditorWidget::RenderSelectedKeyFields(FECurve& Curve, const char* ValueName)
{
	if (SelectedKeyIndex >= static_cast<int>(Curve.GetKeyCount()))
		SelectedKeyIndex = -1;

	ImGui::PushID(this);
	const bool bChanged = RenderCurveKeyFields(Curve, SelectedKeyIndex, ValueName, 1000.0f);
	ImGui::PopID();
	return bChanged;
}

int CurveEditorWidget::GetSelectedKeyIndex() const
{
	return SelectedKeyIndex;
}

void GradientEditorWidget::RenderPreview(const FEGradient& Gradient, const ImVec2 Min, const ImVec2 Size, const glm::vec4 ColorMultiplier, const glm::vec4 SecondColorMultiplier)
{
	const ImVec2 Max = ImVec2(Min.x + Size.x, Min.y + Size.y);
	RenderGradientBar(Gradient, Min, Max, Min.x, Max.x, ColorMultiplier);
	if (SecondColorMultiplier != ColorMultiplier)
		RenderGradientBar(Gradient, ImVec2(Min.x, floorf((Min.y + Max.y) / 2.0f)), Max, Min.x, Max.x, SecondColorMultiplier);
}

// Mark of a color key under the bar, its tip touches the bar.
static void RenderColorKeyMark(const float X, const float TipY, const glm::vec3 Color, const bool bSelected)
{
	const float HalfWidth = bSelected ? 7.0f : 6.0f;
	const ImVec2 Points[5] = { ImVec2(X, TipY), ImVec2(X + HalfWidth, TipY + 6.0f), ImVec2(X + HalfWidth, TipY + 16.0f), ImVec2(X - HalfWidth, TipY + 16.0f), ImVec2(X - HalfWidth, TipY + 6.0f) };
	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	DrawList->AddConvexPolyFilled(Points, 5, ImGui::ColorConvertFloat4ToU32(ImVec4(Color.x, Color.y, Color.z, 1.0f)));
	DrawList->AddPolyline(Points, 5, bSelected ? FEEditorStyle::Accent : DarkOutlineColor, ImDrawFlags_Closed, bSelected ? 2.5f : 1.5f);
	// A dark color would not be seen on the dark background without it.
	if (!bSelected)
		DrawList->AddLine(ImVec2(X - HalfWidth + 2.0f, TipY + 17.5f), ImVec2(X + HalfWidth - 2.0f, TipY + 17.5f), FEEditorStyle::TextDisabled);
}

bool GradientEditorWidget::Render(const char* ID, FEGradient& Gradient, const float Width, const char* TimeStartName, const char* TimeEndName, const glm::vec4* ResultMultiplier, const glm::vec4* SecondResultMultiplier)
{
	// Names of the rows are at the left: alpha is the line over the bar, colors are the marks under it.
	const float RowNamesWidth = 62.0f;
	const float RowNameFontSize = 15.0f;
	const float BarHeight = 84.0f;
	const float ColorKeyMarksHeight = 19.0f;
	const float ResultRowHeight = 20.0f;
	const float AlphaLinePadding = 9.0f;

	const ImVec2 Min = ImGui::GetCursorScreenPos();
	const float BarWidth = Width - RowNamesWidth;
	const ImVec2 BarMin = ImVec2(Min.x + RowNamesWidth, Min.y);
	const ImVec2 BarMax = ImVec2(Min.x + Width, Min.y + BarHeight);
	const auto AlphaToY = [&](const float Alpha) { return BarMax.y - AlphaLinePadding - Alpha * (BarHeight - AlphaLinePadding * 2.0f); };
	const auto YToAlpha = [&](const float Y) { return std::clamp((BarMax.y - AlphaLinePadding - Y) / (BarHeight - AlphaLinePadding * 2.0f), 0.0f, 1.0f); };
	FECurve& AlphaCurve = Gradient.GetAlphaCurve();
	bool bChanged = false;

	ImGui::InvisibleButton(ID, ImVec2(Width, BarHeight + ColorKeyMarksHeight));
	const bool bHovered = ImGui::IsItemHovered();
	const ImVec2 Mouse = ImGui::GetIO().MousePos;
	const bool bMouseIsUnderBar = Mouse.y > BarMax.y;

	int ColorKeyUnderMouse = -1;
	for (int i = 0; bHovered && bMouseIsUnderBar && i < static_cast<int>(Gradient.GetColorKeyCount()); i++)
	{
		if (fabsf(Mouse.x - TimeToX(Gradient.GetColorKey(i).Time, BarMin.x, BarWidth)) <= DistanceToGrabKey)
			ColorKeyUnderMouse = i;
	}

	int AlphaKeyUnderMouse = -1;
	for (int i = 0; bHovered && !bMouseIsUnderBar && i < static_cast<int>(AlphaCurve.GetKeyCount()); i++)
	{
		const FECurveKey Key = AlphaCurve.GetKey(i);
		if (fabsf(Mouse.x - TimeToX(Key.Time, BarMin.x, BarWidth)) <= DistanceToGrabKey && fabsf(Mouse.y - AlphaToY(Key.Value)) <= DistanceToGrabKey)
			AlphaKeyUnderMouse = i;
	}

	// Only one key is selected, a color key or an alpha key.
	if ((ColorKeyUnderMouse != -1 || AlphaKeyUnderMouse != -1) && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
	{
		SelectedColorKeyIndex = ColorKeyUnderMouse;
		DraggedColorKeyIndex = ColorKeyUnderMouse;
		SelectedAlphaKeyIndex = AlphaKeyUnderMouse;
		DraggedAlphaKeyIndex = AlphaKeyUnderMouse;
	}

	if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
	{
		DraggedColorKeyIndex = -1;
		DraggedAlphaKeyIndex = -1;
	}

	if (DraggedColorKeyIndex != -1 && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 1.0f))
	{
		FEGradientColorKey Key = Gradient.GetColorKey(DraggedColorKeyIndex);
		Key.Time = XToTime(Mouse.x, BarMin.x, BarWidth);
		DraggedColorKeyIndex = static_cast<int>(Gradient.SetColorKey(DraggedColorKeyIndex, Key));
		SelectedColorKeyIndex = DraggedColorKeyIndex;
		bChanged = true;
	}

	if (DraggedAlphaKeyIndex != -1 && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 1.0f))
	{
		FECurveKey Key = AlphaCurve.GetKey(DraggedAlphaKeyIndex);
		Key.Time = XToTime(Mouse.x, BarMin.x, BarWidth);
		Key.Value = YToAlpha(Mouse.y);
		DraggedAlphaKeyIndex = static_cast<int>(AlphaCurve.SetKey(DraggedAlphaKeyIndex, Key));
		SelectedAlphaKeyIndex = DraggedAlphaKeyIndex;
		bChanged = true;
	}

	if (bHovered && Mouse.x >= BarMin.x && ColorKeyUnderMouse == -1 && AlphaKeyUnderMouse == -1 && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
	{
		const float Time = XToTime(Mouse.x, BarMin.x, BarWidth);
		if (bMouseIsUnderBar)
		{
			FEGradientColorKey NewKey;
			NewKey.Time = Time;
			NewKey.Color = glm::vec3(Gradient.GetColor(Time));
			SelectedColorKeyIndex = static_cast<int>(Gradient.AddColorKey(NewKey));
			SelectedAlphaKeyIndex = -1;
		}
		else
		{
			FECurveKey NewKey;
			NewKey.Time = Time;
			NewKey.Value = YToAlpha(Mouse.y);
			SelectedAlphaKeyIndex = static_cast<int>(AlphaCurve.AddKey(NewKey));
			SelectedColorKeyIndex = -1;
		}

		bChanged = true;
	}

	// A gradient without color keys is black and a curve without keys has no value, so the last key of each stays.
	if (ImGui::IsMouseClicked(ImGuiMouseButton_Right))
	{
		if (ColorKeyUnderMouse != -1 && Gradient.GetColorKeyCount() > 1)
		{
			Gradient.RemoveColorKey(ColorKeyUnderMouse);
			SelectedColorKeyIndex = -1;
			bChanged = true;
		}
		else if (AlphaKeyUnderMouse != -1 && AlphaCurve.GetKeyCount() > 1)
		{
			AlphaCurve.RemoveKey(AlphaKeyUnderMouse);
			SelectedAlphaKeyIndex = -1;
			bChanged = true;
		}
	}

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	RenderGradientBar(Gradient, BarMin, BarMax, TimeToX(0.0f, BarMin.x, BarWidth), TimeToX(1.0f, BarMin.x, BarWidth));
	DrawList->AddRect(BarMin, BarMax, FEEditorStyle::CardBorder);

	const std::vector<ImVec2> AlphaLinePoints = GetCurveLinePoints(AlphaCurve, BarMin, ImVec2(BarWidth, BarHeight), 1.0f, AlphaLinePadding);
	DrawList->AddPolyline(AlphaLinePoints.data(), static_cast<int>(AlphaLinePoints.size()), DarkOutlineColor, ImDrawFlags_None, 4.0f);
	DrawList->AddPolyline(AlphaLinePoints.data(), static_cast<int>(AlphaLinePoints.size()), FEEditorStyle::Text, ImDrawFlags_None, 2.0f);
	for (int i = 0; i < static_cast<int>(AlphaCurve.GetKeyCount()); i++)
	{
		const FECurveKey Key = AlphaCurve.GetKey(i);
		const ImVec2 Center = ImVec2(TimeToX(Key.Time, BarMin.x, BarWidth), AlphaToY(Key.Value));
		const bool bSelected = i == SelectedAlphaKeyIndex;
		DrawList->AddCircleFilled(Center, bSelected ? 6.5f : 5.5f, bSelected ? FEEditorStyle::Accent : FEEditorStyle::Text);
		DrawList->AddCircle(Center, bSelected ? 6.5f : 5.5f, DarkOutlineColor, 0, 1.5f);
	}

	for (int i = 0; i < static_cast<int>(Gradient.GetColorKeyCount()); i++)
	{
		const FEGradientColorKey Key = Gradient.GetColorKey(i);
		RenderColorKeyMark(TimeToX(Key.Time, BarMin.x, BarWidth), BarMax.y + 1.0f, Key.Color, i == SelectedColorKeyIndex);
	}

	RenderTextAt(ImVec2(Min.x, (BarMin.y + BarMax.y - RowNameFontSize) / 2.0f), FEEditorStyle::TextMuted, "Alpha", RowNameFontSize);
	RenderTextAt(ImVec2(BarMin.x - 8.0f - GetTextWidth("1", AxisFontSize), AlphaToY(1.0f) - AxisFontSize / 2.0f), FEEditorStyle::TextDisabled, "1", AxisFontSize);
	RenderTextAt(ImVec2(BarMin.x - 8.0f - GetTextWidth("0", AxisFontSize), AlphaToY(0.0f) - AxisFontSize / 2.0f), FEEditorStyle::TextDisabled, "0", AxisFontSize);
	RenderTextAt(ImVec2(Min.x, BarMax.y + 3.0f), FEEditorStyle::TextMuted, "Color", RowNameFontSize);

	float TimeAxisNamesY = BarMax.y + ColorKeyMarksHeight + 4.0f;
	if (ResultMultiplier != nullptr)
	{
		ImGui::Dummy(ImVec2(Width, ResultRowHeight));
		const ImVec2 ResultMin = ImVec2(BarMin.x, ImGui::GetItemRectMin().y);
		const ImVec2 ResultMax = ImGui::GetItemRectMax();
		RenderGradientBar(Gradient, ResultMin, ResultMax, TimeToX(0.0f, BarMin.x, BarWidth), TimeToX(1.0f, BarMin.x, BarWidth), *ResultMultiplier);
		if (SecondResultMultiplier != nullptr && *SecondResultMultiplier != *ResultMultiplier)
			RenderGradientBar(Gradient, ImVec2(ResultMin.x, floorf((ResultMin.y + ResultMax.y) / 2.0f)), ResultMax, TimeToX(0.0f, BarMin.x, BarWidth), TimeToX(1.0f, BarMin.x, BarWidth), *SecondResultMultiplier);
		DrawList->AddRect(ResultMin, ResultMax, FEEditorStyle::CardBorder);
		RenderTextAt(ImVec2(Min.x, (ResultMin.y + ResultMax.y - RowNameFontSize) / 2.0f), FEEditorStyle::TextMuted, "Result", RowNameFontSize);
		TimeAxisNamesY = ResultMax.y + 4.0f;
	}

	RenderTimeAxisNames(ImVec2(BarMin.x, TimeAxisNamesY), BarWidth, TimeStartName, TimeEndName);
	return bChanged;
}

bool GradientEditorWidget::RenderSelectedKeyFields(FEGradient& Gradient)
{
	bool bChanged = false;
	ImGui::PushID(this);
	if (SelectedAlphaKeyIndex >= 0)
	{
		bChanged = RenderCurveKeyFields(Gradient.GetAlphaCurve(), SelectedAlphaKeyIndex, "Alpha", 1.0f);
	}
	else if (!RenderNoKeyIsSelected(Gradient.GetColorKeyCount(), SelectedColorKeyIndex))
	{
		FEGradientColorKey Key = Gradient.GetColorKey(SelectedColorKeyIndex);
		RenderFieldName("Time", true);
		ImGui::SetNextItemWidth(70.0f);
		bChanged = ImGui::DragFloat("##Time", &Key.Time, 0.005f, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);

		RenderFieldName("Color", false);
		ImGui::SetNextItemWidth(130.0f);
		if (ImGui::ColorEdit3("##Color", &Key.Color.x, ImGuiColorEditFlags_DisplayHex | ImGuiColorEditFlags_HDR | ImGuiColorEditFlags_Float))
		{
			Key.Color = glm::max(Key.Color, glm::vec3(0.0f));
			bChanged = true;
		}

		bChanged |= RenderInterpolationList(Key.InterpolationToNextKey);

		if (bChanged)
			SelectedColorKeyIndex = static_cast<int>(Gradient.SetColorKey(SelectedColorKeyIndex, Key));
	}

	ImGui::PopID();
	return bChanged;
}