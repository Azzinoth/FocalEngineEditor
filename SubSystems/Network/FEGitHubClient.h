#pragma once

#include "../FocalEngine/FEngine.h"
using namespace FocalEngine;

// Requests to GitHub and addresses of its files, requests are sent through CurlPlugin.
class FEGitHubClient
{
	SINGLETON_PRIVATE_PART(FEGitHubClient)
public:
	SINGLETON_PUBLIC_PART(FEGitHubClient)

	bool IsAvailable();

	// StatusCode is 0 if there was no response. RequestErrorMessage is empty only for response with status 200.
	// Callback is called on the main thread.
	using RequestCallback = std::function<void(int StatusCode, const std::string& Body, const std::string& RequestErrorMessage)>;
	// Path is what follows address of GitHub API, for example "/users/<owner>/repos".
	void SendAPIRequest(const std::string& Path, RequestCallback OnFinished);
	// Text of a file of repository. Reference is tag, branch or commit.
	void RequestRepositoryFile(const std::string& Owner, const std::string& Repository, const std::string& Reference, const std::string& FilePath, RequestCallback OnFinished);

	// Addresses for DOWNLOAD_MANAGER.
	static std::string GetRepositoryFileURL(const std::string& Owner, const std::string& Repository, const std::string& Reference, const std::string& FilePath);
	// Archive that GitHub makes of a tag, the whole repository is in one folder inside it.
	static std::string GetTagArchiveURL(const std::string& Owner, const std::string& Repository, const std::string& Tag);

	static bool ParseJson(const std::string& Text, Json::Value& OutRoot);
	// Empty string if object does not have such string.
	static std::string GetJsonString(const Json::Value& Object, const char* Key);
private:
	void SendGetRequest(const std::string& URL, bool bAPIRequest, RequestCallback OnFinished);
};

#define GITHUB_CLIENT FEGitHubClient::GetInstance()
