#include "FEGitHubRepositoryList.h"
using namespace FocalEngine;

FEGitHubRepositoryList::FEGitHubRepositoryList(const std::string& Owner, const std::vector<std::string>& RequiredTopics)
{
	this->Owner = Owner;
	this->RequiredTopics = RequiredTopics;
}

static std::string ToLower(std::string Text)
{
	std::transform(Text.begin(), Text.end(), Text.begin(), [](unsigned char Character) { return static_cast<char>(std::tolower(Character)); });
	return Text;
}

void FEGitHubRepositoryList::SetSource(const std::string& NewOwner, const std::vector<std::string>& NewRequiredTopics)
{
	Owner = NewOwner;
	RequiredTopics = NewRequiredTopics;
}

const std::string& FEGitHubRepositoryList::GetOwner() const
{
	return Owner;
}

const std::vector<std::string>& FEGitHubRepositoryList::GetRequiredTopics() const
{
	return RequiredTopics;
}

void FEGitHubRepositoryList::Refresh(std::function<void()> OnLoadedCallback)
{
	if (State == ListState::Loading)
		return;

	OnLoaded = OnLoadedCallback;
	RefreshNumber++;
	ErrorMessage.clear();
	RepositoriesBeingLoaded.clear();
	RepositoryHasRelease.clear();
	ActiveRequestCount = 0;

	if (!GITHUB_CLIENT.IsAvailable())
	{
		FailRefresh("CurlPlugin is not loaded");
		return;
	}

	State = ListState::Loading;
	RequestRepositoryPage(1);
}

