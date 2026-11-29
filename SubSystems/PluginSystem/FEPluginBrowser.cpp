#include "FEPluginBrowser.h"
#include "../FocalEngine/SubSystems/FileSystem/FEZipArchive.h"
using namespace FocalEngine;

FEPluginBrowser::FEPluginBrowser()
{
}

FEPluginBrowser::~FEPluginBrowser()
{
}

static std::string GetVersionFromTag(const std::string& Tag)
{
	if (!Tag.empty() && (Tag[0] == 'v' || Tag[0] == 'V'))
		return Tag.substr(1);

	return Tag;
}

void FEPluginBrowser::SetSource(const std::string& NewOwner, const std::vector<std::string>& NewRequiredTopics)
{
	RepositoryList.SetSource(NewOwner, NewRequiredTopics);
}

const FEGitHubRepositoryList& FEPluginBrowser::GetRepositoryList() const
{
	return RepositoryList;
}

bool FEPluginBrowser::IsAvailable()
{
	return GITHUB_CLIENT.IsAvailable();
}

void FEPluginBrowser::Refresh()
{
	RepositoryList.Refresh([this]() { UpdateEntries(); });
}

void FEPluginBrowser::UpdateEntries()
{
	Entries.clear();
	for (const FEGitHubRepository& Repository : RepositoryList.GetRepositories())
	{
		FEPluginBrowserEntry NewEntry;
		NewEntry.RepositoryName = Repository.Name;
		NewEntry.RepositoryURL = Repository.URL;
		NewEntry.RepositoryDescription = Repository.Description;
		NewEntry.ReleaseTag = Repository.ReleaseTag;
		NewEntry.ReleaseURL = Repository.ReleaseURL;
		NewEntry.ReleaseNotes = Repository.ReleaseNotes;
		NewEntry.ReleaseDate = Repository.ReleaseDate;
		NewEntry.Problem = Repository.Problem;
		if (!Repository.Problem.empty())
		{
			Entries.push_back(NewEntry);
			continue;
		}

		const std::string ExpectedArchiveName = Repository.Name + "_" + GetVersionFromTag(Repository.ReleaseTag) + ".zip";
		for (const FEGitHubReleaseAsset& Asset : Repository.ReleaseAssets)
		{
			if (Asset.Name != ExpectedArchiveName)
				continue;

			NewEntry.ArchiveName = Asset.Name;
			NewEntry.ArchiveURL = Asset.URL;
			NewEntry.ArchiveSize = Asset.Size;
		}

		if (NewEntry.ArchiveName.empty())
			NewEntry.Problem = "Release " + Repository.ReleaseTag + " has no " + ExpectedArchiveName;

		const std::string ManifestName = Repository.Name + ".json";
		std::string ManifestProblem = Repository.ManifestProblem;
		if (ManifestProblem.empty() && !Repository.ReleaseTag.empty())
		{
			if (!PLUGIN_MANAGER.ParseManifestText(Repository.ManifestText, NewEntry.Manifest))
			{
				ManifestProblem = ManifestName + " in repository is not a valid plugin manifest";
			}
			else
			{
				NewEntry.bManifestLoaded = true;
				if (NewEntry.Manifest.Version != GetVersionFromTag(Repository.ReleaseTag))
					ManifestProblem = ManifestName + " has version " + NewEntry.Manifest.Version + ", but release is " + Repository.ReleaseTag;
			}
		}

		// Problem of the release is shown before problem of the manifest.
		if (NewEntry.Problem.empty())
			NewEntry.Problem = ManifestProblem;

		Entries.push_back(NewEntry);
	}
}

const std::vector<FEPluginBrowserEntry>& FEPluginBrowser::GetEntries() const
{
	return Entries;
}

const FEPluginBrowserEntry* FEPluginBrowser::FindEntry(const FEUUID& PluginID) const
{
	for (size_t i = 0; i < Entries.size(); i++)
	{
		if (Entries[i].bManifestLoaded && Entries[i].Manifest.ID == PluginID)
			return &Entries[i];
	}

	return nullptr;
}

