#pragma once

#include "../VisualNodeSystem/VisualNodeSystem.h"
#include "FEEditorTextureSourceNode.h"

class FEEditorMaterialNode : public VisNodeSys::Node
{
	static inline char IncompatibleTypesMsg[] = "Incompatible socket types.";
	static inline char TooManyConnectionsMsg[] = "Too many connections.";
	static inline char IncompatibleResolutionMsg[] = "Incompatible texture resolution.";
	static inline char CantInferResolutionMsg[] = "Can't infer texture resolution.";
	static inline char TooManyConnectionOfThisTypeMsg[] = "Too many connections of this type.";

	FEMaterial* Data = nullptr;
	
	bool bContextMenu = false;
	VisNodeSys::NodeSocket* SocketUnderContextMenu = nullptr;
	bool OpenContextMenu();

	bool CanConnect(VisNodeSys::NodeSocket* OwnSocket, VisNodeSys::NodeSocket* CandidateSocket, char** MsgToUser);
	void SocketEvent(VisNodeSys::NodeSocket* OwnSocket, VisNodeSys::NodeSocket* ConnectedSocket, VisNodeSys::NODE_SOCKET_EVENT EventType);

	void MouseClick(int MouseButton);

	Json::Value GetInfoForSaving();
public:
	FEEditorMaterialNode(FEMaterial* Material);

	void Draw();
	FEMaterial* GetData() const;
};