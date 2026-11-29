#pragma once

#include "FEGitHubClient.h"

struct FEGitHubReleaseAsset
{
	std::string Name;
	std::string URL;
	uint64_t Size = 0;
};

// Repository with its latest release.
struct FEGitHubRepository
{
	std::string Name;
	std::string URL;
	std::string Description;

	std::string ReleaseTag;
	std::string ReleaseURL;
	std::string ReleaseNotes;
	// YYYY-MM-DD
	std::string ReleaseDate;
	std::vector<FEGitHubReleaseAsset> ReleaseAssets;
	// Not empty if release could not be read, release and manifest are not known then.
	std::string Problem;

	// Text of <Name>.json of repository at release tag, so it is known before anything of the release is downloaded.
	std::string ManifestText;
	// Not empty if manifest could not be read.
	std::string ManifestProblem;
};

// List of public repositories of owner that have all required topics and a release. Forks are not listed.
// Requests of a list use its address, so list should not be copied or moved.
class FEGitHubRepositoryList
{
	std::string Owner;
	std::vector<std::string> RequiredTopics;

	enum class ListState
	{
		NotLoaded,
		Loading,
		Loaded,
		Failed
	};

	ListState State = ListState::NotLoaded;
	std::string ErrorMessage;
	std::vector<FEGitHubRepository> Repositories;
	uint64_t LastLoadTime = 0;
	std::function<void()> OnLoaded;

	// Responses of the current refresh are ignored after next refresh started.
	uint64_t RefreshNumber = 0;
	size_t ActiveRequestCount = 0;
	std::vector<FEGitHubRepository> RepositoriesBeingLoaded;
	// Repositories without release are removed when refresh is finished.
	std::vector<bool> RepositoryHasRelease;

	void RequestRepositoryPage(int Page);
	void RequestLatestReleases();
	void RequestManifest(size_t RepositoryIndex);
	void OnRequestFinished();
	void FinishRefresh();
	void FailRefresh(const std::string& Message);
public:
	FEGitHubRepositoryList(const std::string& Owner, const std::vector<std::string>& RequiredTopics);

	void SetSource(const std::string& NewOwner, const std::vector<std::string>& NewRequiredTopics);
	const std::string& GetOwner() const;
	const std::vector<std::string>& GetRequiredTopics() const;

	// OnLoadedCallback is called when the new list is ready, it is not called if refresh fails.
	void Refresh(std::function<void()> OnLoadedCallback);

	bool WasRefreshed() const;
	bool IsLoading() const;
	// List of the last successful refresh is kept when the next one fails.
	bool HasFailed() const;
	const std::string& GetErrorMessage() const;
	// Seconds since epoch, 0 if list was never loaded.
	uint64_t GetLastLoadTime() const;

	// Sorted by name.
	const std::vector<FEGitHubRepository>& GetRepositories() const;
};
