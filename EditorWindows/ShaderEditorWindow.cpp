#include "ShaderEditorWindow.h"
#include "../FEEditor.h"

static ImU32 WithAlpha(const ImU32 Color, const int Alpha)
{
	return (Color & ~IM_COL32_A_MASK) | (static_cast<ImU32>(Alpha) << IM_COL32_A_SHIFT);
}

static const TextEditor::Palette& GetCodePalette()
{
	static const TextEditor::Palette Palette = []()
	{
		TextEditor::Palette Result = {};
		auto Set = [&Result](const TextEditor::PaletteIndex Index, const ImU32 Color)
		{
			Result[static_cast<size_t>(Index)] = Color;
		};

		Set(TextEditor::PaletteIndex::Default, FEEditorStyle::Text);
		Set(TextEditor::PaletteIndex::Keyword, FEEditorStyle::CodeKeyword);
		Set(TextEditor::PaletteIndex::Number, FEEditorStyle::CodeNumber);
		Set(TextEditor::PaletteIndex::String, FEEditorStyle::CodeString);
		Set(TextEditor::PaletteIndex::CharLiteral, FEEditorStyle::CodeString);
		Set(TextEditor::PaletteIndex::Punctuation, FEEditorStyle::TextMuted);
		Set(TextEditor::PaletteIndex::Preprocessor, FEEditorStyle::CodeMacro);
		Set(TextEditor::PaletteIndex::Identifier, FEEditorStyle::Text);
		Set(TextEditor::PaletteIndex::KnownIdentifier, FEEditorStyle::CodeFunction);
		Set(TextEditor::PaletteIndex::PreprocIdentifier, FEEditorStyle::CodeMacro);
		Set(TextEditor::PaletteIndex::Comment, FEEditorStyle::CodeComment);
		Set(TextEditor::PaletteIndex::MultiLineComment, FEEditorStyle::CodeComment);
		Set(TextEditor::PaletteIndex::Background, FEEditorStyle::Background);
		Set(TextEditor::PaletteIndex::Cursor, FEEditorStyle::Text);
		Set(TextEditor::PaletteIndex::Selection, WithAlpha(FEEditorStyle::AccentMuted, 150));
		Set(TextEditor::PaletteIndex::ErrorMarker, WithAlpha(FEEditorStyle::DangerButton, 110));
		Set(TextEditor::PaletteIndex::Breakpoint, WithAlpha(FEEditorStyle::Accent, 60));
		Set(TextEditor::PaletteIndex::LineNumber, FEEditorStyle::TextDisabled);
		Set(TextEditor::PaletteIndex::CurrentLineFill, WithAlpha(FEEditorStyle::Text, 14));
		Set(TextEditor::PaletteIndex::CurrentLineFillInactive, WithAlpha(FEEditorStyle::Text, 8));
		Set(TextEditor::PaletteIndex::CurrentLineEdge, FEEditorStyle::CardBorder);
		return Result;
	}();

	return Palette;
}

// The GLSL definition of the text editor has only the keywords of C. Words of GLSL and macros of the engine are added here.
static const TextEditor::LanguageDefinition& GetShaderLanguage()
{
	static const TextEditor::LanguageDefinition Language = []()
	{
		TextEditor::LanguageDefinition Result = TextEditor::LanguageDefinition::GLSL();
		for (const char* Word : { "uniform", "in", "out", "inout", "layout", "location", "binding", "buffer", "flat", "smooth", "discard", "true", "false", "bool", "uint",
			"vec2", "vec3", "vec4", "ivec2", "ivec3", "ivec4", "uvec2", "uvec3", "uvec4", "bvec2", "bvec3", "bvec4", "mat2", "mat3", "mat4",
			"sampler2D", "sampler3D", "samplerCube", "sampler2DArray", "sampler2DShadow", "precision", "highp", "mediump", "lowp" })
			Result.mKeywords.insert(Word);

		for (const char* Word : { "texture", "textureLod", "texelFetch", "textureSize", "normalize", "dot", "cross", "mix", "clamp", "min", "max", "pow", "exp", "log", "sqrt", "inversesqrt",
			"abs", "floor", "ceil", "fract", "mod", "sin", "cos", "tan", "length", "distance", "reflect", "refract", "smoothstep", "step", "transpose", "inverse",
			"gl_Position", "gl_FragCoord", "gl_FragDepth", "gl_VertexID", "gl_InstanceID" })
		{
			TextEditor::Identifier Info;
			Info.mDeclaration = "Built into GLSL";
			Result.mIdentifiers[Word] = Info;
		}

		Result.mTokenRegexStrings.insert(Result.mTokenRegexStrings.begin(), std::make_pair<std::string, TextEditor::PaletteIndex>("@[a-zA-Z_0-9]+@", TextEditor::PaletteIndex::PreprocIdentifier));
		return Result;
	}();

	return Language;
}

