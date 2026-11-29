#include "FEProjectExampleBrowser.h"
#include "../PluginSystem/FEPluginBrowser.h"
using namespace FocalEngine;

FEProjectExampleBrowser::FEProjectExampleBrowser()
{
}

FEProjectExampleBrowser::~FEProjectExampleBrowser()
{
}

static std::string ToLower(std::string Text)
{
	std::transform(Text.begin(), Text.end(), Text.begin(), [](unsigned char Character) { return static_cast<char>(std::tolower(Character)); });
	return Text;
}

// Folder names can have spaces and other characters that a URL can not have.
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

std::string FEProjectExampleBrowser::GetOwner() const
{
	return Owner;
}

std::vector<std::string> FEProjectExampleBrowser::GetRequiredTopics() const
{
	return RequiredTopics;
}

bool FEProjectExampleBrowser::IsAvailable()
{
	return PLUGIN_BROWSER.IsAvailable();
}

void FEProjectExampleBrowser::Refresh()
{
	if (State == FEProjectExampleBrowserState::Loading)
		return;

	RefreshNumber++;
	ErrorMessage = "";
	ExamplesBeingLoaded.clear();
	ExampleHasRelease.clear();
	ActiveRequestCount = 0;

	if (!IsAvailable())
	{
		FailRefresh("CurlPlugin is not loaded");
		return;
	}

	State = FEProjectExampleBrowserState::Loading;
	RequestRepositoryPage(1);
}

void FEProjectExampleBrowser::RequestRepositoryPage(const int Page)
{
	const uint64_t CurrentRefresh = RefreshNumber;
	const std::string URL = "https://api.github.com/users/" + Owner + "/repos?per_page=100&page=" + std::to_string(Page);
	PLUGIN_BROWSER.SendGetRequest(URL, true, [this, CurrentRefresh, Page](const int StatusCode, const std::string& Body, const std::string& RequestErrorMessage) {
		if (CurrentRefresh != RefreshNumber)
			return;

		if (!RequestErrorMessage.empty())
		{
			FailRefresh(StatusCode == 404 ? "GitHub user \"" + Owner + "\" was not found" : RequestErrorMessage);
			return;
		}

		Json::Value Root;
		if (!FEPluginBrowser::ParseJson(Body, Root) || !Root.isArray())
		{
			FailRefresh("Could not read list of repositories of \"" + Owner + "\"");
			return;
		}

		for (const Json::Value& Repository : Root)
		{
			if (!Repository.isObject() || (Repository["fork"].isBool() && Repository["fork"].asBool()))
				continue;

			bool bHasAllTopics = true;
			for (const std::string& RequiredTopic : RequiredTopics)
			{
				bool bHasTopic = false;
				for (const Json::Value& Topic : Repository["topics"])
				{
					if (Topic.isString() && Topic.asString() == RequiredTopic)
						bHasTopic = true;
				}

				if (!bHasTopic)
					bHasAllTopics = false;
			}

			// Name and description of repository are shown if manifest does not have its own.
			FEProjectExample NewExample;
			NewExample.RepositoryName = FEPluginBrowser::GetJsonString(Repository, "name");
			NewExample.RepositoryURL = FEPluginBrowser::GetJsonString(Repository, "html_url");
			NewExample.Name = NewExample.RepositoryName;
			NewExample.Description = FEPluginBrowser::GetJsonString(Repository, "description");
			if (bHasAllTopics && !NewExample.RepositoryName.empty())
				ExamplesBeingLoaded.push_back(NewExample);
		}

		if (Root.size() == 100)
		{
			RequestRepositoryPage(Page + 1);
		}
		else
		{
			RequestLatestReleases();
		}
	});
}

