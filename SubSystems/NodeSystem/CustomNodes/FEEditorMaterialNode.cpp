#include "FEEditorMaterialNode.h"
using namespace FocalEngine;
using namespace VisNodeSys;

FEEditorMaterialNode::FEEditorMaterialNode(FEMaterial* Material) : Node()
{
	Type = "FEEditorMaterialNode";

	Data = Material;

	SetSize(ImVec2(380, 500));
	SetName(Data->GetName());

	TitleBackgroundColor = ImColor(200, 50, 200);
	TitleBackgroundColorHovered = ImColor(245, 50, 245);
	
	AddSocket(new NodeSocket(this, "RGBA", "albedo", NodeSocket::SocketFlow::Input));
	AddSocket(new NodeSocket(this, "RGBA", "normal", NodeSocket::SocketFlow::Input));
	AddSocket(new NodeSocket(this, "COLOR_CHANNEL", "AO", NodeSocket::SocketFlow::Input));
	AddSocket(new NodeSocket(this, "COLOR_CHANNEL", "Roughness", NodeSocket::SocketFlow::Input));
	AddSocket(new NodeSocket(this, "COLOR_CHANNEL", "Metalness", NodeSocket::SocketFlow::Input));
	AddSocket(new NodeSocket(this, "COLOR_CHANNEL", "Displacement", NodeSocket::SocketFlow::Input));

	AddSocket(new NodeSocket(this, "RGBA", "albedo_1", NodeSocket::SocketFlow::Input));
	AddSocket(new NodeSocket(this, "RGBA", "normal_1", NodeSocket::SocketFlow::Input));
	AddSocket(new NodeSocket(this, "COLOR_CHANNEL", "AO_1", NodeSocket::SocketFlow::Input));
	AddSocket(new NodeSocket(this, "COLOR_CHANNEL", "Roughness_1", NodeSocket::SocketFlow::Input));
	AddSocket(new NodeSocket(this, "COLOR_CHANNEL", "Metalness_1", NodeSocket::SocketFlow::Input));
	AddSocket(new NodeSocket(this, "COLOR_CHANNEL", "Displacement_1", NodeSocket::SocketFlow::Input));
}