// Text of a compiler or linker log without zero characters and without empty space at its end.
static std::string GetCleanLog(std::string Log)
{
	Log.erase(std::remove(Log.begin(), Log.end(), '\0'), Log.end());
	while (!Log.empty() && (Log.back() == '\n' || Log.back() == '\r' || Log.back() == ' '))
		Log.pop_back();

	return Log;
}

ShaderEditorWindow::ShaderEditorWindow()
{
	Flags = ImGuiWindowFlags_MenuBar;
	Size = ImVec2(1180.0f, 800.0f);
	bHaveCloseButton = true;

	const char* Names[StageCount] = { "Vertex", "Tess. control", "Tess. evaluation", "Geometry", "Fragment", "Compute" };
	for (int i = 0; i < StageCount; i++)
	{
		Stages[i].Name = Names[i];
		Stages[i].Editor.SetShowWhitespaces(false);
		Stages[i].Editor.SetImGuiChildIgnored(true);
		Stages[i].Editor.SetLanguageDefinition(GetShaderLanguage());
		Stages[i].Editor.SetPalette(GetCodePalette());
	}
}

ShaderEditorWindow::~ShaderEditorWindow()
{
}

const char* ShaderEditorWindow::GetStageText(FEShader* Shader, const int StageIndex)
{
	switch (StageIndex)
	{
		case VertexStage:
			return Shader->GetVertexShaderText();
		case TessControlStage:
			return Shader->GetTessControlShaderText();
		case TessEvalStage:
			return Shader->GetTessEvalShaderText();
		case GeometryStage:
			return Shader->GetGeometryShaderText();
		case FragmentStage:
			return Shader->GetFragmentShaderText();
		case ComputeStage:
			return Shader->GetComputeShaderText();
	}

	return nullptr;
}

void ShaderEditorWindow::Show(FEShader* Shader)
{
	ShaderToEdit = Shader;
	std::string TemporaryCaption = "Edit shader: ";
	TemporaryCaption += ShaderToEdit->GetName();
	strcpy_s(Caption, TemporaryCaption.size() + 1, TemporaryCaption.c_str());

	FEImGuiWindow::Show();

	Problems.clear();
	LastCompileResult = CompileResult::None;
	LineToShow = -1;
	SelectedDebugUse = 0;
	bLiveDebugValues = true;
	CurrentStage = -1;
	for (int i = 0; i < StageCount; i++)
	{
		const char* Text = GetStageText(ShaderToEdit, i);
		Stages[i].bUsed = Text != nullptr;
		Stages[i].Editor.SetText(Stages[i].bUsed ? Text : "");
		Stages[i].Editor.SetErrorMarkers(TextEditor::ErrorMarkers());
		if (Stages[i].bUsed && CurrentStage == -1)
			CurrentStage = i;
	}

	if (CurrentStage == -1)
		CurrentStage = VertexStage;

	StageToSelect = CurrentStage;
}

