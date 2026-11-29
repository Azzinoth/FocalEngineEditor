#pragma once

#include "../FocalEngine/FEngine.h"
#include "../Network/FEDownloadManager.h"
#include "../Network/FEGitHubRepositoryList.h"
using namespace FocalEngine;

struct FEPluginBrowserEntry
{
	std::string RepositoryName;
	std::string RepositoryURL;
	std::string RepositoryDescription;

	std::string ReleaseTag;
	std::string ReleaseURL;
	std::string ReleaseNotes;
	// YYYY-MM-DD
	std::string ReleaseDate;

	// Release asset <RepositoryName>_<Version>.zip, empty if release does not have it.
	std::string ArchiveName;
	std::string ArchiveURL;
	uint64_t ArchiveSize = 0;

	// Manifest is read from repository at release tag, so it is known before archive is downloaded.
	bool bManifestLoaded = false;
	PluginManifest Manifest;

	// Not empty if plugin can not be installed from this release.
	std::string Problem;
};

enum class FEPluginInstallState
{
	Downloading,
	CheckingArchive,
	Downloaded,
	Installing,
	Installed,
	Failed
};

struct FEPluginInstallTask
{
	std::string PluginName;
	// Plugin is already installed, it is replaced with new version.
	bool bUpdate = false;
	std::string ArchiveURL;
	std::string ArchivePath;
	// From the release, 0 if it is not known.
	uint64_t ArchiveSize = 0;
	FEPluginInstallState State = FEPluginInstallState::Downloading;
	// Download of the archive in DOWNLOAD_MANAGER, it has the progress. 0 when archive is not being downloaded.
	uint64_t DownloadID = 0;
	// Content of EngineCommit.txt from archive, empty if archive does not have it.
	std::string EngineCommit;
	std::string ErrorMessage;
};

// Lists plugins that are published as GitHub releases and installs them.
class FEPluginBrowser
{
	SINGLETON_PRIVATE_PART(FEPluginBrowser)

	FEGitHubRepositoryList RepositoryList = FEGitHubRepositoryList("Azzinoth", { "focal-engine", "plugin" });
	std::vector<FEPluginBrowserEntry> Entries;
	// Entries are made of repositories of the list each time it is loaded.
	void UpdateEntries();

	// Callbacks of the current install are ignored after it failed or was canceled.
	uint64_t InstallNumber = 0;
	std::vector<FEPluginInstallTask> InstallTasks;
	bool bWaitingForConfirmation = false;
	std::vector<std::string> InstalledPluginNames;

	void DownloadArchive(size_t TaskIndex);
	void CheckArchive(size_t TaskIndex);
	void OnArchiveChecked();
	void InstallPlugin(size_t TaskIndex);
	// Plugins of current install that are not installed yet are not installed at all.
	void FailInstall(size_t TaskIndex, const std::string& Message);
	void DeleteArchive(const FEPluginInstallTask& Task);
	bool IsPluginInstalled(const FEUUID& PluginID) const;
public:
	SINGLETON_PUBLIC_PART(FEPluginBrowser)

	// Plugins are public repositories of owner that have all required topics and a release.
	void SetSource(const std::string& NewOwner, const std::vector<std::string>& NewRequiredTopics);
	// It has owner and topics, and tells if the list is being loaded or could not be loaded.
	// List of the last successful refresh is kept when the next one fails.
	const FEGitHubRepositoryList& GetRepositoryList() const;

	// Browser needs CurlPlugin, it is installed when editor is configured.
	bool IsAvailable();
	void Refresh();

	const std::vector<FEPluginBrowserEntry>& GetEntries() const;
	const FEPluginBrowserEntry* FindEntry(const FEUUID& PluginID) const;
	const FEPluginBrowserEntry* FindEntryByName(const std::string& RepositoryName) const;

	// Plugins that should be installed together with this one, dependencies first and plugin itself last.
	// OutMissingDependencies gets dependencies that are not installed and are not in the list.
	std::vector<const FEPluginBrowserEntry*> GetInstallOrder(const FEPluginBrowserEntry& Entry, std::vector<FEUUID>& OutMissingDependencies) const;
	// All archives are downloaded first, then plugins are installed in the given order, installed plugins are updated.
	// Plugins are loaded on next start.
	void Install(const std::vector<std::string>& PluginNames);
	bool IsInstalling() const;
	// Some downloaded archive was built with other engine commit, ContinueInstall or CancelInstall should be called.
	bool IsWaitingForConfirmation() const;
	void ContinueInstall();
	void CancelInstall();
	const std::vector<FEPluginInstallTask>& GetInstallTasks() const;
	const FEPluginInstallTask* FindInstallTask(const std::string& PluginName) const;
	const std::vector<std::string>& GetInstalledPluginNames() const;

	static bool IsSameEngineCommit(const std::string& PluginEngineCommit);

	// Compares dot separated numbers, "v" before them is ignored, returns negative, zero or positive value like strcmp.
	static int CompareVersions(const std::string& First, const std::string& Second);
};

#define PLUGIN_BROWSER FEPluginBrowser::GetInstance()
