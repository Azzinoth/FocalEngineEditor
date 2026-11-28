#pragma once

#include "EditPopups.h"
#pragma warning (disable: 4724)

class ShaderDebugWindow : public FEImGuiWindow
{
	SINGLETON_PRIVATE_PART(ShaderDebugWindow)

	TextEditor Editor;
	ImGuiButton* CloseButton = nullptr;
	ImGuiButton* UpdateButton = nullptr;
	FEShader* ShaderToWorkWith = nullptr;
	bool bUpdateNeeded = true;
	std::string SelectedDebugData;
	std::vector<std::string> OccurrenceList;
	std::vector<std::vector<float>>* Data = nullptr;
	std::vector<std::vector<float>> DataDump;
public:
	SINGLETON_PUBLIC_PART(ShaderDebugWindow)

	void Show(FEShader* Shader, std::string Caption);
	void Render() override;
};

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
	void RenderStatusLine();

	void ReplaceShader(FEShader* OldShader, FEShader* NewShader);
public:
	SINGLETON_PUBLIC_PART(ShaderEditorWindow)

	void Show(FEShader* Shader);

	void Render() override;
};