// With OnlyEditedStage other stages are taken from the shader in use, -1 takes every stage from the editors.
FEShader* ShaderEditorWindow::CreateShader(const std::string& Name, const int OnlyEditedStage, const bool bTestCompilation)
{
	std::string Texts[StageCount];
	const char* Pointers[StageCount] = {};
	for (int i = 0; i < StageCount; i++)
	{
		if (!Stages[i].bUsed)
			continue;

		if (OnlyEditedStage == -1 || OnlyEditedStage == i)
		{
			// GetText adds a new line after the last line, with it the shader would grow by one line with each compile.
			Texts[i] = Stages[i].Editor.GetText();
			if (!Texts[i].empty() && Texts[i].back() == '\n')
				Texts[i].pop_back();
		}
		else
		{
			Texts[i] = GetStageText(ShaderToEdit, i);
		}

		Pointers[i] = Texts[i].c_str();
	}

	return new FEShader(Name, Pointers[VertexStage], Pointers[FragmentStage], Pointers[TessControlStage], Pointers[TessEvalStage], Pointers[GeometryStage], Pointers[ComputeStage], bTestCompilation);
}

void ShaderEditorWindow::Compile()
{
	Problems.clear();
	for (int i = 0; i < StageCount; i++)
		Stages[i].Editor.SetErrorMarkers(TextEditor::ErrorMarkers());

	FEShader* TestShader = CreateShader("dummyShader", -1, true);
	const bool bCompiled = TestShader->GetCompilationErrors().empty();
	const std::string LinkErrors = GetCleanLog(TestShader->GetLinkErrors());
	delete TestShader;

	if (bCompiled && LinkErrors.empty())
	{
		FEShader* ReCompiledShader = CreateShader(ShaderToEdit->GetName(), -1, false);

		// TODO: Verify if this is needed.
		ReCompiledShader->AddUniformsFromShader(ShaderToEdit);

		RESOURCE_MANAGER.ReplaceShader(ShaderToEdit->GetID(), ReCompiledShader);
		LastCompileResult = CompileResult::Compiled;

		// Values kept with Live off are from the shader before this compile.
		SelectedDebugUse = 0;
		bLiveDebugValues = true;
		return;
	}

	LastCompileResult = CompileResult::Failed;
	if (bCompiled)
	{
		ShaderProblem LinkProblem;
		LinkProblem.Text = LinkErrors;
		Problems.push_back(LinkProblem);
		return;
	}

	// The engine keeps one log for all stages, so each stage is compiled once more with the other stages of the shader in use.
	for (int i = 0; i < StageCount; i++)
	{
		if (!Stages[i].bUsed)
			continue;

		FEShader* StageTestShader = CreateShader("dummyShader", i, true);
		AddProblems(StageTestShader->GetCompilationErrors(), i);
		delete StageTestShader;
	}

	for (int i = 0; i < StageCount; i++)
	{
		TextEditor::ErrorMarkers Markers;
		for (const ShaderProblem& Problem : Problems)
		{
			if (Problem.StageIndex == i && Problem.Line != 0)
				Markers[Problem.Line] = Problem.Text;
		}

		Stages[i].Editor.SetErrorMarkers(Markers);
	}

	if (!Problems.empty())
		GoToProblem(Problems[0]);
}

void ShaderEditorWindow::AddProblems(const std::string& CompilerLog, const int StageIndex)
{
	// "0(42) : error C1008: text", "ERROR: 0:42: text" and "0:42(10): error: text".
	static const std::regex Formats[] = {
		std::regex(R"(^\s*\d+\((\d+)\)\s*:\s*(?:error|warning)\s*\w*:\s*(.*)$)"),
		std::regex(R"(^\s*(?:ERROR|WARNING):\s*\d+:(\d+):\s*(.*)$)"),
		std::regex(R"(^\s*\d+:(\d+)\(\d+\):\s*(?:error|warning):\s*(.*)$)")
	};

	const std::string Log = GetCleanLog(CompilerLog);
	if (Log.empty())
		return;

	const size_t CountBefore = Problems.size();
	std::stringstream Stream(Log);
	std::string Line;
	while (std::getline(Stream, Line))
	{
		if (!Line.empty() && Line.back() == '\r')
			Line.pop_back();

		for (const std::regex& Format : Formats)
		{
			std::smatch Match;
			if (!std::regex_match(Line, Match, Format))
				continue;

			ShaderProblem NewProblem;
			NewProblem.StageIndex = StageIndex;
			NewProblem.Line = std::stoi(Match[1].str());
			NewProblem.Text = Match[2].str();
			Problems.push_back(NewProblem);
			break;
		}
	}

	// A log in a format that is not known is shown as one problem without a line.
	if (Problems.size() == CountBefore)
	{
		ShaderProblem NewProblem;
		NewProblem.StageIndex = StageIndex;
		NewProblem.Text = Log;
		Problems.push_back(NewProblem);
	}
}