void FEEditorMaterialNode::Draw()
{	
	Node::Draw();

	float Zoom = ParentArea->GetZoomFactor();

	ImVec2 CurrentPosition = ImVec2(ImGui::GetCursorScreenPos().x + 180.0f * Zoom, ImGui::GetCursorScreenPos().y + NODE_TITLE_HEIGHT * Zoom + 13.0f * Zoom);
	ImGui::SetCursorScreenPos(CurrentPosition);
	const float FieldWidth = 160.0f * Zoom;
	const float FieldStep = 30.0f * Zoom;

	bool bCompactFlag = Data->IsCompactPacking();
	ImGui::Checkbox("##Compact flag", &bCompactFlag);
	ImGui::SameLine();
	ImGui::Text("Compact packing");
	Data->SetCompactPacking(bCompactFlag);

	FEShaderUniformValue CurrentValue;
	if (Data->Shader->GetUniformData("debugFlag", CurrentValue))
	{
		CurrentPosition.y += FieldStep;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::Text("Debug flag:");
		int IData = CurrentValue.GetValue<int>();

		CurrentPosition.y += FieldStep;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::SetNextItemWidth(FieldWidth);
		ImGui::SliderInt("##Debug flag", &IData, 0, 10);

		Data->Shader->UpdateUniformData("debugFlag", IData);
	}

	// ************* Normal *************
	CurrentPosition.y += FieldStep;
	ImGui::SetCursorScreenPos(CurrentPosition);
	ImGui::Text("Normal map \nintensity:");
	
	float NormalMapIntensity = Data->GetNormalMapIntensity();
	CurrentPosition.y += FieldStep * 1.5f;
	ImGui::SetCursorScreenPos(CurrentPosition);
	ImGui::SetNextItemWidth(FieldWidth);
	ImGui::DragFloat("##Normal map intensity", &NormalMapIntensity, 0.01f, 0.0f, 1.0f);
	SetCouldBeMoved(ImGui::IsItemHovered() ? false : true);
	Data->SetNormalMapIntensity(NormalMapIntensity);

	// ************* AO *************
	if (Data->GetAOMap() == nullptr)
	{
		CurrentPosition.y += FieldStep;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::Text("AO intensity:");
		ImGui::SetNextItemWidth(FieldWidth);
		float AmbientOcclusionIntensity = Data->GetAmbientOcclusionIntensity();
		CurrentPosition.y += FieldStep;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::DragFloat("##AO intensity", &AmbientOcclusionIntensity, 0.01f, 0.0f, 10.0f);
		Data->SetAmbientOcclusionIntensity(AmbientOcclusionIntensity);
	}
	else
	{
		CurrentPosition.y += FieldStep;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::Text("AO map \nintensity:");
		ImGui::SetNextItemWidth(FieldWidth);
		float AOMapIntensity = Data->GetAmbientOcclusionMapIntensity();
		CurrentPosition.y += FieldStep * 1.5f;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::DragFloat("##AO map intensity", &AOMapIntensity, 0.01f, 0.0f, 10.0f);
		Data->SetAmbientOcclusionMapIntensity(AOMapIntensity);
	}

	// ************* Roughness *************
	if (Data->GetRoughnessMap() == nullptr)
	{
		CurrentPosition.y += FieldStep;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::Text("Roughness:");
		ImGui::SetNextItemWidth(FieldWidth);
		float Roughness = Data->GetRoughness();
		CurrentPosition.y += FieldStep;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::DragFloat("##Roughness", &Roughness, 0.01f, 0.0f, 1.0f);
		Data->SetRoughness(Roughness);
	}
	else
	{
		CurrentPosition.y += FieldStep;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::Text("Roughness map \nintensity:");
		ImGui::SetNextItemWidth(FieldWidth);
		float Roughness = Data->GetRoughnessMapIntensity();
		CurrentPosition.y += FieldStep * 1.5f;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::DragFloat("##Roughness map intensity", &Roughness, 0.01f, 0.0f, 10.0f);
		Data->SetRoughnessMapIntensity(Roughness);
	}

	// ************* Metalness *************
	if (Data->GetMetalnessMap() == nullptr)
	{
		CurrentPosition.y += FieldStep;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::Text("Metalness:");
		ImGui::SetNextItemWidth(FieldWidth);
		float Metalness = Data->GetMetalness();
		CurrentPosition.y += FieldStep;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::DragFloat("##Metalness", &Metalness, 0.01f, 0.0f, 1.0f);
		Data->SetMetalness(Metalness);
	}
	else
	{
		CurrentPosition.y += FieldStep;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::Text("Metalness map \nintensity:");
		ImGui::SetNextItemWidth(FieldWidth);
		float Metalness = Data->GetMetalnessMapIntensity();
		CurrentPosition.y += FieldStep * 1.5f;
		ImGui::SetCursorScreenPos(CurrentPosition);
		ImGui::DragFloat("##Metalness map intensity", &Metalness, 0.01f, 0.0f, 10.0f);
		Data->SetMetalnessMapIntensity(Metalness);
	}

	CurrentPosition.y += FieldStep;
	ImGui::SetCursorScreenPos(CurrentPosition);
	ImGui::Text("Tiling :");
	ImGui::SetNextItemWidth(FieldWidth);
	float Tiling = Data->GetTiling();
	CurrentPosition.y += FieldStep;
	ImGui::SetCursorScreenPos(CurrentPosition);
	ImGui::DragFloat("##Tiling", &Tiling, 0.01f, 0.0f, 64.0f);
	Data->SetTiling(Tiling);
	
	if (bContextMenu)
	{
		bContextMenu = false;
		ImGui::OpenPopup("##context_menu");
	}
	
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(15, 15));
	if (SocketUnderContextMenu != nullptr && ImGui::BeginPopup("##context_menu"))
	{
		if (ImGui::MenuItem("Break socket connections", nullptr, false, !SocketUnderContextMenu->GetConnectedSockets().empty()))
			ParentArea->TryToDisconnect(this, SocketUnderContextMenu->GetID());

		ImGui::EndPopup();
	}

	ImGui::PopStyleVar();
}

