#pragma once

#include "../SubSystems/FocalEngine/FEngine.h"

class CurveEditorWidget
{
	int SelectedKeyIndex = -1;
	int DraggedKeyIndex = -1;
	float ValueRangeWhileDragging = 1.0f;
public:
	// Names are for the ends of the time axis. Returns true if the curve was changed.
	// ValueLineFormat gets a value and that value multiplied by ResultMultiplier, like "%g = %.2f m".
	bool Render(const char* ID, FECurve& Curve, float Width, float Height, const char* TimeStartName, const char* TimeEndName, const char* ValueLineFormat = "%g", float ResultMultiplier = 1.0f);
	// Fields of the selected key in one line. Returns true if the curve was changed.
	bool RenderSelectedKeyFields(FECurve& Curve, const char* ValueName);
	int GetSelectedKeyIndex() const;

	static void RenderPreview(const FECurve& Curve, ImVec2 Min, ImVec2 Size);
};

class GradientEditorWidget
{
	int SelectedColorKeyIndex = -1;
	int SelectedAlphaKeyIndex = -1;
	int DraggedColorKeyIndex = -1;
	int DraggedAlphaKeyIndex = -1;
public:
	// Names are for the ends of the time axis. Returns true if the gradient was changed.
	// With ResultMultiplier a row under the color keys shows the gradient multiplied by it.
	bool Render(const char* ID, FEGradient& Gradient, float Width, const char* TimeStartName, const char* TimeEndName, const glm::vec4* ResultMultiplier = nullptr, const glm::vec4* SecondResultMultiplier = nullptr);
	// Fields of the selected key in one line. Returns true if the gradient was changed.
	bool RenderSelectedKeyFields(FEGradient& Gradient);

	// With two different multipliers the lower half is the gradient with the second one.
	static void RenderPreview(const FEGradient& Gradient, ImVec2 Min, ImVec2 Size, glm::vec4 ColorMultiplier, glm::vec4 SecondColorMultiplier);
};