int ShaderEditorWindow::GetProblemCount(const int StageIndex) const
{
	int Result = 0;
	for (const ShaderProblem& Problem : Problems)
	{
		if (Problem.StageIndex == StageIndex)
			Result++;
	}

	return Result;
}

std::string ShaderEditorWindow::GetProblemPlace(const ShaderProblem& Problem) const
{
	if (Problem.StageIndex == -1)
		return "Link";

	if (Problem.Line == 0)
		return Stages[Problem.StageIndex].Name;

	return Stages[Problem.StageIndex].Name + ", line " + std::to_string(Problem.Line);
}

void ShaderEditorWindow::GoToProblem(const ShaderProblem& Problem)
{
	if (Problem.StageIndex == -1)
		return;

	CurrentStage = Problem.StageIndex;
	StageToSelect = Problem.StageIndex;
	if (Problem.Line == 0)
		return;

	// The cursor goes a few lines lower first and to the line in the next frame, so the line is not the last one in view.
	TextEditor& Editor = Stages[CurrentStage].Editor;
	const int LastLine = Editor.GetTotalLines() - 1;
	Editor.SetCursorPosition(TextEditor::Coordinates(std::min(Problem.Line + 7, LastLine), 0));
	LineToShow = std::min(Problem.Line - 1, LastLine);
}

void ShaderEditorWindow::RenderMenuBar()
{
	if (!ImGui::BeginMenuBar())
		return;

	TextEditor& Editor = Stages[CurrentStage].Editor;
	if (ImGui::BeginMenu("Edit"))
	{
		bool bReadOnly = Editor.IsReadOnly();
		if (ImGui::MenuItem("Read-only mode", nullptr, &bReadOnly))
			Editor.SetReadOnly(bReadOnly);
		ImGui::Separator();

		if (ImGui::MenuItem("Undo", "ALT-Backspace", nullptr, !bReadOnly && Editor.CanUndo()))
			Editor.Undo();
		if (ImGui::MenuItem("Redo", "Ctrl-Y", nullptr, !bReadOnly && Editor.CanRedo()))
			Editor.Redo();

		ImGui::Separator();

		if (ImGui::MenuItem("Copy", "Ctrl-C", nullptr, Editor.HasSelection()))
			Editor.Copy();
		if (ImGui::MenuItem("Cut", "Ctrl-X", nullptr, !bReadOnly && Editor.HasSelection()))
			Editor.Cut();
		if (ImGui::MenuItem("Delete", "Del", nullptr, !bReadOnly && Editor.HasSelection()))
			Editor.Delete();
		if (ImGui::MenuItem("Paste", "Ctrl-V", nullptr, !bReadOnly && ImGui::GetClipboardText() != nullptr))
			Editor.Paste();

		ImGui::Separator();

		if (ImGui::MenuItem("Select all", nullptr, nullptr))
			Editor.SetSelection(TextEditor::Coordinates(), TextEditor::Coordinates(Editor.GetTotalLines(), 0));

		ImGui::EndMenu();
	}

	ImGui::EndMenuBar();
}

void ShaderEditorWindow::RenderStageTabs()
{
	if (!ImGui::BeginTabBar("##ShaderStages", ImGuiTabBarFlags_None))
		return;

	const int RequestedStage = StageToSelect;
	StageToSelect = -1;
	for (int i = 0; i < StageCount; i++)
	{
		if (!Stages[i].bUsed)
			continue;

		const int ProblemCount = GetProblemCount(i);
		std::string Label = Stages[i].Name;
		if (ProblemCount != 0)
			Label += "  " + std::to_string(ProblemCount);
		Label += "###Stage" + std::to_string(i);

		if (ProblemCount != 0)
			ImGui::PushStyleColor(ImGuiCol_Text, FEEditorStyle::Danger);

		if (ImGui::BeginTabItem(Label.c_str(), nullptr, RequestedStage == i ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None))
		{
			// In the frame of a request the tab that was selected before is still reported as opened.
			if (RequestedStage == -1 || RequestedStage == i)
				CurrentStage = i;

			ImGui::EndTabItem();
		}

		if (ProblemCount != 0)
			ImGui::PopStyleColor();
	}

	ImGui::EndTabBar();
}

