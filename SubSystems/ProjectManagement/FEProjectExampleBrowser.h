#pragma once

#include "../FocalEngine/FEngine.h"
using namespace FocalEngine;

struct FEProjectExample
{
	std::string RepositoryName;
	std::string RepositoryURL;

	std::string ReleaseTag;
	std::string ReleaseURL;
	// YYYY-MM-DD
	std::string ReleaseDate;

	// Manifest is <RepositoryName>.json of repository at release tag, so it is known before project is downloaded.
	std::string Name;
	std::string Description;
	// Folder of the project inside repository.
	std::string ProjectFolder;
	// In bytes, 0 if manifest does not have it.
	uint64_t DownloadSize = 0;
	std::vector<std::string> PluginNames;

	// Thumbnail.texture of project folder at release tag, nullptr until it is downloaded.
	FETexture* Thumbnail = nullptr;

	// Not empty if example can not be used, for example its manifest was not found.
	std::string Problem;
};

// Lists example projects that are published as GitHub releases, requests are sent through CurlPlugin.
class FEProjectExampleBrowser
{
	SINGLETON_PRIVATE_PART(FEProjectExampleBrowser)

	std::string Owner = "Azzinoth";
	std::vector<std::string> RequiredTopics = { "focal-engine", "project" };

	enum class FEProjectExampleBrowserState
	{
		NotLoaded,
		Loading,
		Loaded,
		Failed
	};

	FEProjectExampleBrowserState State = FEProjectExampleBrowserState::NotLoaded;
	std::string ErrorMessage;
	std::vector<FEProjectExample> Examples;
	uint64_t LastLoadTime = 0;

	// Responses of the current refresh are ignored after next refresh started.
	uint64_t RefreshNumber = 0;
	size_t ActiveRequestCount = 0;
	std::vector<FEProjectExample> ExamplesBeingLoaded;
	// Repositories without release are removed when refresh is finished.
	std::vector<bool> ExampleHasRelease;

	void RequestRepositoryPage(int Page);
	void RequestLatestReleases();
	void RequestManifest(size_t ExampleIndex);
	bool bThumbnailsRequested = false;
	void OnRequestFinished();
	void FinishRefresh();
	void FailRefresh(const std::string& Message);
public:
	SINGLETON_PUBLIC_PART(FEProjectExampleBrowser)

	// Examples are public repositories of owner that have all required topics and a release.
	std::string GetOwner() const;
	std::vector<std::string> GetRequiredTopics() const;

	// Browser needs CurlPlugin, it is installed when editor is configured.
	bool IsAvailable();
	void Refresh();

	bool WasRefreshed() const;
	bool IsLoading() const;
	// List of the last successful refresh is kept when the next one fails.
	bool HasFailed() const;
	std::string GetErrorMessage() const;
	// Seconds since epoch, 0 if list was never loaded.
	uint64_t GetLastLoadTime() const;

	const std::vector<FEProjectExample>& GetExamples() const;
	// Thumbnails are needed only by the project list. They are requested once after a refresh and once after they were released.
	void RequestThumbnails();
	void ReleaseThumbnails();
};

#define PROJECT_EXAMPLE_BROWSER FEProjectExampleBrowser::GetInstance()