void FEProjectExampleBrowser::RequestLatestReleases()
{
	ExampleHasRelease.assign(ExamplesBeingLoaded.size(), false);
	const uint64_t CurrentRefresh = RefreshNumber;

	// Held until all requests are sent, so refresh is not finished by a request that fails right away.
	ActiveRequestCount++;
	for (size_t i = 0; i < ExamplesBeingLoaded.size(); i++)
	{
		const std::string URL = "https://api.github.com/repos/" + Owner + "/" + ExamplesBeingLoaded[i].RepositoryName + "/releases/latest";
		ActiveRequestCount++;
		PLUGIN_BROWSER.SendGetRequest(URL, true, [this, CurrentRefresh, i](const int StatusCode, const std::string& Body, const std::string& RequestErrorMessage) {
			if (CurrentRefresh != RefreshNumber)
				return;

			// Repository without release is not listed.
			if (StatusCode == 404)
			{
				OnRequestFinished();
				return;
			}

			ExampleHasRelease[i] = true;
			FEProjectExample& Example = ExamplesBeingLoaded[i];
			Json::Value Root;
			if (!RequestErrorMessage.empty())
			{
				Example.Problem = "Could not read latest release: " + RequestErrorMessage;
			}
			else if (!FEPluginBrowser::ParseJson(Body, Root) || !Root.isObject())
			{
				Example.Problem = "Could not read latest release";
			}
			else
			{
				Example.ReleaseTag = FEPluginBrowser::GetJsonString(Root, "tag_name");
				Example.ReleaseURL = FEPluginBrowser::GetJsonString(Root, "html_url");
				Example.ReleaseDate = FEPluginBrowser::GetJsonString(Root, "published_at").substr(0, 10);
				RequestManifest(i);
			}

			OnRequestFinished();
		});
	}

	OnRequestFinished();
}

void FEProjectExampleBrowser::RequestManifest(const size_t ExampleIndex)
{
	const FEProjectExample& Example = ExamplesBeingLoaded[ExampleIndex];
	if (Example.ReleaseTag.empty())
		return;

	const uint64_t CurrentRefresh = RefreshNumber;
	const std::string URL = "https://raw.githubusercontent.com/" + Owner + "/" + Example.RepositoryName + "/" + EncodeURLPath(Example.ReleaseTag) + "/" + Example.RepositoryName + ".json";
	ActiveRequestCount++;
	PLUGIN_BROWSER.SendGetRequest(URL, false, [this, CurrentRefresh, ExampleIndex](const int StatusCode, const std::string& Body, const std::string& RequestErrorMessage) {
		if (CurrentRefresh != RefreshNumber)
			return;

		FEProjectExample& Example = ExamplesBeingLoaded[ExampleIndex];
		const std::string ManifestName = Example.RepositoryName + ".json";
		Json::Value Root;
		if (!RequestErrorMessage.empty())
		{
			Example.Problem = StatusCode == 404 ? ManifestName + " was not found in repository at " + Example.ReleaseTag : "Could not read " + ManifestName + ": " + RequestErrorMessage;
		}
		else if (!FEPluginBrowser::ParseJson(Body, Root) || !Root.isObject())
		{
			Example.Problem = ManifestName + " in repository is not a valid manifest of an example";
		}
		else
		{
			const std::string NameInManifest = FEPluginBrowser::GetJsonString(Root, "Name");
			if (!NameInManifest.empty())
				Example.Name = NameInManifest;

			const std::string DescriptionInManifest = FEPluginBrowser::GetJsonString(Root, "Description");
			if (!DescriptionInManifest.empty())
				Example.Description = DescriptionInManifest;

			Example.ProjectFolder = FEPluginBrowser::GetJsonString(Root, "ProjectFolder");
			Example.DownloadSize = Root["DownloadSize"].isIntegral() ? Root["DownloadSize"].asUInt64() : 0;
			for (const Json::Value& PluginName : Root["Plugins"])
			{
				if (PluginName.isString())
					Example.PluginNames.push_back(PluginName.asString());
			}

			if (Example.ProjectFolder.empty())
				Example.Problem = Example.RepositoryName + ".json has no \"ProjectFolder\"";
		}

		OnRequestFinished();
	});
}

