#pragma once

#include "SelectPopups.h"
#pragma warning (disable: 4724)

class ShaderEditorWindow : public FEImGuiWindow
{
	SINGLETON_PRIVATE_PART(ShaderEditorWindow)

	// Order of the tabs.
	enum ShaderStageIndex
	{
		VertexStage,
		TessControlStage,
		TessEvalStage,
		GeometryStage,
		FragmentStage,
		ComputeStage,
		StageCount
	};

	struct ShaderStage
	{
		std::string Name;
		TextEditor Editor;
		bool bUsed = false;
	};

	struct ShaderProblem
	{
		// -1 when the problem does not belong to one stage.
		int StageIndex = -1;
		// 0 when the line is not known.
		int Line = 0;
		std::string Text;
	};

	enum class CompileResult
	{
		None,
		Compiled,
		Failed
	};

	FEShader* ShaderToEdit = nullptr;
	ShaderStage Stages[StageCount];
	int CurrentStage = VertexStage;
	int StageToSelect = -1;
	int LineToShow = -1;

	std::vector<ShaderProblem> Problems;
	CompileResult LastCompileResult = CompileResult::None;

	int SelectedDebugUse = 0;
	bool bLiveDebugValues = true;
	std::vector<std::vector<float>> FrozenDebugValues;

	static const char* GetStageText(FEShader* Shader, int StageIndex);
	FEShader* CreateShader(const std::string& Name, int OnlyEditedStage, bool bTestCompilation);

	void Compile();
	void AddProblems(const std::string& CompilerLog, int StageIndex);
	int GetProblemCount(int StageIndex) const;
	std::string GetProblemPlace(const ShaderProblem& Problem) const;
	void GoToProblem(const ShaderProblem& Problem);

	void RenderMenuBar();
	void RenderStageTabs();
	float GetProblemTextOffset() const;
	float GetProblemsHeight(float Width) const;
	void RenderProblems(float Height);

	const std::vector<std::vector<float>>& GetDebugValues() const;
	int GetDebugValueCount(int Use) const;
	std::string GetDebugUseLabel(int Use) const;
	int GetDebugRowCount() const;
	float GetDebugTableHeight() const;
	float GetDebugValuesHeight() const;
	void RenderDebugValues(float Height);

	void RenderStatusLine();

	void ReplaceShader(FEShader* OldShader, FEShader* NewShader);
public:
	SINGLETON_PUBLIC_PART(ShaderEditorWindow)

	void Show(FEShader* Shader);

	void Render() override;
};