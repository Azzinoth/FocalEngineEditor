#pragma once

#include "../FocalEngine/FEngine.h"
#include "../Network/FEDownloadManager.h"
#include "../Network/FEGitHubRepositoryList.h"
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

enum class FEProjectExampleDownloadState
{
	Downloading,
	Unpacking,
	Finished,
	Failed
};

struct FEProjectExampleDownload
{
	// Callbacks of an older download of the same repository are ignored.
	uint64_t Number = 0;
	std::string RepositoryName;
	std::string ReleaseTag;
	std::string ProjectFolder;

	FEProjectExampleDownloadState State = FEProjectExampleDownloadState::Downloading;
	// Download of the archive in DOWNLOAD_MANAGER, it has the progress. 0 when archive is not being downloaded.
	uint64_t DownloadID = 0;

	// Archive and unpacked files are here until the project is moved to its folder.
	std::string TemporaryFolder;
	std::string ArchivePath;
	// Folder of the project in default projects folder, set when download is finished.
	std::string TargetFolder;
	std::string ErrorMessage;
};

// Lists example projects that are published as GitHub releases and downloads them, requests are sent through CurlPlugin.
class FEProjectExampleBrowser
{
	SINGLETON_PRIVATE_PART(FEProjectExampleBrowser)

	FEGitHubRepositoryList RepositoryList = FEGitHubRepositoryList("Azzinoth", { "focal-engine", "project" });
	std::vector<FEProjectExample> Examples;
	bool bThumbnailsRequested = false;
	// Examples are made of repositories of the list each time it is loaded.
	void UpdateExamples();

	// One download for a repository.
	std::map<std::string, FEProjectExampleDownload> Downloads;
	uint64_t LastDownloadNumber = 0;

	std::string GetTemporaryFolder(const std::string& RepositoryName) const;
	void UnpackDownload(const std::string& RepositoryName);
	void FinishDownload(const std::string& RepositoryName);
	void FailDownload(const std::string& RepositoryName, uint64_t Number, const std::string& Message);
public:
	SINGLETON_PUBLIC_PART(FEProjectExampleBrowser)

	// Examples are public repositories of owner that have all required topics and a release.
	// It has owner and topics, and tells if the list is being loaded or could not be loaded.
	// List of the last successful refresh is kept when the next one fails.
	const FEGitHubRepositoryList& GetRepositoryList() const;

	// Browser needs CurlPlugin, it is installed when editor is configured.
	bool IsAvailable();
	void Refresh();

	const std::vector<FEProjectExample>& GetExamples() const;
	// Thumbnails are needed only by the project list. They are requested once after a refresh and once after they were released.
	void RequestThumbnails();
	void ReleaseThumbnails();

	// Archive of the release tag is downloaded, project folder of it is unpacked to default projects folder and added to the project list.
	void Download(const FEProjectExample& Example);
	// Only while archive is being downloaded.
	void CancelDownload(const std::string& RepositoryName);
	// Last download of that repository, nullptr if there was none.
	const FEProjectExampleDownload* FindDownload(const std::string& RepositoryName) const;
	bool IsDownloading(const std::string& RepositoryName) const;
};

#define PROJECT_EXAMPLE_BROWSER FEProjectExampleBrowser::GetInstance()
