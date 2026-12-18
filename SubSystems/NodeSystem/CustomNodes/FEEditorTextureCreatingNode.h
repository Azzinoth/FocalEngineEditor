#pragma once

#include "../VisualNodeSystem/VisualNodeSystem.h"

class FEEditorTextureCreatingNode : public VisNodeSys::Node
{
	FETexture* ResultTexture = nullptr;
	static inline char IncompatibleTypesMsg[] = "Incompatible socket types.";
	static inline char TooManyConnectionsMsg[] = "Too many connections.";
	static inline char IncompatibleResolutionMsg[] = "Incompatible texture resolution.";
	static inline char CantInferResolutionMsg[] = "Can't infer texture resolution.";
	static inline char TooManyConnectionOfThisTypeMsg[] = "Too many connections of this type.";

	void PutDataFromColorChannelInArray(VisNodeSys::NodeSocket* SourceSocket, unsigned char* DataArray, size_t TextureDataLength, size_t ToWhatChannel);
	unsigned char* GetInputColorChannelData(size_t Channel) const;

	bool CanConnect(VisNodeSys::NodeSocket* OwnSocket, VisNodeSys::NodeSocket* CandidateSocket, char** MsgToUser);
	void SocketEvent(VisNodeSys::NodeSocket* OwnSocket, VisNodeSys::NodeSocket* ConnectedSocket, VisNodeSys::NODE_SOCKET_EVENT EventType);

	Json::Value GetInfoForSaving();
public:
	FEEditorTextureCreatingNode();

	void Draw();
	FETexture* GetTexture() const;
};