void FEEditorMaterialNode::SocketEvent(NodeSocket* OwnSocket, NodeSocket* ConnectedSocket, const NODE_SOCKET_EVENT EventType)
{
	Node::SocketEvent(OwnSocket,  ConnectedSocket, EventType);

	if (EventType == DESTRUCTION)
		return;

	FETexture* Texture = reinterpret_cast<FEEditorTextureSourceNode*>(ConnectedSocket->GetParent())->GetTexture();
	if (EventType == DISCONNECTED)
		Texture = nullptr;

	size_t SocketIndex = 0; // "r"
	if (ConnectedSocket->GetName() == "g")
	{
		SocketIndex = 1;
	}
	else if (ConnectedSocket->GetName() == "b")
	{
		SocketIndex = 2;
	}
	else if (ConnectedSocket->GetName() == "a")
	{
		SocketIndex = 3;
	}

	if (OwnSocket->GetName() == "albedo")
	{
		Data->SetAlbedoMap(Texture, 0);
	} 
	else if (OwnSocket->GetName() == "albedo_1")
	{
		Data->SetAlbedoMap(Texture, 1);
	}

	if (OwnSocket->GetName() == "normal")
	{
		Data->SetNormalMap(Texture, 0);
	}
	else if (OwnSocket->GetName() == "normal_1")
	{
		Data->SetNormalMap(Texture, 1);
	}

	if (OwnSocket->GetName() == "AO")
	{
		Data->SetAOMap(Texture, static_cast<int>(SocketIndex), 0);
	}
	else if (OwnSocket->GetName() == "AO_1")
	{
		Data->SetAOMap(Texture, static_cast<int>(SocketIndex), 1);
	}

	if (OwnSocket->GetName() == "Roughness")
	{
		Data->SetRoughnessMap(Texture, static_cast<int>(SocketIndex), 0);
	}
	else if (OwnSocket->GetName() == "Roughness_1")
	{
		Data->SetRoughnessMap(Texture, static_cast<int>(SocketIndex), 1);
	}

	if (OwnSocket->GetName() == "Metalness")
	{
		Data->SetMetalnessMap(Texture, static_cast<int>(SocketIndex), 0);
	}
	else if (OwnSocket->GetName() == "Metalness_1")
	{
		Data->SetMetalnessMap(Texture, static_cast<int>(SocketIndex), 1);
	}

	if (OwnSocket->GetName() == "Displacement")
	{
		Data->SetDisplacementMap(Texture, static_cast<int>(SocketIndex), 0);
	}
	else if (OwnSocket->GetName() == "Displacement_1")
	{
		Data->SetDisplacementMap(Texture, static_cast<int>(SocketIndex), 1);
	}
}

FEMaterial* FEEditorMaterialNode::GetData() const
{
	return Data;
}

bool FEEditorMaterialNode::CanConnect(NodeSocket* OwnSocket, NodeSocket* CandidateSocket, char** MsgToUser)
{
	if (!Node::CanConnect(OwnSocket, CandidateSocket, nullptr))
		return false;

	// For now it is unsupported type.
	if (CandidateSocket->GetAllowedTypes()[0] == "FLOAT")
	{
		if (MsgToUser != nullptr)
			*MsgToUser = IncompatibleTypesMsg;
		return false;
	}

	if ((OwnSocket->GetName() == "albedo" || OwnSocket->GetName() == "albedo_1" || OwnSocket->GetName() == "normal" || OwnSocket->GetName() == "normal_1") && (CandidateSocket->GetAllowedTypes()[0] != "RGBA"))
	{
		if (MsgToUser != nullptr)
			*MsgToUser = IncompatibleTypesMsg;
		return false;
	}

	if ((OwnSocket->GetName() == "AO" || OwnSocket->GetName() == "AO_1" ||
		OwnSocket->GetName() == "Roughness" || OwnSocket->GetName() == "Roughness_1" ||
		OwnSocket->GetName() == "Metalness" || OwnSocket->GetName() == "Metalness_1" ||
		OwnSocket->GetName() == "Displacement" || OwnSocket->GetName() == "Displacement_1") && (CandidateSocket->GetAllowedTypes()[0] != "COLOR_CHANNEL" && CandidateSocket->GetAllowedTypes()[0] != "FLOAT"))
	{
		if (MsgToUser != nullptr)
			*MsgToUser = IncompatibleTypesMsg;
		return false;
	}

	if (!OwnSocket->GetConnectedSockets().empty())
	{
		if (MsgToUser != nullptr)
			*MsgToUser = TooManyConnectionsMsg;
		return false;
	}

	return true;
}

bool FEEditorMaterialNode::OpenContextMenu()
{
	SocketUnderContextMenu = ParentArea->GetHoveredSocket();
	bContextMenu = SocketUnderContextMenu != nullptr;
	return true;
}

Json::Value FEEditorMaterialNode::GetInfoForSaving()
{
	return "";
}