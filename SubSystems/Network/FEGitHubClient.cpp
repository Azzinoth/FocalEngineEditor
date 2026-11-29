#include "FEGitHubClient.h"
#include "FECurlPlugin.h"
using namespace FocalEngine;

static const std::string APIAddress = "https://api.github.com";
static const std::string FileAddress = "https://raw.githubusercontent.com";
static const std::string SiteAddress = "https://github.com";

FEGitHubClient::FEGitHubClient()
{
}

FEGitHubClient::~FEGitHubClient()
{
}

// Names of tags, folders and files can have spaces and other characters that a URL can not have.
static std::string EncodeURLPath(const std::string& Path)
{
	std::string Result;
	for (const unsigned char Character : Path)
	{
		if (std::isalnum(Character) || Character == '/' || Character == '-' || Character == '_' || Character == '.' || Character == '~')
		{
			Result += static_cast<char>(Character);
		}
		else
		{
			char Encoded[4];
			snprintf(Encoded, sizeof(Encoded), "%%%02X", Character);
			Result += Encoded;
		}
	}

	return Result;
}

bool FEGitHubClient::IsAvailable()
{
	return GetCurlPlugin() != nullptr;
}

void FEGitHubClient::SendGetRequest(const std::string& URL, const bool bAPIRequest, RequestCallback OnFinished)
{
	CurlPluginInterface* CurlPlugin = GetCurlPlugin();
	if (CurlPlugin == nullptr)
	{
		OnFinished(0, "", "CurlPlugin is not loaded");
		return;
	}

#ifdef FE_CURL_PLUGIN_INTERFACE_AVAILABLE
	CurlPluginInterface::Request NewRequest;
	NewRequest.URL = URL;
	NewRequest.UserAgent = "FocalEngineEditor";
	NewRequest.TimeoutInSeconds = 30.0;
	if (bAPIRequest)
	{
		NewRequest.Headers.push_back({ "Accept", "application/vnd.github+json" });
		NewRequest.Headers.push_back({ "X-GitHub-Api-Version", "2022-11-28" });
	}

	CurlPlugin->SendRequest(NewRequest, [URL, OnFinished](const CurlPluginInterface::Response& Result) {
		if (!Result.bTransferSucceeded)
		{
			OnFinished(0, "", Result.ErrorMessage.empty() ? "Request to " + URL + " failed" : Result.ErrorMessage);
			return;
		}

		if (Result.StatusCode == 200)
		{
			OnFinished(200, Result.Body, "");
			return;
		}

		if ((Result.StatusCode == 403 || Result.StatusCode == 429) && Result.GetHeaderValue("X-RateLimit-Remaining") == "0")
		{
			// Header has time in seconds since epoch when limit is reset, wait time is rounded up to minutes.
			const uint64_t ResetTime = std::strtoull(Result.GetHeaderValue("X-RateLimit-Reset").c_str(), nullptr, 10);
			const uint64_t CurrentTime = TIME.GetTimeStamp(FE_TIME_RESOLUTION_SECONDS);
			std::string WaitText = "later";
			if (ResetTime > CurrentTime)
				WaitText = "in " + TIME.TimeToFormattedString((ResetTime - CurrentTime + 59) / 60 * 60, FE_TIME_RESOLUTION_SECONDS);

			OnFinished(Result.StatusCode, "", "GitHub request limit is reached, try again " + WaitText);
			return;
		}

		OnFinished(Result.StatusCode, Result.Body, "Request to " + URL + " failed with HTTP status " + std::to_string(Result.StatusCode));
	});
#endif
}

void FEGitHubClient::SendAPIRequest(const std::string& Path, RequestCallback OnFinished)
{
	SendGetRequest(APIAddress + Path, true, OnFinished);
}

void FEGitHubClient::RequestRepositoryFile(const std::string& Owner, const std::string& Repository, const std::string& Reference, const std::string& FilePath, RequestCallback OnFinished)
{
	SendGetRequest(GetRepositoryFileURL(Owner, Repository, Reference, FilePath), false, OnFinished);
}

std::string FEGitHubClient::GetRepositoryFileURL(const std::string& Owner, const std::string& Repository, const std::string& Reference, const std::string& FilePath)
{
	return FileAddress + "/" + Owner + "/" + Repository + "/" + EncodeURLPath(Reference) + "/" + EncodeURLPath(FilePath);
}

std::string FEGitHubClient::GetTagArchiveURL(const std::string& Owner, const std::string& Repository, const std::string& Tag)
{
	return SiteAddress + "/" + Owner + "/" + Repository + "/archive/refs/tags/" + EncodeURLPath(Tag) + ".zip";
}

bool FEGitHubClient::ParseJson(const std::string& Text, Json::Value& OutRoot)
{
	Json::CharReaderBuilder Builder;
	std::unique_ptr<Json::CharReader> Reader(Builder.newCharReader());
	std::string Errors;
	return Reader->parse(Text.data(), Text.data() + Text.size(), &OutRoot, &Errors);
}

std::string FEGitHubClient::GetJsonString(const Json::Value& Object, const char* Key)
{
	if (!Object.isObject() || !Object[Key].isString())
		return "";

	return Object[Key].asString();
}
