#pragma once

#include "../FocalEngine/FEngine.h"
using namespace FocalEngine;

enum class FEDownloadState
{
	Downloading,
	Paused,
	Finished,
	Failed,
	Canceled
};

struct FEDownload
{
	uint64_t ID = 0;
	std::string URL;
	std::string FilePath;

	FEDownloadState State = FEDownloadState::Downloading;
	uint64_t DownloadedBytes = 0;
	// 0 while it is not known.
	uint64_t TotalBytes = 0;
	// Only for a failed download.
	std::string ErrorMessage;
};

// Downloads files through CurlPlugin. Functions should be called on the main thread, callbacks are called on it.
class FEDownloadManager
{
	SINGLETON_PRIVATE_PART(FEDownloadManager)

	struct DownloadRecord
	{
		FEDownload Info;
		uint64_t RequestID = 0;
		std::function<void(const FEDownload& Download)> OnFinished;
	};

	std::map<uint64_t, DownloadRecord> Downloads;
	uint64_t LastDownloadID = 0;
public:
	SINGLETON_PUBLIC_PART(FEDownloadManager)

	bool IsAvailable();

	using FinishedCallback = std::function<void(const FEDownload& Download)>;
	// File is created only if download succeeded, a file that is already there is replaced then. Download has no time limit.
	// ExpectedSize is total size of download until server tells it, some servers never do.
	// OnFinished is called once for every download, when it is finished, failed or canceled, and never from inside this function.
	// File of download is not in use when OnFinished is called.
	uint64_t Start(const std::string& URL, const std::string& FilePath, FinishedCallback OnFinished, uint64_t ExpectedSize = 0);
	void Cancel(uint64_t DownloadID);
	// nullptr if OnFinished of download was already called.
	const FEDownload* GetDownload(uint64_t DownloadID) const;

	// Paused download keeps its connection open, server could close it after a while, download fails then.
	// Pause returns false if download is not being downloaded, Resume if it is not paused.
	bool Pause(uint64_t DownloadID);
	bool Resume(uint64_t DownloadID);

	// Should be called every frame.
	void Update();
};

#define DOWNLOAD_MANAGER FEDownloadManager::GetInstance()