int FEPluginBrowser::CompareVersions(const std::string& First, const std::string& Second)
{
	// Text around number in a part, like "v" in "v1" or "-beta", is ignored.
	auto ReadNextNumber = [](const std::string& Version, size_t& Position) -> unsigned long long {
		while (Position < Version.size() && Version[Position] != '.' && !std::isdigit(static_cast<unsigned char>(Version[Position])))
			Position++;

		unsigned long long Value = 0;
		while (Position < Version.size() && std::isdigit(static_cast<unsigned char>(Version[Position])))
		{
			Value = Value * 10 + static_cast<unsigned long long>(Version[Position] - '0');
			Position++;
		}

		while (Position < Version.size() && Version[Position] != '.')
			Position++;

		if (Position < Version.size())
			Position++;

		return Value;
	};

	size_t FirstPosition = 0;
	size_t SecondPosition = 0;
	while (FirstPosition < First.size() || SecondPosition < Second.size())
	{
		const unsigned long long FirstNumber = ReadNextNumber(First, FirstPosition);
		const unsigned long long SecondNumber = ReadNextNumber(Second, SecondPosition);
		if (FirstNumber != SecondNumber)
			return FirstNumber < SecondNumber ? -1 : 1;
	}

	return 0;
}

const FEPluginBrowserEntry* FEPluginBrowser::FindEntryByName(const std::string& RepositoryName) const
{
	for (size_t i = 0; i < Entries.size(); i++)
	{
		if (Entries[i].RepositoryName == RepositoryName)
			return &Entries[i];
	}

	return nullptr;
}

bool FEPluginBrowser::IsPluginInstalled(const FEUUID& PluginID) const
{
	const std::vector<DiscoveredPlugin>& Plugins = PLUGIN_MANAGER.GetDiscoveredPlugins();
	for (size_t i = 0; i < Plugins.size(); i++)
	{
		if (Plugins[i].Manifest.ID == PluginID)
			return true;
	}

	const FEPluginBrowserEntry* Entry = FindEntry(PluginID);
	return Entry != nullptr && std::find(InstalledPluginNames.begin(), InstalledPluginNames.end(), Entry->RepositoryName) != InstalledPluginNames.end();
}

std::vector<const FEPluginBrowserEntry*> FEPluginBrowser::GetInstallOrder(const FEPluginBrowserEntry& Entry, std::vector<FEUUID>& OutMissingDependencies) const
{
	std::vector<const FEPluginBrowserEntry*> Result;
	std::vector<const FEPluginBrowserEntry*> EntriesInProgress;
	OutMissingDependencies.clear();

	std::function<void(const FEPluginBrowserEntry&)> AddWithDependencies = [&](const FEPluginBrowserEntry& CurrentEntry) {
		// Dependency cycle would never end otherwise.
		if (std::find(Result.begin(), Result.end(), &CurrentEntry) != Result.end() || std::find(EntriesInProgress.begin(), EntriesInProgress.end(), &CurrentEntry) != EntriesInProgress.end())
			return;

		EntriesInProgress.push_back(&CurrentEntry);
		for (const FEUUID& DependencyID : CurrentEntry.Manifest.Dependencies)
		{
			if (IsPluginInstalled(DependencyID))
				continue;

			const FEPluginBrowserEntry* Dependency = FindEntry(DependencyID);
			if (Dependency != nullptr)
			{
				AddWithDependencies(*Dependency);
			}
			else if (std::find(OutMissingDependencies.begin(), OutMissingDependencies.end(), DependencyID) == OutMissingDependencies.end())
			{
				OutMissingDependencies.push_back(DependencyID);
			}
		}

		Result.push_back(&CurrentEntry);
	};

	AddWithDependencies(Entry);
	return Result;
}

void FEPluginBrowser::Install(const std::vector<std::string>& PluginNames)
{
	if (IsInstalling() || PluginNames.empty())
		return;

	InstallNumber++;
	InstallTasks.clear();
	bWaitingForConfirmation = false;

	const std::string PluginDirectory = PLUGIN_MANAGER.GetPluginDirectory();
	for (const std::string& PluginName : PluginNames)
	{
		FEPluginInstallTask NewTask;
		NewTask.PluginName = PluginName;
		const FEPluginBrowserEntry* Entry = FindEntryByName(PluginName);
		if (Entry != nullptr && !Entry->ArchiveURL.empty())
		{
			NewTask.bUpdate = Entry->bManifestLoaded && IsPluginInstalled(Entry->Manifest.ID);
			NewTask.ArchiveURL = Entry->ArchiveURL;
			NewTask.ArchiveSize = Entry->ArchiveSize;
			// Same '.' prefix as InstallPluginPackage uses for its temporary folder, plugin manager skips such files and folders.
			NewTask.ArchivePath = PluginDirectory + "/.Downloading_" + Entry->ArchiveName;
		}

		InstallTasks.push_back(NewTask);
	}

	for (size_t i = 0; i < InstallTasks.size(); i++)
	{
		if (InstallTasks[i].ArchiveURL.empty())
		{
			FailInstall(i, "Release archive of " + InstallTasks[i].PluginName + " is not known");
			return;
		}
	}

	if (!FILE_SYSTEM.DoesDirectoryExist(PluginDirectory) && !FILE_SYSTEM.MakeDirectory(PluginDirectory))
	{
		FailInstall(0, "Could not create plugin directory \"" + PluginDirectory + "\"");
		return;
	}

	for (size_t i = 0; i < InstallTasks.size(); i++)
		DownloadArchive(i);
}

