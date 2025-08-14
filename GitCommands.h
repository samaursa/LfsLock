#pragma once

#include "LockData.h"
#include <string>
#include <future>
#include <functional>

/**
 * Handles all Git LFS command operations
 */
class FGitCommands
{
public:
	/** Constructor with repository path */
	explicit FGitCommands(const std::string& InRepoPath);

	/** Get current repository path */
	const std::string& GetRepoPath() const { return RepoPath; }
	
	/** Set repository path */
	void SetRepoPath(const std::string& InRepoPath);

	/** Execute git lfs locks command synchronously */
	FLockInfoArray ListLocks();

	/** Execute git lfs unlock command synchronously */
	bool UnlockFile(const std::string& FilePath, std::string& OutErrorMessage);

	/** Execute git lfs unlock --force command synchronously */
	bool ForceUnlockFile(const std::string& FilePath, std::string& OutErrorMessage);

	/** Async version of ListLocks */
	std::future<FLockInfoArray> ListLocksAsync();

	/** Async version of UnlockFile */
	std::future<bool> UnlockFileAsync(const std::string& FilePath, std::function<void(const std::string&)> ErrorCallback = nullptr);

	/** Async version of ForceUnlockFile */
	std::future<bool> ForceUnlockFileAsync(const std::string& FilePath, std::function<void(const std::string&)> ErrorCallback = nullptr);

	/** Check if the current path is a valid Git repository */
	bool IsValidGitRepo() const;

	/** Auto-detect Git repository root from current directory */
	static std::string FindGitRepoRoot();

private:
	/** Repository root path */
	std::string RepoPath;

	/** Execute git command and return output */
	bool ExecuteGitCommand(const std::vector<std::string>& Args, std::string& OutResult, std::string& OutError) const;

	/** Parse git lfs locks output into FLockInfo array */
	FLockInfoArray ParseLocksOutput(const std::string& Output) const;
};