// Padding of the panels under the code.
static const ImVec2 PanelPadding = ImVec2(10.0f, 8.0f);

// Layout of the problems list: a dot, the place of the problem, its text.
static const float ProblemsMaxHeight = 220.0f;
static const float ProblemRowPadding = 2.0f;
static const float ProblemPlaceOffset = 20.0f;
static const float ProblemTextGap = 24.0f;

float ShaderEditorWindow::GetProblemTextOffset() const
{
	float PlaceWidth = 0.0f;
	for (const ShaderProblem& Problem : Problems)
		PlaceWidth = std::max(PlaceWidth, ImGui::CalcTextSize(GetProblemPlace(Problem).c_str()).x);

	return ProblemPlaceOffset + PlaceWidth + ProblemTextGap;
}

float ShaderEditorWindow::GetProblemsHeight(const float Width) const
{
	const float WrapWidth = std::max(100.0f, Width - PanelPadding.x * 2.0f - GetProblemTextOffset());
	float Height = PanelPadding.y * 2.0f + ImGui::GetTextLineHeight();
	for (const ShaderProblem& Problem : Problems)
		Height += ImGui::GetStyle().ItemSpacing.y + ImGui::CalcTextSize(Problem.Text.c_str(), nullptr, false, WrapWidth).y + ProblemRowPadding * 2.0f;

	return std::min(Height, ProblemsMaxHeight);
}

void ShaderEditorWindow::RenderProblems(const float Height)
{
	ImGui::PushStyleColor(ImGuiCol_ChildBg, FEEditorStyle::Panel);
	ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, PanelPadding);
	ImGui::BeginChild("##ShaderProblems", ImVec2(0.0f, Height), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_Borders);

	ImGui::PushStyleColor(ImGuiCol_Text, FEEditorStyle::Danger);
	ImGui::Text("Problems (%d)", static_cast<int>(Problems.size()));
	ImGui::PopStyleColor();
	ImGui::SameLine();
	ImGui::TextDisabled("click a problem to go to its line");

	const float TextOffset = GetProblemTextOffset();
	const float WrapWidth = std::max(100.0f, ImGui::GetContentRegionAvail().x - TextOffset);
	for (size_t i = 0; i < Problems.size(); i++)
	{
		const ShaderProblem& Problem = Problems[i];
		const ImVec2 RowPosition = ImGui::GetCursorScreenPos();
		const float RowHeight = ImGui::CalcTextSize(Problem.Text.c_str(), nullptr, false, WrapWidth).y + ProblemRowPadding * 2.0f;

		ImGui::PushID(static_cast<int>(i));
		if (ImGui::Selectable("##Problem", false, ImGuiSelectableFlags_None, ImVec2(0.0f, RowHeight)))
			GoToProblem(Problem);
		ImGui::PopID();

		const float TextY = RowPosition.y + ProblemRowPadding;
		ImDrawList* DrawList = ImGui::GetWindowDrawList();
		DrawList->AddCircleFilled(ImVec2(RowPosition.x + 7.0f, floorf(TextY + ImGui::GetFontSize() / 2.0f)), 4.0f, FEEditorStyle::Danger);
		DrawList->AddText(ImVec2(RowPosition.x + ProblemPlaceOffset, TextY), FEEditorStyle::TextMuted, GetProblemPlace(Problem).c_str());
		DrawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(RowPosition.x + TextOffset, TextY), FEEditorStyle::Text, Problem.Text.c_str(), nullptr, WrapWidth);
	}

	ImGui::EndChild();
	ImGui::PopStyleVar(2);
	ImGui::PopStyleColor();
}

// Values of the @DEBUG@ lines, read back from the shader in use. The engine gives them only in a debug build.
static const float DebugValuesMaxTableHeight = 170.0f;

const std::vector<std::vector<float>>& ShaderEditorWindow::GetDebugValues() const
{
	if (!bLiveDebugValues)
		return FrozenDebugValues;

	return *ShaderToEdit->GetDebugData();
}

