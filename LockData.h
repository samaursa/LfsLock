#pragma once

#include <string>
#include <vector>

/**
 * Represents a Git LFS lock entry
 */
struct FLockInfo
{
public:
	FLockInfo() = default;
	
	FLockInfo(const std::string& InUser, const std::string& InFileName, const std::string& InFilePath)
		: User(InUser)
		, FileName(InFileName) 
		, FilePath(InFilePath)
	{
	}

	/** User who owns the lock */
	std::string User;
	
	/** Base filename without path */
	std::string FileName;
	
	/** Directory path */
	std::string FilePath;

	/** Returns the full file path */
	std::string GetFullPath() const
	{
		if (FilePath.empty())
		{
			return FileName;
		}
		return FilePath + "/" + FileName;
	}

	/** Returns display path for UI */
	std::string GetDisplayPath() const
	{
		return FilePath.empty() ? "." : FilePath;
	}
};

using FLockInfoArray = std::vector<FLockInfo>;