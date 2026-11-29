#include "FEProjectExampleBrowser.h"
#include "FEProjectManager.h"
#include "../PluginSystem/FEPluginBrowser.h"
#include "../FocalEngine/SubSystems/FileSystem/FEZipArchive.h"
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

std::string FEProjectExampleBrowser::GetTemporaryFolder(const std::string& RepositoryName) const
{
	// Project list looks for projects only in folders of the default folder itself, so a project inside this folder is not listed.
	return PROJECT_MANAGER.GetDefaultProjectsFolder() + "/.Downloading_" + RepositoryName;
}

const FEProjectExampleDownload* FEProjectExampleBrowser::FindDownload(const std::string& RepositoryName) const
{
	const auto Iterator = Downloads.find(RepositoryName);
	return Iterator != Downloads.end() ? &Iterator->second : nullptr;
}

bool FEProjectExampleBrowser::IsDownloading(const std::string& RepositoryName) const
{
	const FEProjectExampleDownload* Download = FindDownload(RepositoryName);
	return Download != nullptr && (Download->State == FEProjectExampleDownloadState::Downloading || Download->State == FEProjectExampleDownloadState::Unpacking);
}

void FEProjectExampleBrowser::Download(const FEProjectExample& Example)
{
	if (IsDownloading(Example.RepositoryName) || !Example.Problem.empty())
		return;

	FEProjectExampleDownload& NewDownload = Downloads[Example.RepositoryName];
	NewDownload = FEProjectExampleDownload();
	NewDownload.Number = ++LastDownloadNumber;
	NewDownload.RepositoryName = Example.RepositoryName;
	NewDownload.ReleaseTag = Example.ReleaseTag;
	NewDownload.ProjectFolder = Example.ProjectFolder;
	NewDownload.TotalBytes = Example.DownloadSize;
	NewDownload.TemporaryFolder = GetTemporaryFolder(Example.RepositoryName);
	NewDownload.ArchivePath = NewDownload.TemporaryFolder + "/Archive.zip";

	const std::string RepositoryName = Example.RepositoryName;
	const uint64_t Number = NewDownload.Number;
	const std::string DefaultFolder = PROJECT_MANAGER.GetDefaultProjectsFolder();
	FoldersToDelete.erase(std::remove(FoldersToDelete.begin(), FoldersToDelete.end(), NewDownload.TemporaryFolder), FoldersToDelete.end());
	if (FILE_SYSTEM.DoesDirectoryExist(NewDownload.TemporaryFolder))
		FILE_SYSTEM.DeleteDirectory(NewDownload.TemporaryFolder);

	if ((!FILE_SYSTEM.DoesDirectoryExist(DefaultFolder) && !FILE_SYSTEM.MakeDirectory(DefaultFolder)) || !FILE_SYSTEM.MakeDirectory(NewDownload.TemporaryFolder))
	{
		FailDownload(RepositoryName, Number, "Could not create folder \"" + NewDownload.TemporaryFolder + "\"");
		return;
	}

	// Archive that GitHub makes of the release tag, the whole repository is in one folder inside it.
	const std::string URL = "https://github.com/" + Owner + "/" + RepositoryName + "/archive/refs/tags/" + EncodeURLPath(Example.ReleaseTag) + ".zip";
	const uint64_t RequestID = PLUGIN_BROWSER.DownloadFile(URL, NewDownload.ArchivePath, [this, RepositoryName, Number](const uint64_t DownloadedBytes, const uint64_t TotalBytes) {
		const auto Iterator = Downloads.find(RepositoryName);
		if (Iterator == Downloads.end() || Iterator->second.Number != Number)
			return;

		Iterator->second.DownloadedBytes = DownloadedBytes;
		if (TotalBytes > 0)
			Iterator->second.TotalBytes = TotalBytes;
	}, [this, RepositoryName, Number](const std::string& DownloadErrorMessage) {
		const auto Iterator = Downloads.find(RepositoryName);
		if (Iterator == Downloads.end() || Iterator->second.Number != Number)
			return;

		Iterator->second.RequestID = 0;
		if (!DownloadErrorMessage.empty())
		{
			FailDownload(RepositoryName, Number, DownloadErrorMessage);
			return;
		}

		UnpackDownload(RepositoryName);
	});

	// Download could have failed already.
	const auto Iterator = Downloads.find(RepositoryName);
	if (Iterator != Downloads.end() && Iterator->second.Number == Number && Iterator->second.State == FEProjectExampleDownloadState::Downloading)
		Iterator->second.RequestID = RequestID;
}