// Each use of the shader in a frame has its own values, the first number of a use is their count.
int ShaderEditorWindow::GetDebugValueCount(const int Use) const
{
	const std::vector<std::vector<float>>& Values = GetDebugValues();
	if (Use < 0 || Use >= static_cast<int>(Values.size()) || Values[Use].empty())
		return 0;

	return static_cast<int>(Values[Use].size()) - 1;
}

std::string ShaderEditorWindow::GetDebugUseLabel(const int Use) const
{
	const int ValueCount = GetDebugValueCount(Use);
	const std::string Label = "Use " + std::to_string(Use + 1) + " of " + std::to_string(GetDebugValues().size());
	if (ValueCount == 0)
		return Label + ", no values";

	return Label + ", " + std::to_string(ValueCount) + " values";
}

// One row is one run of the shader code.
int ShaderEditorWindow::GetDebugRowCount() const
{
	const int VariableCount = static_cast<int>(ShaderToEdit->GetDebugVariables().size());
	if (VariableCount == 0)
		return 0;

	return GetDebugValueCount(SelectedDebugUse) / VariableCount;
}

float ShaderEditorWindow::GetDebugTableHeight() const
{
	const int RowCount = GetDebugRowCount();
	if (RowCount == 0)
		return ImGui::GetTextLineHeight();

	const float RowHeight = ImGui::GetFontSize() + ImGui::GetStyle().CellPadding.y * 2.0f;
	return std::min(DebugValuesMaxTableHeight, static_cast<float>(RowCount + 1) * RowHeight + 4.0f);
}

float ShaderEditorWindow::GetDebugValuesHeight() const
{
	return PanelPadding.y * 2.0f + ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y + GetDebugTableHeight();
}

void ShaderEditorWindow::RenderDebugValues(const float Height)
{
	ImGui::PushStyleColor(ImGuiCol_ChildBg, FEEditorStyle::Panel);
	ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, PanelPadding);
	ImGui::BeginChild("##ShaderDebugValues", ImVec2(0.0f, Height), ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);

	ImGui::AlignTextToFramePadding();
	ImGui::PushStyleColor(ImGuiCol_Text, FEEditorStyle::CodeMacro);
	ImGui::TextUnformatted("Debug values");
	ImGui::PopStyleColor();

	const int UseCount = static_cast<int>(GetDebugValues().size());
	ImGui::SameLine(0.0f, 16.0f);
	ImGui::SetNextItemWidth(300.0f);
	if (ImGui::BeginCombo("##DebugUse", UseCount == 0 ? "No values yet" : GetDebugUseLabel(SelectedDebugUse).c_str()))
	{
		for (int i = 0; i < UseCount; i++)
		{
			if (ImGui::Selectable(GetDebugUseLabel(i).c_str(), i == SelectedDebugUse))
				SelectedDebugUse = i;
		}

		ImGui::EndCombo();
	}

	const std::vector<std::string> Variables = ShaderToEdit->GetDebugVariables();
	const int ColumnCount = static_cast<int>(Variables.size());
	const int RowCount = GetDebugRowCount();
	if (RowCount != 0)
	{
		ImGui::SameLine(0.0f, 16.0f);
		ImGui::PushStyleColor(ImGuiCol_Text, FEEditorStyle::TextMuted);
		ImGui::Text("%d %s, %d %s", RowCount, RowCount == 1 ? "row" : "rows", ColumnCount, ColumnCount == 1 ? "variable" : "variables");
		ImGui::PopStyleColor();
	}

	// With Live off the values stay as they were at that moment.
	const float LiveWidth = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize("Live").x;
	ImGui::SameLine(ImGui::GetWindowWidth() - PanelPadding.x - LiveWidth);
	if (ImGui::Checkbox("Live", &bLiveDebugValues) && !bLiveDebugValues)
		FrozenDebugValues = *ShaderToEdit->GetDebugData();

	if (RowCount == 0)
	{
		ImGui::TextDisabled(UseCount == 0 ? "No values yet, the shader was not used since it was compiled." : "No values in this use of the shader.");
	}
	else
	{
		ImGui::PushStyleColor(ImGuiCol_TableHeaderBg, FEEditorStyle::Card);
		ImGui::PushStyleColor(ImGuiCol_TableRowBg, FEEditorStyle::Background);
		ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt, FEEditorStyle::Panel);
		ImGui::PushStyleColor(ImGuiCol_TableBorderLight, FEEditorStyle::CardBorder);
		ImGui::PushStyleColor(ImGuiCol_TableBorderStrong, FEEditorStyle::CardBorder);
		if (ImGui::BeginTable("##DebugValues", ColumnCount + 1, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_BordersOuter, ImVec2(0.0f, GetDebugTableHeight())))
		{
			ImGui::TableSetupScrollFreeze(0, 1);
			ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed, 56.0f);
			// The same variable can be in two macros, the number keeps the columns apart.
			for (int i = 0; i < ColumnCount; i++)
				ImGui::TableSetupColumn((Variables[i] + "##" + std::to_string(i)).c_str(), ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableHeadersRow();

			// Only rows in view are drawn, a fragment stage can give many thousands of them.
			const std::vector<float>& Values = GetDebugValues()[SelectedDebugUse];
			ImGuiListClipper Clipper;
			Clipper.Begin(RowCount);
			while (Clipper.Step())
			{
				for (int Row = Clipper.DisplayStart; Row < Clipper.DisplayEnd; Row++)
				{
					ImGui::TableNextRow();
					ImGui::TableNextColumn();
					ImGui::TextDisabled("%d", Row + 1);
					for (int Column = 0; Column < ColumnCount; Column++)
					{
						ImGui::TableNextColumn();
						ImGui::Text("%.4f", Values[1 + Row * ColumnCount + Column]);
					}
				}
			}

			ImGui::EndTable();
		}

		ImGui::PopStyleColor(5);
	}

	ImGui::EndChild();
	ImGui::PopStyleVar(2);
	ImGui::PopStyleColor();
}