void FEPluginBrowser::DownloadArchive(const size_t TaskIndex)
{
	FEPluginInstallTask& Task = InstallTasks[TaskIndex];
	DeleteArchive(Task);
	Task.State = FEPluginInstallState::Downloading;

	const uint64_t CurrentInstall = InstallNumber;
	Task.DownloadID = DOWNLOAD_MANAGER.Start(Task.ArchiveURL, Task.ArchivePath, [this, CurrentInstall, TaskIndex](const FEDownload& Download) {
		if (CurrentInstall != InstallNumber)
			return;

		InstallTasks[TaskIndex].DownloadID = 0;
		if (Download.State != FEDownloadState::Finished)
		{
			FailInstall(TaskIndex, Download.ErrorMessage);
			return;
		}

		CheckArchive(TaskIndex);
	}, Task.ArchiveSize);
}

struct FEArchiveReadResult
{
	bool bSuccess = false;
	std::vector<FEZipArchiveFile> Files;
	std::string ErrorMessage;
};

void FEPluginBrowser::CheckArchive(const size_t TaskIndex)
{
	InstallTasks[TaskIndex].State = FEPluginInstallState::CheckingArchive;
	const uint64_t CurrentInstall = InstallNumber;
	const std::string ArchivePath = InstallTasks[TaskIndex].ArchivePath;
	std::shared_ptr<FEArchiveReadResult> ReadResult = std::make_shared<FEArchiveReadResult>();

	// Whole archive is checked, but only EngineCommit.txt is decompressed, it could be in plugin folder inside archive.
	THREAD_POOL.Execute([ArchivePath, ReadResult](void*, void*) {
		ReadResult->bSuccess = FEZipArchive::ReadFiles(ArchivePath, ReadResult->Files, ReadResult->ErrorMessage, [](const std::string& FileName) {
			const size_t SeparatorPosition = FileName.find('/');
			return FileName == "EngineCommit.txt" || (SeparatorPosition != std::string::npos && FileName.substr(SeparatorPosition + 1) == "EngineCommit.txt");
		});
	}, nullptr, nullptr, [this, CurrentInstall, TaskIndex, ReadResult](void*) {
		if (CurrentInstall != InstallNumber)
			return;

		if (!ReadResult->bSuccess)
		{
			FailInstall(TaskIndex, ReadResult->ErrorMessage);
			return;
		}

		FEPluginInstallTask& Task = InstallTasks[TaskIndex];
		Task.EngineCommit.clear();
		for (const FEZipArchiveFile& File : ReadResult->Files)
		{
			// File in the root of archive is preferred over file in a folder.
			if (!Task.EngineCommit.empty() && File.Name.find('/') != std::string::npos)
				continue;

			Task.EngineCommit.assign(File.Data.begin(), File.Data.end());
			Task.EngineCommit.erase(std::remove_if(Task.EngineCommit.begin(), Task.EngineCommit.end(), [](unsigned char Character) { return std::isspace(Character); }), Task.EngineCommit.end());
		}

		Task.State = FEPluginInstallState::Downloaded;
		OnArchiveChecked();
	});
}

void FEPluginBrowser::OnArchiveChecked()
{
	bool bAllBuiltWithThisEngine = true;
	for (const FEPluginInstallTask& Task : InstallTasks)
	{
		if (Task.State != FEPluginInstallState::Downloaded)
			return;

		if (!IsSameEngineCommit(Task.EngineCommit))
			bAllBuiltWithThisEngine = false;
	}

	if (bAllBuiltWithThisEngine)
	{
		InstallPlugin(0);
	}
	else
	{
		bWaitingForConfirmation = true;
	}
}

