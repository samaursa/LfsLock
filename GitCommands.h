#pragma once

#include "LockData.h"
#include "LoggingSystem.h"
#include <string>
#include <future>
#include <functional>
#include <chrono>
#include <atomic>
#include <memory>

/**
 * Result structure for Git command execution
 */
struct FGitCommandResult
{
	bool bSuccess = false;
	std::string Output;
	std::string ErrorMessage;
	int ExitCode = -1;
	std::chrono::milliseconds ExecutionTime{0};
	std::string DetailedDiagnostics; // Additional diagnostic information
};

/**
 * Configuration for async operations
 */
struct FAsyncConfig
{
	std::chrono::milliseconds Timeout{30000}; // 30 seconds default
	bool bCancellable = true;
};

/**
 * Handles all Git LFS command operations with comprehensive error handling and async support
 */
class FGitCommands
{
public:
	/** Constructor with repository path */
	explicit FGitCommands(const std::string& InRepoPath);

	/** Destructor - cancels any pending operations */
	~FGitCommands();

	/** Get current repository path */
	const std::string& GetRepoPath() const { return RepoPath; }
	
	/** Set repository path */
	void SetRepoPath(const std::string& InRepoPath);

	/** Execute git lfs locks command synchronously */
	FLockInfoArray ListLocks();

	/** Execute git lfs locks command synchronously with detailed result */
	FGitCommandResult ListLocksDetailed();

	/** Execute git lfs unlock command synchronously */
	bool UnlockFile(const std::string& FilePath, std::string& OutErrorMessage);

	/** Execute git lfs unlock --force command synchronously */
	bool ForceUnlockFile(const std::string& FilePath, std::string& OutErrorMessage);

	/** Async version of ListLocks with timeout and cancellation support */
	std::future<FLockInfoArray> ListLocksAsync(const FAsyncConfig& Config = {}, 
		std::function<void()> CompletionCallback = nullptr);

	/** Async version of UnlockFile with timeout and cancellation support */
	std::future<bool> UnlockFileAsync(const std::string& FilePath, 
		std::function<void(const std::string&)> ErrorCallback = nullptr,
		const FAsyncConfig& Config = {},
		std::function<void()> CompletionCallback = nullptr);

	/** Async version of ForceUnlockFile with timeout and cancellation support */
	std::future<bool> ForceUnlockFileAsync(const std::string& FilePath, 
		std::function<void(const std::string&)> ErrorCallback = nullptr,
		const FAsyncConfig& Config = {},
		std::function<void()> CompletionCallback = nullptr);

	/** Check if the current path is a valid Git repository */
	bool IsValidGitRepo() const;

	/** Check if Git is available on the system */
	bool IsGitAvailable() const;

	/** Check if Git LFS is installed and available */
	bool IsGitLfsAvailable() const;

	/** Check if the repository has Git LFS initialized */
	bool IsGitLfsInitialized() const;

	/** Validate repository and Git LFS setup with detailed diagnostics */
	FGitCommandResult ValidateRepository() const;

	/** Auto-detect Git repository root from current directory */
	static std::string FindGitRepoRoot();

	/** Cancel all pending async operations */
	void CancelAllOperations();

	/** Get the number of active async operations */
	size_t GetActiveOperationCount() const;

protected:
	/** Execute git command with comprehensive error handling and timeout */
	FGitCommandResult ExecuteGitCommandDetailed(const std::vector<std::string>& Args, 
		std::chrono::milliseconds Timeout = std::chrono::milliseconds{30000}) const;

	/** Parse git lfs locks output into FLockInfo array */
	FLockInfoArray ParseLocksOutput(const std::string& Output) const;

	/** Validate and sanitize file path for Git operations */
	bool ValidateFilePath(const std::string& FilePath, std::string& OutErrorMessage) const;

	/** Execute command with timeout support */
	FGitCommandResult ExecuteCommandWithTimeout(const std::string& Command, 
		std::chrono::milliseconds Timeout,
		const std::shared_ptr<std::atomic<bool>>& CancelToken) const;

	/** Check if a command exists on the system */
	bool IsCommandAvailable(const std::string& Command) const;

	/** Get Git version information */
	std::string GetGitVersion() const;

	/** Get Git LFS version information */
	std::string GetGitLfsVersion() const;

private:
	/** Repository root path */
	std::string RepoPath;

	/** Cancellation token for async operations */
	std::shared_ptr<std::atomic<bool>> CancellationToken;

	/** Counter for active operations */
	mutable std::atomic<size_t> ActiveOperations{0};

	/** Execute git command and return output (legacy method) */
	bool ExecuteGitCommand(const std::vector<std::string>& Args, std::string& OutResult, std::string& OutError) const;

public:
	/** Enhanced error analysis methods - public for testing */
	std::string CreateDetailedErrorMessage(const std::string& Operation, const std::string& FilePath, const FGitCommandResult& Result) const;
	std::string AnalyzeUnlockError(const FGitCommandResult& Result, const std::string& FilePath, bool bForceUnlock) const;
	std::string GetLockOwnerInfo(const std::string& FilePath) const;
	
	/** Special handling for Git LFS force unlock success detection */
	void HandleGitLfsForceUnlockResult(FGitCommandResult& Result) const;
};