void ShaderEditorWindow::RenderStatusLine()
{
	TextEditor& Editor = Stages[CurrentStage].Editor;
	const TextEditor::Coordinates CursorPosition = Editor.GetCursorPosition();

	ImGui::AlignTextToFramePadding();
	ImGui::PushFont(nullptr, 16.0f);
	ImGui::PushStyleColor(ImGuiCol_Text, FEEditorStyle::TextMuted);
	ImGui::Text("Line %d, column %d   |   %d lines", CursorPosition.mLine + 1, CursorPosition.mColumn + 1, Editor.GetTotalLines());
	ImGui::PopStyleColor();

	if (LastCompileResult == CompileResult::Compiled)
	{
		ImGui::SameLine(0.0f, 24.0f);
		ImGui::PushStyleColor(ImGuiCol_Text, FEEditorStyle::Success);
		ImGui::TextUnformatted("Compiled, the shader is in use");
		ImGui::PopStyleColor();
	}
	else if (LastCompileResult == CompileResult::Failed)
	{
		ImGui::SameLine(0.0f, 24.0f);
		ImGui::PushStyleColor(ImGuiCol_Text, FEEditorStyle::Danger);
		ImGui::Text(Problems.size() == 1 ? "%d problem, the shader was not replaced" : "%d problems, the shader was not replaced", static_cast<int>(Problems.size()));
		ImGui::PopStyleColor();
	}

	ImGui::PopFont();
}

