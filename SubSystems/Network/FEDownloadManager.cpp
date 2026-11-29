#include "FEDownloadManager.h"
#include "FECurlPlugin.h"
using namespace FocalEngine;

FEDownloadManager::FEDownloadManager()
{
}

FEDownloadManager::~FEDownloadManager()
{
}

static bool IsEnded(const FEDownloadState State)
{
	return State == FEDownloadState::Finished || State == FEDownloadState::Failed || State == FEDownloadState::Canceled;
}

bool FEDownloadManager::IsAvailable()
{
	return GetCurlPlugin() != nullptr;
}

uint64_t FEDownloadManager::Start(const std::string& URL, const std::string& FilePath, FinishedCallback OnFinished, const uint64_t ExpectedSize)
{
	const uint64_t DownloadID = ++LastDownloadID;
	DownloadRecord& Record = Downloads[DownloadID];
	Record.Info.ID = DownloadID;
	Record.Info.URL = URL;
	Record.Info.FilePath = FilePath;
	Record.Info.TotalBytes = ExpectedSize;
	Record.OnFinished = OnFinished;

	CurlPluginInterface* CurlPlugin = GetCurlPlugin();
	if (CurlPlugin == nullptr)
	{
		Record.Info.State = FEDownloadState::Failed;
		Record.Info.ErrorMessage = "CurlPlugin is not loaded";
		return DownloadID;
	}

#ifdef FE_CURL_PLUGIN_INTERFACE_AVAILABLE
	CurlPluginInterface::Request NewRequest;
	NewRequest.URL = URL;
	NewRequest.UserAgent = "FocalEngineEditor";
	NewRequest.DownloadFilePath = FilePath;
	NewRequest.OnProgress = [this, DownloadID](const uint64_t DownloadedBytes, const uint64_t TotalBytesToDownload, uint64_t, uint64_t) {
		const auto Iterator = Downloads.find(DownloadID);
		if (Iterator == Downloads.end() || IsEnded(Iterator->second.Info.State))
			return;

		Iterator->second.Info.DownloadedBytes = DownloadedBytes;
		if (TotalBytesToDownload > 0)
			Iterator->second.Info.TotalBytes = TotalBytesToDownload;
	};

	Record.RequestID = CurlPlugin->SendRequest(NewRequest, [this, DownloadID](const CurlPluginInterface::Response& Result) {
		const auto Iterator = Downloads.find(DownloadID);
		if (Iterator == Downloads.end() || IsEnded(Iterator->second.Info.State))
			return;

		FEDownload& Info = Iterator->second.Info;
		if (Result.IsSuccessful())
		{
			Info.State = FEDownloadState::Finished;
			return;
		}

		const std::string Reason = Result.bTransferSucceeded ? "HTTP status " + std::to_string(Result.StatusCode) : Result.ErrorMessage;
		Info.State = FEDownloadState::Failed;
		Info.ErrorMessage = "Could not download " + Info.URL + ": " + Reason;
	});
#endif

	return DownloadID;
}

void FEDownloadManager::Cancel(const uint64_t DownloadID)
{
	const auto Iterator = Downloads.find(DownloadID);
	if (Iterator == Downloads.end() || IsEnded(Iterator->second.Info.State))
		return;

#ifdef FE_CURL_PLUGIN_INTERFACE_AVAILABLE
	// File of download is closed and its unfinished part is deleted when CancelRequest returns.
	CurlPluginInterface* CurlPlugin = GetCurlPlugin();
	if (CurlPlugin != nullptr)
		CurlPlugin->CancelRequest(Iterator->second.RequestID);
#endif

	Iterator->second.Info.State = FEDownloadState::Canceled;
}

const FEDownload* FEDownloadManager::GetDownload(const uint64_t DownloadID) const
{
	const auto Iterator = Downloads.find(DownloadID);
	return Iterator != Downloads.end() ? &Iterator->second.Info : nullptr;
}

bool FEDownloadManager::Pause(const uint64_t DownloadID)
{
	const auto Iterator = Downloads.find(DownloadID);
	if (Iterator == Downloads.end() || Iterator->second.Info.State != FEDownloadState::Downloading)
		return false;

#ifdef FE_CURL_PLUGIN_INTERFACE_AVAILABLE
	CurlPluginInterface* CurlPlugin = GetCurlPlugin();
	if (CurlPlugin == nullptr || !CurlPlugin->PauseRequest(Iterator->second.RequestID))
		return false;

	Iterator->second.Info.State = FEDownloadState::Paused;
	return true;
#else
	return false;
#endif
}

bool FEDownloadManager::Resume(const uint64_t DownloadID)
{
	const auto Iterator = Downloads.find(DownloadID);
	if (Iterator == Downloads.end() || Iterator->second.Info.State != FEDownloadState::Paused)
		return false;

#ifdef FE_CURL_PLUGIN_INTERFACE_AVAILABLE
	CurlPluginInterface* CurlPlugin = GetCurlPlugin();
	if (CurlPlugin == nullptr || !CurlPlugin->ResumeRequest(Iterator->second.RequestID))
		return false;

	Iterator->second.Info.State = FEDownloadState::Downloading;
	return true;
#else
	return false;
#endif
}

void FEDownloadManager::Update()
{
	std::vector<DownloadRecord> EndedDownloads;
	for (auto Iterator = Downloads.begin(); Iterator != Downloads.end();)
	{
		if (!IsEnded(Iterator->second.Info.State))
		{
			Iterator++;
			continue;
		}

		EndedDownloads.push_back(Iterator->second);
		Iterator = Downloads.erase(Iterator);
	}

	// Callback can start or cancel downloads, so callbacks are called after the list was walked.
	for (const DownloadRecord& Record : EndedDownloads)
	{
		if (Record.OnFinished)
			Record.OnFinished(Record.Info);
	}
}