#include "FEEditorDragAndDropManager.h"
#include "FEEditorStyle.h"
using namespace FocalEngine;

DragAndDropManager::DragAndDropManager() {}
DragAndDropManager::~DragAndDropManager() {}

void DragAndDropManager::InitializeResources()
{
	HandCursor = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/handCursor.png", "handCursor");
	RESOURCE_MANAGER.SetTag(HandCursor, EDITOR_RESOURCE_TAG);

	HandCursorUnavailable = RESOURCE_MANAGER.LoadPNGTexture("Resources/Images/handCursorUnavailable.png", "handCursorUnavailable");
	RESOURCE_MANAGER.SetTag(HandCursorUnavailable, EDITOR_RESOURCE_TAG);
}

DragAndDropTarget* DragAndDropManager::AddTarget(const FE_OBJECT_TYPE AcceptedType, std::function<bool(FEObject*, void**)> Callback, void** UserData, const std::string ToolTipText)
{
	Targets.push_back(new DragAndDropTarget(AcceptedType, Callback, UserData, ToolTipText));
	return Targets.back();
}

DragAndDropTarget* DragAndDropManager::AddTarget(const std::vector<FE_OBJECT_TYPE>& AcceptedTypes, std::function<bool(FEObject*, void**)> Callback, void** UserData, const std::vector<std::string>& ToolTipTexts)
{
	Targets.push_back(new DragAndDropTarget(AcceptedTypes, Callback, UserData, ToolTipTexts));
	return Targets.back();
}

DragAndDropTarget* DragAndDropManager::AddTarget(DragAndDropTarget* NewTarget)
{
	Targets.push_back(NewTarget);
	return Targets.back();
}

// Card: picture, name and type of the dragged object, and what a drop here does.
void DragAndDropManager::DrawToolTip() const
{
	const bool bCanBeDropped = ObjectCanBeDroped();
	ImGui::PushStyleColor(ImGuiCol_PopupBg, FEEditorStyle::Card);
	ImGui::PushStyleColor(ImGuiCol_Border, bCanBeDropped ? FEEditorStyle::AccentMuted : FEEditorStyle::PopupBorder);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, bCanBeDropped ? 2.0f : 1.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 10.0f));
	ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f, 6.0f));
	ImGui::Begin("dragAndDrop info", nullptr, ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar);

	ImDrawList* DrawList = ImGui::GetWindowDrawList();
	if (PreviewTexture != nullptr)
	{
		const float PictureSize = 56.0f;
		const float PictureRounding = 4.0f;
		const ImVec2 PictureMin = ImGui::GetCursorScreenPos();
		const ImVec2 PictureMax = ImVec2(PictureMin.x + PictureSize, PictureMin.y + PictureSize);
		DrawList->AddRectFilled(PictureMin, PictureMax, FEEditorStyle::Background, PictureRounding);
		DrawList->AddImageRounded(PreviewTexture->GetTextureID(), PictureMin, PictureMax, UV0, UV1, IM_COL32_WHITE, PictureRounding);
		DrawList->AddRect(PictureMin, PictureMax, FEEditorStyle::CardBorder, PictureRounding);
		ImGui::Dummy(ImVec2(PictureSize, PictureSize));
		ImGui::SameLine();
	}

	const float SmallFontSize = 16.0f;
	ImGui::BeginGroup();
	ImGui::TextUnformatted(Object->GetName().c_str());
	ImGui::PushFont(nullptr, SmallFontSize);
	const float DotRadius = 4.0f;
	const ImVec2 DotPosition = ImGui::GetCursorScreenPos();
	DrawList->AddCircleFilled(ImVec2(DotPosition.x + DotRadius, floorf(DotPosition.y + SmallFontSize / 2.0f)), DotRadius, FEEditorStyle::GetTypeColor(Object->GetType()));
	ImGui::SetCursorPosX(ImGui::GetCursorPosX() + DotRadius * 2.0f + 8.0f);
	ImGui::PushStyleColor(ImGuiCol_Text, FEEditorStyle::TextMuted);
	ImGui::TextUnformatted(FEEditorStyle::GetTypeName(Object->GetType()));
	ImGui::PopStyleColor();
	ImGui::EndGroup();

	ImGui::PushStyleColor(ImGuiCol_Text, bCanBeDropped ? FEEditorStyle::Accent : FEEditorStyle::TextDisabled);
	ImGui::TextUnformatted(GetToolTipText().c_str());
	ImGui::PopStyleColor();
	ImGui::PopFont();

	ImGui::End();
	ImGui::PopStyleVar(4);
	ImGui::PopStyleColor(2);
}

std::string DragAndDropManager::GetToolTipText() const
{
	if (Object != nullptr)
	{
		for (size_t i = 0; i < Targets.size(); i++)
		{
			if (!Targets[i]->GetActive())
				continue;

			for (size_t j = 0; j < Targets[i]->AcceptedTypes.size(); j++)
			{
				if (Targets[i]->AcceptedTypes[j] == Object->GetType())
					return Targets[i]->ToolTipTexts[j];
			}
		}
	}

	return "Can not be dropped here";
}