void FEPluginBrowser::ContinueInstall()
{
	if (!bWaitingForConfirmation)
		return;

	bWaitingForConfirmation = false;
	InstallPlugin(0);
}

void FEPluginBrowser::CancelInstall()
{
	if (!bWaitingForConfirmation)
		return;

	for (const FEPluginInstallTask& Task : InstallTasks)
		DeleteArchive(Task);

	InstallNumber++;
	InstallTasks.clear();
	bWaitingForConfirmation = false;
}

void FEPluginBrowser::InstallPlugin(const size_t TaskIndex)
{
	if (TaskIndex >= InstallTasks.size())
		return;

	InstallTasks[TaskIndex].State = FEPluginInstallState::Installing;
	const uint64_t CurrentInstall = InstallNumber;
	auto OnFinished = [this, CurrentInstall, TaskIndex](const bool bSucceeded, const std::string& ErrorMessage) {
		if (CurrentInstall != InstallNumber)
			return;

		if (!bSucceeded)
		{
			FailInstall(TaskIndex, ErrorMessage);
			return;
		}

		FEPluginInstallTask& Task = InstallTasks[TaskIndex];
		DeleteArchive(Task);
		Task.State = FEPluginInstallState::Installed;
		// Updated plugin is already in installed plugins, plugin manager knows that its update is pending.
		if (!Task.bUpdate)
			InstalledPluginNames.push_back(Task.PluginName);

		InstallPlugin(TaskIndex + 1);
	};

	if (InstallTasks[TaskIndex].bUpdate)
	{
		PLUGIN_MANAGER.UpdatePluginPackageAsync(InstallTasks[TaskIndex].ArchivePath, OnFinished);
	}
	else
	{
		PLUGIN_MANAGER.InstallPluginPackageAsync(InstallTasks[TaskIndex].ArchivePath, OnFinished);
	}
}

void FEPluginBrowser::FailInstall(const size_t TaskIndex, const std::string& Message)
{
	for (size_t i = 0; i < InstallTasks.size(); i++)
	{
		FEPluginInstallTask& Task = InstallTasks[i];
		if (Task.State == FEPluginInstallState::Installed || Task.State == FEPluginInstallState::Failed)
			continue;

		DOWNLOAD_MANAGER.Cancel(Task.DownloadID);
		Task.DownloadID = 0;
		Task.State = FEPluginInstallState::Failed;
		Task.ErrorMessage = i == TaskIndex ? Message : "Not installed, because " + InstallTasks[TaskIndex].PluginName + " could not be installed";
		DeleteArchive(Task);
	}

	InstallNumber++;
	bWaitingForConfirmation = false;
	LOG.Add("FEPluginBrowser::Install: " + InstallTasks[TaskIndex].PluginName + ": " + Message, "FE_EDITOR", FE_LOG_ERROR);
}

void FEPluginBrowser::DeleteArchive(const FEPluginInstallTask& Task)
{
	if (!Task.ArchivePath.empty() && FILE_SYSTEM.DoesFileExist(Task.ArchivePath))
		FILE_SYSTEM.RemoveFile(Task.ArchivePath);
}

bool FEPluginBrowser::IsInstalling() const
{
	if (bWaitingForConfirmation)
		return true;

	for (const FEPluginInstallTask& Task : InstallTasks)
	{
		if (Task.State != FEPluginInstallState::Installed && Task.State != FEPluginInstallState::Failed)
			return true;
	}

	return false;
}

bool FEPluginBrowser::IsWaitingForConfirmation() const
{
	return bWaitingForConfirmation;
}

const std::vector<FEPluginInstallTask>& FEPluginBrowser::GetInstallTasks() const
{
	return InstallTasks;
}

const FEPluginInstallTask* FEPluginBrowser::FindInstallTask(const std::string& PluginName) const
{
	for (size_t i = 0; i < InstallTasks.size(); i++)
	{
		if (InstallTasks[i].PluginName == PluginName)
			return &InstallTasks[i];
	}

	return nullptr;
}

const std::vector<std::string>& FEPluginBrowser::GetInstalledPluginNames() const
{
	return InstalledPluginNames;
}

bool FEPluginBrowser::IsSameEngineCommit(const std::string& PluginEngineCommit)
{
	// Engine knows only short hash of its commit, EngineCommit.txt has full hash.
	const std::string EngineCommitHash = ENGINE.GetEngineCommitHash();
	return !EngineCommitHash.empty() && PluginEngineCommit.rfind(EngineCommitHash, 0) == 0;
}
