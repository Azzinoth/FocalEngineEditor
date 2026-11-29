#include "FEProjectExampleBrowser.h"
#include "FEProjectManager.h"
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

const FEGitHubRepositoryList& FEProjectExampleBrowser::GetRepositoryList() const
{
	return RepositoryList;
}

bool FEProjectExampleBrowser::IsAvailable()
{
	return GITHUB_CLIENT.IsAvailable();
}

void FEProjectExampleBrowser::Refresh()
{
	RepositoryList.Refresh([this]() { UpdateExamples(); });
}

void FEProjectExampleBrowser::UpdateExamples()
{
	ReleaseThumbnails();
	Examples.clear();
	for (const FEGitHubRepository& Repository : RepositoryList.GetRepositories())
	{
		// Name and description of repository are shown if manifest does not have its own.
		FEProjectExample NewExample;
		NewExample.RepositoryName = Repository.Name;
		NewExample.RepositoryURL = Repository.URL;
		NewExample.Name = Repository.Name;
		NewExample.Description = Repository.Description;
		NewExample.ReleaseTag = Repository.ReleaseTag;
		NewExample.ReleaseURL = Repository.ReleaseURL;
		NewExample.ReleaseDate = Repository.ReleaseDate;

		Json::Value Root;
		if (!Repository.Problem.empty())
		{
			NewExample.Problem = Repository.Problem;
		}
		else if (!Repository.ManifestProblem.empty())
		{
			NewExample.Problem = Repository.ManifestProblem;
		}
		else if (!FEGitHubClient::ParseJson(Repository.ManifestText, Root) || !Root.isObject())
		{
			NewExample.Problem = Repository.Name + ".json in repository is not a valid manifest of an example";
		}
		else
		{
			const std::string NameInManifest = FEGitHubClient::GetJsonString(Root, "Name");
			if (!NameInManifest.empty())
				NewExample.Name = NameInManifest;

			const std::string DescriptionInManifest = FEGitHubClient::GetJsonString(Root, "Description");
			if (!DescriptionInManifest.empty())
				NewExample.Description = DescriptionInManifest;

			NewExample.ProjectFolder = FEGitHubClient::GetJsonString(Root, "ProjectFolder");
			NewExample.DownloadSize = Root["DownloadSize"].isIntegral() ? Root["DownloadSize"].asUInt64() : 0;
			for (const Json::Value& PluginName : Root["Plugins"])
			{
				if (PluginName.isString())
					NewExample.PluginNames.push_back(PluginName.asString());
			}

			if (NewExample.ProjectFolder.empty())
				NewExample.Problem = Repository.Name + ".json has no \"ProjectFolder\"";
		}

		Examples.push_back(NewExample);
	}

	std::sort(Examples.begin(), Examples.end(), [](const FEProjectExample& First, const FEProjectExample& Second) {
		return ToLower(First.Name) < ToLower(Second.Name);
	});

	RequestThumbnails();
}

void FEProjectExampleBrowser::RequestThumbnails()
{
	if (bThumbnailsRequested || RepositoryList.IsLoading())
		return;

	bThumbnailsRequested = true;
	for (const FEProjectExample& Example : Examples)
	{
		if (Example.ProjectFolder.empty() || Example.Thumbnail != nullptr)
			continue;

		// Texture is loaded from a file, the file is needed only until that.
		const std::string FilePath = FILE_SYSTEM.GetCurrentWorkingPath() + "/Resources/.ExampleThumbnail_" + Example.RepositoryName + ".texture";
		const std::string URL = FEGitHubClient::GetRepositoryFileURL(RepositoryList.GetOwner(), Example.RepositoryName, Example.ReleaseTag, Example.ProjectFolder + "/Thumbnail.texture");
		const std::string RepositoryName = Example.RepositoryName;
		const std::string ReleaseTag = Example.ReleaseTag;
		DOWNLOAD_MANAGER.Start(URL, FilePath, [this, RepositoryName, ReleaseTag, FilePath](const FEDownload& Download) {
			if (Download.State != FEDownloadState::Finished)
				return;

			// List could be loaded again while the file was downloaded.
			for (FEProjectExample& Example : Examples)
			{
				if (Example.RepositoryName == RepositoryName && Example.ReleaseTag == ReleaseTag && Example.Thumbnail == nullptr)
					Example.Thumbnail = RESOURCE_MANAGER.LoadFETextureUnmanagedWithNewID(FilePath);
			}

			FILE_SYSTEM.RemoveFile(FilePath);
		});
	}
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
	NewDownload.TemporaryFolder = GetTemporaryFolder(Example.RepositoryName);
	NewDownload.ArchivePath = NewDownload.TemporaryFolder + "/Archive.zip";

	const std::string RepositoryName = Example.RepositoryName;
	const uint64_t Number = NewDownload.Number;
	const std::string TemporaryFolder = NewDownload.TemporaryFolder;
	const std::string DefaultFolder = PROJECT_MANAGER.GetDefaultProjectsFolder();
	if (FILE_SYSTEM.DoesDirectoryExist(NewDownload.TemporaryFolder))
		FILE_SYSTEM.DeleteDirectory(NewDownload.TemporaryFolder);

	if ((!FILE_SYSTEM.DoesDirectoryExist(DefaultFolder) && !FILE_SYSTEM.MakeDirectory(DefaultFolder)) || !FILE_SYSTEM.MakeDirectory(NewDownload.TemporaryFolder))
	{
		FailDownload(RepositoryName, Number, "Could not create folder \"" + NewDownload.TemporaryFolder + "\"");
		return;
	}

	// The whole repository is in one folder inside the archive of the release tag.
	const std::string URL = FEGitHubClient::GetTagArchiveURL(RepositoryList.GetOwner(), RepositoryName, Example.ReleaseTag);
	NewDownload.DownloadID = DOWNLOAD_MANAGER.Start(URL, NewDownload.ArchivePath, [this, RepositoryName, Number, TemporaryFolder](const FEDownload& ArchiveDownload) {
		// Canceled download is already forgotten, only its folder is left. Next download of the repository uses the same folder.
		if (ArchiveDownload.State == FEDownloadState::Canceled)
		{
			if (!IsDownloading(RepositoryName) && FILE_SYSTEM.DoesDirectoryExist(TemporaryFolder))
				FILE_SYSTEM.DeleteDirectory(TemporaryFolder);

			return;
		}

		const auto Iterator = Downloads.find(RepositoryName);
		if (Iterator == Downloads.end() || Iterator->second.Number != Number)
			return;

		Iterator->second.DownloadID = 0;
		if (ArchiveDownload.State != FEDownloadState::Finished)
		{
			FailDownload(RepositoryName, Number, ArchiveDownload.ErrorMessage);
			return;
		}

		UnpackDownload(RepositoryName);
	}, Example.DownloadSize);
}

void FEProjectExampleBrowser::CancelDownload(const std::string& RepositoryName)
{
	const auto Iterator = Downloads.find(RepositoryName);
	if (Iterator == Downloads.end() || Iterator->second.State != FEProjectExampleDownloadState::Downloading)
		return;

	// Temporary folder is deleted when download manager tells that the download is canceled.
	DOWNLOAD_MANAGER.Cancel(Iterator->second.DownloadID);
	Downloads.erase(Iterator);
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