void ShaderEditorWindow::Render()
{
	FEImGuiWindow::Render();

	if (!IsVisible())
		return;

	if (GetUserRequestedClose())
	{
		FEImGuiWindow::Close();
		FEImGuiWindow::OnRenderEnd();
		return;
	}

	RenderMenuBar();

	const float Spacing = 8.0f;
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Spacing, Spacing));
	RenderStageTabs();

	float ProblemsHeight = 0.0f;
	if (!Problems.empty())
		ProblemsHeight = GetProblemsHeight(ImGui::GetContentRegionAvail().x);

	float DebugValuesHeight = 0.0f;
	if (ShaderToEdit->IsDebugRequest())
	{
		if (SelectedDebugUse >= static_cast<int>(GetDebugValues().size()))
			SelectedDebugUse = 0;

		DebugValuesHeight = GetDebugValuesHeight();
	}

	// The bottom row has the same space above it as the padding of the window leaves below it.
	const float BottomRowGap = ImGui::GetStyle().WindowPadding.y;
	float EditorHeight = ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeight() - BottomRowGap;
	if (!Problems.empty())
		EditorHeight -= ProblemsHeight + Spacing;

	if (DebugValuesHeight != 0.0f)
		EditorHeight -= DebugValuesHeight + Spacing;

	EditorHeight = std::max(EditorHeight, 100.0f);

	// The child window of the text editor always has a horizontal scrollbar, so the child is made here. Each stage has its own, to keep its own scroll position.
	TextEditor& Editor = Stages[CurrentStage].Editor;
	ImGui::PushStyleColor(ImGuiCol_ChildBg, FEEditorStyle::Background);
	ImGui::BeginChild(("##Editor" + std::to_string(CurrentStage)).c_str(), ImVec2(ImGui::GetContentRegionAvail().x, EditorHeight), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoMove);
	Editor.Render("Editor");
	ImGui::EndChild();
	ImGui::PopStyleColor();
	if (LastCompileResult == CompileResult::Compiled && Editor.IsTextChanged())
		LastCompileResult = CompileResult::None;

	// Second step of GoToProblem, after the editor scrolled to the first one.
	if (LineToShow != -1)
	{
		Editor.SetCursorPosition(TextEditor::Coordinates(LineToShow, 0));
		LineToShow = -1;
	}

	if (!Problems.empty())
		RenderProblems(ProblemsHeight);

	if (DebugValuesHeight != 0.0f)
		RenderDebugValues(DebugValuesHeight);

	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + BottomRowGap - Spacing);
	RenderStatusLine();

	const float ButtonWidth = 120.0f;
	ImGui::SameLine(ImGui::GetWindowWidth() - ButtonWidth - ImGui::GetStyle().WindowPadding.x);
	ImGui::PushStyleColor(ImGuiCol_Button, FEEditorStyle::PrimaryButton);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, FEEditorStyle::PrimaryButtonHovered);
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, FEEditorStyle::PrimaryButtonHovered);
	const bool bCompileClicked = ImGui::Button("Compile", ImVec2(ButtonWidth, 0.0f));
	ImGui::PopStyleColor(3);
	ImGui::PopStyleVar();

	if (bCompileClicked)
		Compile();

	FEImGuiWindow::OnRenderEnd();
}

void ShaderEditorWindow::ReplaceShader(FEShader* OldShader, FEShader* NewShader)
{
	std::vector<FEUUID> MaterialList = RESOURCE_MANAGER.GetMaterialIDList();
	for (size_t i = 0; i < MaterialList.size(); i++)
	{
		FEMaterial* TemporaryMaterial = RESOURCE_MANAGER.GetMaterial(MaterialList[i]);
		if (TemporaryMaterial->Shader->GetNameHash() == OldShader->GetNameHash())
		{
			TemporaryMaterial->Shader = NewShader;
		}
	}

	MaterialList = RESOURCE_MANAGER.GetEnginePrivateMaterialIDList();
	for (size_t i = 0; i < MaterialList.size(); i++)
	{
		FEMaterial* TemporaryMaterial = RESOURCE_MANAGER.GetMaterial(MaterialList[i]);
		if (TemporaryMaterial->Shader->GetNameHash() == OldShader->GetNameHash())
		{
			TemporaryMaterial->Shader = NewShader;
		}
	}

	if (EDITOR.GetFocusedScene() != nullptr)
	{
		FEScene* CurrentScene = EDITOR.GetFocusedScene();
		const std::vector<FEUUID> TerrainList = CurrentScene->GetEntityIDListWithComponent<FETerrainComponent>();
		for (size_t i = 0; i < TerrainList.size(); i++)
		{
			FEEntity* TemporaryTerrain = CurrentScene->GetEntity(TerrainList[i]);
			FETerrainComponent& TerrainComponent = TemporaryTerrain->GetComponent<FETerrainComponent>();
			if (TerrainComponent.Shader->GetNameHash() == OldShader->GetNameHash())
			{
				TerrainComponent.Shader = NewShader;
			}
		}
	}
}