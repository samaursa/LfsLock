#include "GitCommands.h"
#include <cstdlib>
#include <sstream>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>

FGitCommands::FGitCommands(const std::string& InRepoPath)
	: RepoPath(InRepoPath)
{
}

void FGitCommands::SetRepoPath(const std::string& InRepoPath)
{
	RepoPath = InRepoPath;
}

FLockInfoArray FGitCommands::ListLocks()
{
	std::string Result, Error;
	if (!ExecuteGitCommand({"lfs", "locks"}, Result, Error))
	{
		return {};
	}
	
	return ParseLocksOutput(Result);
}

bool FGitCommands::UnlockFile(const std::string& FilePath, std::string& OutErrorMessage)
{
	std::string Result;
	return ExecuteGitCommand({"lfs", "unlock", FilePath}, Result, OutErrorMessage);
}

bool FGitCommands::ForceUnlockFile(const std::string& FilePath, std::string& OutErrorMessage)
{
	std::string Result;
	return ExecuteGitCommand({"lfs", "unlock", "--force", FilePath}, Result, OutErrorMessage);
}

std::future<FLockInfoArray> FGitCommands::ListLocksAsync()
{
	return std::async(std::launch::async, [this]()
	{
		return ListLocks();
	});
}

std::future<bool> FGitCommands::UnlockFileAsync(const std::string& FilePath, std::function<void(const std::string&)> ErrorCallback)
{
	return std::async(std::launch::async, [this, FilePath, ErrorCallback]()
	{
		std::string ErrorMessage;
		bool bSuccess = UnlockFile(FilePath, ErrorMessage);
		if (!bSuccess && ErrorCallback)
		{
			ErrorCallback(ErrorMessage);
		}
		return bSuccess;
	});
}

std::future<bool> FGitCommands::ForceUnlockFileAsync(const std::string& FilePath, std::function<void(const std::string&)> ErrorCallback)
{
	return std::async(std::launch::async, [this, FilePath, ErrorCallback]()
	{
		std::string ErrorMessage;
		bool bSuccess = ForceUnlockFile(FilePath, ErrorMessage);
		if (!bSuccess && ErrorCallback)
		{
			ErrorCallback(ErrorMessage);
		}
		return bSuccess;
	});
}

bool FGitCommands::IsValidGitRepo() const
{
	std::filesystem::path GitPath = std::filesystem::path(RepoPath) / ".git";
	return std::filesystem::exists(GitPath);
}

std::string FGitCommands::FindGitRepoRoot()
{
	std::filesystem::path CurrentPath = std::filesystem::current_path();
	
	while (!CurrentPath.empty() && CurrentPath != CurrentPath.root_path())
	{
		std::filesystem::path GitPath = CurrentPath / ".git";
		if (std::filesystem::exists(GitPath))
		{
			return CurrentPath.string();
		}
		CurrentPath = CurrentPath.parent_path();
	}
	
	return "";
}

bool FGitCommands::ExecuteGitCommand(const std::vector<std::string>& Args, std::string& OutResult, std::string& OutError) const
{
	// Build git command
	std::stringstream CommandStream;
	CommandStream << "cd \"" << RepoPath << "\" && git";
	
	for (const auto& Arg : Args)
	{
		CommandStream << " " << Arg;
	}
	
	CommandStream << " 2>&1"; // Redirect stderr to stdout
	
	std::string Command = CommandStream.str();
	
	// Execute command
	std::unique_ptr<FILE, decltype(&pclose)> Pipe(popen(Command.c_str(), "r"), pclose);
	if (!Pipe)
	{
		OutError = "Failed to execute git command";
		return false;
	}
	
	// Read output
	char Buffer[256];
	std::stringstream ResultStream;
	while (fgets(Buffer, sizeof(Buffer), Pipe.get()) != nullptr)
	{
		ResultStream << Buffer;
	}
	
	int ExitCode = pclose(Pipe.release());
	std::string Output = ResultStream.str();
	
	if (ExitCode == 0)
	{
		OutResult = Output;
		return true;
	}
	else
	{
		OutError = Output;
		return false;
	}
}

FLockInfoArray FGitCommands::ParseLocksOutput(const std::string& Output) const
{
	FLockInfoArray Locks;
	std::istringstream Stream(Output);
	std::string Line;
	
	while (std::getline(Stream, Line))
	{
		if (Line.empty())
		{
			continue;
		}
		
		// Parse line format: "path/to/file.ext username ID:lockid"
		std::istringstream LineStream(Line);
		std::string FilePath, User;
		
		if (LineStream >> FilePath >> User)
		{
			// Extract filename from path
			std::filesystem::path Path(FilePath);
			std::string FileName = Path.filename().string();
			std::string DirectoryPath = Path.parent_path().string();
			
			Locks.emplace_back(User, FileName, DirectoryPath);
		}
	}
	
	return Locks;
}