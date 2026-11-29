#include "FEDownloadManager.h"
#include "FECurlPlugin.h"
using namespace FocalEngine;

// CurlPlugin writes to file with this extension next to the target, and deletes it shortly after request is canceled.
static const std::string PartialFileExtension = ".download";
// Canceled download is reported after that time even if its partial file is still there.
static const uint64_t MaximumCancelWaitInMilliseconds = 5000;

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
	CurlPluginInterface* CurlPlugin = GetCurlPlugin();
	if (CurlPlugin != nullptr)
		CurlPlugin->CancelRequest(Iterator->second.RequestID);
#endif

	Iterator->second.Info.State = FEDownloadState::Canceled;
	Iterator->second.CancelTime = TIME.GetTimeStamp(FE_TIME_RESOLUTION_MILLISECONDS);
}

const FEDownload* FEDownloadManager::GetDownload(const uint64_t DownloadID) const
{
	const auto Iterator = Downloads.find(DownloadID);
	return Iterator != Downloads.end() ? &Iterator->second.Info : nullptr;
}

bool FEDownloadManager::IsPauseSupported() const
{
	return false;
}

bool FEDownloadManager::Pause(const uint64_t DownloadID)
{
	return false;
}

bool FEDownloadManager::Resume(const uint64_t DownloadID)
{
	return false;
}

void FEDownloadManager::Update()
{
	std::vector<DownloadRecord> EndedDownloads;
	for (auto Iterator = Downloads.begin(); Iterator != Downloads.end();)
	{
		const DownloadRecord& Record = Iterator->second;
		// CurlPlugin is done with a canceled download when it deleted the partial file. For a moment after that the file is deleted but still open.
		const std::string PartialFilePath = Record.Info.FilePath + PartialFileExtension;
		const bool bFileInUse = Record.Info.State == FEDownloadState::Canceled && (FILE_SYSTEM.DoesFileExist(PartialFilePath) || FILE_SYSTEM.IsFileInUse(PartialFilePath)) &&
								TIME.GetTimeStamp(FE_TIME_RESOLUTION_MILLISECONDS) - Record.CancelTime < MaximumCancelWaitInMilliseconds;
		if (!IsEnded(Record.Info.State) || bFileInUse)
		{
			Iterator++;
			continue;
		}

		EndedDownloads.push_back(Record);
		Iterator = Downloads.erase(Iterator);
	}

	// Callback can start or cancel downloads, so callbacks are called after the list was walked.
	for (const DownloadRecord& Record : EndedDownloads)
	{
		if (Record.OnFinished)
			Record.OnFinished(Record.Info);
	}
}