void FEProjectExampleBrowser::CancelDownload(const std::string& RepositoryName)
{
	const auto Iterator = Downloads.find(RepositoryName);
	if (Iterator == Downloads.end() || Iterator->second.State != FEProjectExampleDownloadState::Downloading)
		return;

	PLUGIN_BROWSER.CancelRequest(Iterator->second.RequestID);
	// File of a cancelled request stays open for a short time, so its folder is deleted later.
	FoldersToDelete.push_back(Iterator->second.TemporaryFolder);
	LastDeleteTime = TIME.GetTimeStamp(FE_TIME_RESOLUTION_SECONDS);
	Downloads.erase(Iterator);
}

void FEProjectExampleBrowser::Update()
{
	// One try in a second, a try in every frame would fill the log while a file is still open.
	const uint64_t CurrentTime = TIME.GetTimeStamp(FE_TIME_RESOLUTION_SECONDS);
	if (FoldersToDelete.empty() || CurrentTime == LastDeleteTime)
		return;

	LastDeleteTime = CurrentTime;
	for (size_t i = FoldersToDelete.size(); i-- > 0;)
	{
		if (!FILE_SYSTEM.DoesDirectoryExist(FoldersToDelete[i]) || FILE_SYSTEM.DeleteDirectory(FoldersToDelete[i]))
			FoldersToDelete.erase(FoldersToDelete.begin() + i);
	}
}

void FEProjectExampleBrowser::FailDownload(const std::string& RepositoryName, const uint64_t Number, const std::string& Message)
{
	const auto Iterator = Downloads.find(RepositoryName);
	if (Iterator == Downloads.end() || Iterator->second.Number != Number)
		return;

	Iterator->second.State = FEProjectExampleDownloadState::Failed;
	Iterator->second.ErrorMessage = Message;
	if (FILE_SYSTEM.DoesDirectoryExist(Iterator->second.TemporaryFolder))
		FILE_SYSTEM.DeleteDirectory(Iterator->second.TemporaryFolder);

	LOG.Add("FEProjectExampleBrowser::Download: " + RepositoryName + ": " + Message, "FE_EDITOR", FE_LOG_ERROR);
}

struct FEProjectExampleUnpackResult
{
	bool bSuccess = false;
	std::string ErrorMessage;
};

// Runs on a worker thread. Files of project folder of the archive are written to OutputFolder.
static void UnpackProject(const std::string& ArchivePath, const std::string& ProjectFolder, const std::string& OutputFolder, FEProjectExampleUnpackResult& Result)
{
	// Name of a file in the archive is "<folder of repository>/<project folder>/<path in project>".
	const std::string FolderInRepository = ProjectFolder == "." ? "" : ProjectFolder + "/";
	const auto GetPathInProject = [&FolderInRepository](const std::string& Name) -> std::string {
		const size_t RepositoryEnd = Name.find('/');
		if (RepositoryEnd == std::string::npos || Name.back() == '/' || Name.compare(RepositoryEnd + 1, FolderInRepository.size(), FolderInRepository) != 0)
			return "";

		return Name.substr(RepositoryEnd + 1 + FolderInRepository.size());
	};

	std::vector<FEZipArchiveFile> Files;
	if (!FEZipArchive::ReadFiles(ArchivePath, Files, Result.ErrorMessage, [&GetPathInProject](const std::string& Name) { return !GetPathInProject(Name).empty(); }))
		return;

	bool bHasProjectFile = false;
	for (const FEZipArchiveFile& File : Files)
	{
		const std::string PathInProject = GetPathInProject(File.Name);
		// Path from an archive is not trusted, a file is never written outside of the output folder.
		if (PathInProject.find("..") != std::string::npos || PathInProject.find_first_of("\\:") != std::string::npos || PathInProject[0] == '/')
		{
			Result.ErrorMessage = "Archive has a file with unsafe path \"" + File.Name + "\"";
			return;
		}

		if (PathInProject == "Project.txt")
			bHasProjectFile = true;

		std::string Folder = OutputFolder;
		size_t PartStart = 0;
		for (size_t PartEnd = PathInProject.find('/'); PartEnd != std::string::npos; PartEnd = PathInProject.find('/', PartStart))
		{
			Folder += "/" + PathInProject.substr(PartStart, PartEnd - PartStart);
			PartStart = PartEnd + 1;
			if (!FILE_SYSTEM.DoesDirectoryExist(Folder) && !FILE_SYSTEM.MakeDirectory(Folder))
			{
				Result.ErrorMessage = "Could not create folder \"" + Folder + "\"";
				return;
			}
		}

		std::ofstream Output(OutputFolder + "/" + PathInProject, std::ios::binary);
		Output.write(reinterpret_cast<const char*>(File.Data.data()), static_cast<std::streamsize>(File.Data.size()));
		if (!Output)
		{
			Result.ErrorMessage = "Could not write \"" + OutputFolder + "/" + PathInProject + "\"";
			return;
		}
	}

	if (!bHasProjectFile)
	{
		Result.ErrorMessage = "Folder \"" + ProjectFolder + "\" of the archive is not a project";
		return;
	}

	Result.bSuccess = true;
}