void FEProjectExampleBrowser::RequestThumbnails()
{
	if (bThumbnailsRequested || State != FEProjectExampleBrowserState::Loaded)
		return;

	bThumbnailsRequested = true;
	const uint64_t CurrentRefresh = RefreshNumber;
	for (size_t i = 0; i < Examples.size(); i++)
	{
		const FEProjectExample& Example = Examples[i];
		if (Example.ProjectFolder.empty() || Example.Thumbnail != nullptr)
			continue;

		// Texture is loaded from a file, the file is needed only until that.
		const std::string FilePath = FILE_SYSTEM.GetCurrentWorkingPath() + "/Resources/.ExampleThumbnail_" + Example.RepositoryName + ".texture";
		const std::string URL = "https://raw.githubusercontent.com/" + Owner + "/" + Example.RepositoryName + "/" + EncodeURLPath(Example.ReleaseTag) + "/" + EncodeURLPath(Example.ProjectFolder) + "/Thumbnail.texture";
		PLUGIN_BROWSER.SendGetRequest(URL, false, [this, CurrentRefresh, i, FilePath](const int StatusCode, const std::string& Body, const std::string& RequestErrorMessage) {
			if (!FILE_SYSTEM.DoesFileExist(FilePath))
				return;

			if (CurrentRefresh == RefreshNumber && RequestErrorMessage.empty() && i < Examples.size() && Examples[i].Thumbnail == nullptr)
				Examples[i].Thumbnail = RESOURCE_MANAGER.LoadFETextureUnmanagedWithNewID(FilePath);

			FILE_SYSTEM.RemoveFile(FilePath);
		}, FilePath);
	}
}

void FEProjectExampleBrowser::OnRequestFinished()
{
	if (ActiveRequestCount > 0)
		ActiveRequestCount--;

	if (ActiveRequestCount == 0)
		FinishRefresh();
}

void FEProjectExampleBrowser::FinishRefresh()
{
	ReleaseThumbnails();
	Examples.clear();
	for (size_t i = 0; i < ExamplesBeingLoaded.size(); i++)
	{
		if (ExampleHasRelease[i])
			Examples.push_back(ExamplesBeingLoaded[i]);
	}

	std::sort(Examples.begin(), Examples.end(), [](const FEProjectExample& First, const FEProjectExample& Second) {
		return ToLower(First.Name) < ToLower(Second.Name);
	});

	ExamplesBeingLoaded.clear();
	ExampleHasRelease.clear();
	State = FEProjectExampleBrowserState::Loaded;
	LastLoadTime = TIME.GetTimeStamp(FE_TIME_RESOLUTION_SECONDS);
	RequestThumbnails();
}

void FEProjectExampleBrowser::FailRefresh(const std::string& Message)
{
	ExamplesBeingLoaded.clear();
	ExampleHasRelease.clear();
	ActiveRequestCount = 0;
	// Callbacks of requests that are still running are ignored.
	RefreshNumber++;
	State = FEProjectExampleBrowserState::Failed;
	ErrorMessage = Message;
}

bool FEProjectExampleBrowser::WasRefreshed() const
{
	return State != FEProjectExampleBrowserState::NotLoaded;
}

bool FEProjectExampleBrowser::IsLoading() const
{
	return State == FEProjectExampleBrowserState::Loading;
}

bool FEProjectExampleBrowser::HasFailed() const
{
	return State == FEProjectExampleBrowserState::Failed;
}

std::string FEProjectExampleBrowser::GetErrorMessage() const
{
	return ErrorMessage;
}

uint64_t FEProjectExampleBrowser::GetLastLoadTime() const
{
	return LastLoadTime;
}

const std::vector<FEProjectExample>& FEProjectExampleBrowser::GetExamples() const
{
	return Examples;
}

void FEProjectExampleBrowser::ReleaseThumbnails()
{
	bThumbnailsRequested = false;
	for (FEProjectExample& Example : Examples)
	{
		delete Example.Thumbnail;
		Example.Thumbnail = nullptr;
	}
}