void FEGitHubRepositoryList::RequestRepositoryPage(const int Page)
{
	const uint64_t CurrentRefresh = RefreshNumber;
	GITHUB_CLIENT.SendAPIRequest("/users/" + Owner + "/repos?per_page=100&page=" + std::to_string(Page), [this, CurrentRefresh, Page](const int StatusCode, const std::string& Body, const std::string& RequestErrorMessage) {
		if (CurrentRefresh != RefreshNumber)
			return;

		if (!RequestErrorMessage.empty())
		{
			FailRefresh(StatusCode == 404 ? "GitHub user \"" + Owner + "\" was not found" : RequestErrorMessage);
			return;
		}

		Json::Value Root;
		if (!FEGitHubClient::ParseJson(Body, Root) || !Root.isArray())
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

			FEGitHubRepository NewRepository;
			NewRepository.Name = FEGitHubClient::GetJsonString(Repository, "name");
			NewRepository.URL = FEGitHubClient::GetJsonString(Repository, "html_url");
			NewRepository.Description = FEGitHubClient::GetJsonString(Repository, "description");
			if (bHasAllTopics && !NewRepository.Name.empty())
				RepositoriesBeingLoaded.push_back(NewRepository);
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

void FEGitHubRepositoryList::RequestLatestReleases()
{
	RepositoryHasRelease.assign(RepositoriesBeingLoaded.size(), false);
	const uint64_t CurrentRefresh = RefreshNumber;

	// Held until all requests are sent, so refresh is not finished by a request that fails right away.
	ActiveRequestCount++;
	for (size_t i = 0; i < RepositoriesBeingLoaded.size(); i++)
	{
		ActiveRequestCount++;
		GITHUB_CLIENT.SendAPIRequest("/repos/" + Owner + "/" + RepositoriesBeingLoaded[i].Name + "/releases/latest", [this, CurrentRefresh, i](const int StatusCode, const std::string& Body, const std::string& RequestErrorMessage) {
			if (CurrentRefresh != RefreshNumber)
				return;

			// Repository without release is not listed.
			if (StatusCode == 404)
			{
				OnRequestFinished();
				return;
			}

			RepositoryHasRelease[i] = true;
			FEGitHubRepository& Repository = RepositoriesBeingLoaded[i];
			Json::Value Root;
			if (!RequestErrorMessage.empty())
			{
				Repository.Problem = "Could not read latest release: " + RequestErrorMessage;
			}
			else if (!FEGitHubClient::ParseJson(Body, Root) || !Root.isObject())
			{
				Repository.Problem = "Could not read latest release";
			}
			else
			{
				Repository.ReleaseTag = FEGitHubClient::GetJsonString(Root, "tag_name");
				Repository.ReleaseURL = FEGitHubClient::GetJsonString(Root, "html_url");
				Repository.ReleaseNotes = FEGitHubClient::GetJsonString(Root, "body");
				Repository.ReleaseNotes.erase(std::remove(Repository.ReleaseNotes.begin(), Repository.ReleaseNotes.end(), '\r'), Repository.ReleaseNotes.end());
				Repository.ReleaseDate = FEGitHubClient::GetJsonString(Root, "published_at").substr(0, 10);
				for (const Json::Value& Asset : Root["assets"])
				{
					FEGitHubReleaseAsset NewAsset;
					NewAsset.Name = FEGitHubClient::GetJsonString(Asset, "name");
					NewAsset.URL = FEGitHubClient::GetJsonString(Asset, "browser_download_url");
					NewAsset.Size = Asset.isObject() && Asset["size"].isIntegral() ? Asset["size"].asUInt64() : 0;
					Repository.ReleaseAssets.push_back(NewAsset);
				}

				RequestManifest(i);
			}

			OnRequestFinished();
		});
	}

	OnRequestFinished();
}

void FEGitHubRepositoryList::RequestManifest(const size_t RepositoryIndex)
{
	const FEGitHubRepository& Repository = RepositoriesBeingLoaded[RepositoryIndex];
	if (Repository.ReleaseTag.empty())
		return;

	const uint64_t CurrentRefresh = RefreshNumber;
	ActiveRequestCount++;
	GITHUB_CLIENT.RequestRepositoryFile(Owner, Repository.Name, Repository.ReleaseTag, Repository.Name + ".json", [this, CurrentRefresh, RepositoryIndex](const int StatusCode, const std::string& Body, const std::string& RequestErrorMessage) {
		if (CurrentRefresh != RefreshNumber)
			return;

		FEGitHubRepository& Repository = RepositoriesBeingLoaded[RepositoryIndex];
		const std::string ManifestName = Repository.Name + ".json";
		if (!RequestErrorMessage.empty())
		{
			Repository.ManifestProblem = StatusCode == 404 ? ManifestName + " was not found in repository at " + Repository.ReleaseTag : "Could not read " + ManifestName + ": " + RequestErrorMessage;
		}
		else
		{
			Repository.ManifestText = Body;
		}

		OnRequestFinished();
	});
}

void FEGitHubRepositoryList::OnRequestFinished()
{
	if (ActiveRequestCount > 0)
		ActiveRequestCount--;

	if (ActiveRequestCount == 0)
		FinishRefresh();
}

void FEGitHubRepositoryList::FinishRefresh()
{
	Repositories.clear();
	for (size_t i = 0; i < RepositoriesBeingLoaded.size(); i++)
	{
		if (RepositoryHasRelease[i])
			Repositories.push_back(RepositoriesBeingLoaded[i]);
	}

	std::sort(Repositories.begin(), Repositories.end(), [](const FEGitHubRepository& First, const FEGitHubRepository& Second) {
		return ToLower(First.Name) < ToLower(Second.Name);
	});

	RepositoriesBeingLoaded.clear();
	RepositoryHasRelease.clear();
	State = ListState::Loaded;
	LastLoadTime = TIME.GetTimeStamp(FE_TIME_RESOLUTION_SECONDS);
	if (OnLoaded)
		OnLoaded();
}

void FEGitHubRepositoryList::FailRefresh(const std::string& Message)
{
	// Callbacks of requests that are still running are ignored.
	RefreshNumber++;
	RepositoriesBeingLoaded.clear();
	RepositoryHasRelease.clear();
	ActiveRequestCount = 0;
	State = ListState::Failed;
	ErrorMessage = Message;
	LOG.Add("FEGitHubRepositoryList::Refresh: " + Message, "FE_EDITOR", FE_LOG_WARNING);
}

bool FEGitHubRepositoryList::WasRefreshed() const
{
	return State != ListState::NotLoaded;
}

bool FEGitHubRepositoryList::IsLoading() const
{
	return State == ListState::Loading;
}

bool FEGitHubRepositoryList::HasFailed() const
{
	return State == ListState::Failed;
}

const std::string& FEGitHubRepositoryList::GetErrorMessage() const
{
	return ErrorMessage;
}

uint64_t FEGitHubRepositoryList::GetLastLoadTime() const
{
	return LastLoadTime;
}

const std::vector<FEGitHubRepository>& FEGitHubRepositoryList::GetRepositories() const
{
	return Repositories;
}