void FEProjectExampleBrowser::UnpackDownload(const std::string& RepositoryName)
{
	FEProjectExampleDownload& Download = Downloads[RepositoryName];
	Download.State = FEProjectExampleDownloadState::Unpacking;

	const uint64_t Number = Download.Number;
	const std::string ArchivePath = Download.ArchivePath;
	const std::string ProjectFolder = Download.ProjectFolder;
	const std::string OutputFolder = Download.TemporaryFolder + "/Project";
	if (!FILE_SYSTEM.MakeDirectory(OutputFolder))
	{
		FailDownload(RepositoryName, Number, "Could not create folder \"" + OutputFolder + "\"");
		return;
	}

	std::shared_ptr<FEProjectExampleUnpackResult> Result = std::make_shared<FEProjectExampleUnpackResult>();
	THREAD_POOL.Execute([ArchivePath, ProjectFolder, OutputFolder, Result](void*, void*) {
		UnpackProject(ArchivePath, ProjectFolder, OutputFolder, *Result);
	}, nullptr, nullptr, [this, RepositoryName, Number, Result](void*) {
		const auto Iterator = Downloads.find(RepositoryName);
		if (Iterator == Downloads.end() || Iterator->second.Number != Number)
			return;

		if (!Result->bSuccess)
		{
			FailDownload(RepositoryName, Number, Result->ErrorMessage);
			return;
		}

		FinishDownload(RepositoryName);
	});
}

void FEProjectExampleBrowser::FinishDownload(const std::string& RepositoryName)
{
	FEProjectExampleDownload& Download = Downloads[RepositoryName];

	// Folder of the project has the name it has in repository, with a number if such folder is already there.
	std::string FolderName = FILE_SYSTEM.GetFileName(Download.ProjectFolder);
	if (FolderName.empty() || FolderName == "." || FolderName == "..")
		FolderName = RepositoryName;

	const std::string DefaultFolder = PROJECT_MANAGER.GetDefaultProjectsFolder();
	std::string TargetFolder = DefaultFolder + "/" + FolderName;
	for (int i = 2; FILE_SYSTEM.DoesDirectoryExist(TargetFolder); i++)
		TargetFolder = DefaultFolder + "/" + FolderName + " " + std::to_string(i);

	if (!FILE_SYSTEM.RenameDirectory(Download.TemporaryFolder + "/Project", TargetFolder))
	{
		FailDownload(RepositoryName, Download.Number, "Could not move the project to \"" + TargetFolder + "\"");
		return;
	}

	FILE_SYSTEM.DeleteDirectory(Download.TemporaryFolder);
	FEProjectInfo* Project = PROJECT_MANAGER.AddToProjectList(TargetFolder);
	if (Project == nullptr)
	{
		FailDownload(RepositoryName, Download.Number, "\"" + TargetFolder + "\" could not be added to the project list");
		return;
	}

	PROJECT_MANAGER.SetProjectExample(Project, RepositoryName, Download.ReleaseTag);
	Download.TargetFolder = TargetFolder;
	Download.State = FEProjectExampleDownloadState::Finished;
}