void DragAndDropManager::Render() const
{
	if (Object == nullptr)
		return;

	ImGui::SetMouseCursor(ImGuiMouseCursor_None);

	const auto Cursor = ImGui::GetCurrentContext()->IO.MousePos;

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImGui::SetNextWindowPos(Cursor);
	const auto OldImGuiColPopupBg = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
	ImGui::GetStyle().Colors[ImGuiCol_PopupBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
	const auto OldImGuiColBorder = ImGui::GetStyle().Colors[ImGuiCol_Border];
	ImGui::GetStyle().Colors[ImGuiCol_Border] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

	ImGui::BeginTooltip();

	if (ObjectCanBeDroped())
	{
		ImGui::Image(HandCursor->GetTextureID(), ImVec2(32, 32), ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f));
	}
	else
	{
		ImGui::Image(HandCursorUnavailable->GetTextureID(), ImVec2(32, 32), ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f));
	}
	ImGui::End();

	ImGui::GetStyle().Colors[ImGuiCol_PopupBg] = OldImGuiColPopupBg;
	ImGui::GetStyle().Colors[ImGuiCol_Border] = OldImGuiColBorder;
	ImGui::PopStyleVar();

	ImVec2 NewPosition = Cursor;
	NewPosition.x += 0;
	NewPosition.y += 48;
	ImGui::SetNextWindowPos(NewPosition);

	DrawToolTip();

	for (size_t i = 0; i < Targets.size(); i++)
		Targets[i]->bActive = false;
}

void DragAndDropManager::DropAction()
{
	if (Object == nullptr)
		return;

	for (size_t i = 0; i < Targets.size(); i++)
	{
		if (Targets[i]->bActive && Targets[i]->Accept(Object))
		{
			Targets[i]->Callback(Object, Targets[i]->UserData);
			break;
		}
	}

	Object = nullptr;
}

bool DragAndDropManager::ObjectCanBeDroped() const
{
	for (size_t i = 0; i < Targets.size(); i++)
	{
		if (Targets[i]->bActive && Targets[i]->Accept(Object))
		{
			return true;
		}
	}

	return false;
}

void DragAndDropManager::MouseMove()
{
	bDrawDragAndDropHasAction = false;
	if (Object)
	{
		for (size_t i = 0; i < Targets.size(); i++)
		{
			if (Targets[i]->GetActive() && Targets[i]->Accept(Object))
			{
				bDrawDragAndDropHasAction = true;
				return;
			}
		}
	}
}

void DragAndDropManager::SetObjectToDrag(FEObject* Object, FETexture* Texture, ImVec2 UV0, ImVec2 UV1)
{
	this->Object = Object;
	PreviewTexture = Texture;
	this->UV0 = UV0;
	this->UV1 = UV1;
}

FETexture* DragAndDropManager::GetToolTipTexture() const
{
	return PreviewTexture;
}

bool DragAndDropManager::ObjectIsDraged() const
{
	return Object != nullptr;
}

DragAndDropTarget::DragAndDropTarget()
{
	this->Callback = nullptr;
}

DragAndDropTarget::DragAndDropTarget(const FE_OBJECT_TYPE AcceptedType, std::function<bool(FEObject*, void**)> Callback, void** UserData, const std::string ToolTipText)
{
	AcceptedTypes.push_back(AcceptedType);
	this->Callback = Callback;
	this->UserData = UserData;
	ToolTipTexts.push_back(ToolTipText);
}

DragAndDropTarget::DragAndDropTarget(const std::vector<FE_OBJECT_TYPE>& AcceptedTypes, std::function<bool(FEObject*, void**)> Callback, void** UserData, const std::vector<std::string>& ToolTipTexts)
{
	this->AcceptedTypes = AcceptedTypes;
	this->Callback = Callback;
	this->UserData = UserData;
	this->ToolTipTexts = ToolTipTexts;
}

DragAndDropTarget::~DragAndDropTarget()
{
	for (size_t i = 0; i < DRAG_AND_DROP_MANAGER.Targets.size(); i++)
	{
		if (DRAG_AND_DROP_MANAGER.Targets[i] == this)
		{
			DRAG_AND_DROP_MANAGER.Targets.erase(DRAG_AND_DROP_MANAGER.Targets.begin() + i);
			return;
		}
	}
}

void DragAndDropTarget::SetActive(const bool Active)
{
	this->bActive = Active;
}

bool DragAndDropTarget::GetActive() const
{
	return this->bActive;
}

bool DragAndDropTarget::Accept(const FEObject* Object) const
{
	for (size_t i = 0; i < AcceptedTypes.size(); i++)
	{
		if (AcceptedTypes[i] == Object->GetType())
			return true;
	}

	return false;
}

void** DragAndDropTarget::GetUserData() const
{
	return UserData;
}

void DragAndDropTarget::SetNewUserData(void** NewUserData)
{
	UserData = NewUserData;
}

void DragAndDropTarget::StickToItem()
{
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem))
		SetActive(true);
}

void DragAndDropTarget::StickToCurrentWindow()
{
	if (ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem))
		SetActive(true);
}