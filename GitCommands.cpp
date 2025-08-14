#include "GitCommands.h"
#include "LoggingSystem.h"
#include <cstdlib>
#include <sstream>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <thread>
#include <regex>
#include <algorithm>

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#define popen _popen
#define pclose _pclose
#else
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#endif

FGitCommands::FGitCommands(const std::string& InRepoPath)
	: RepoPath(InRepoPath)
	, CancellationToken(std::make_shared<std::atomic<bool>>(false))
{
}

FGitCommands::~FGitCommands()
{
	CancelAllOperations();

	// Wait for active operations to complete (with timeout)
	auto StartTime = std::chrono::steady_clock::now();
	const auto MaxWaitTime = std::chrono::seconds(5);

	while (ActiveOperations.load() > 0)
	{
		if (std::chrono::steady_clock::now() - StartTime > MaxWaitTime)
		{
			break; // Force exit after timeout
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
}

void FGitCommands::SetRepoPath(const std::string& InRepoPath)
{
	RepoPath = InRepoPath;
}

FLockInfoArray FGitCommands::ListLocks()
{
	FGitCommandResult Result = ListLocksDetailed();
	if (!Result.bSuccess)
	{
		return {};
	}

	return ParseLocksOutput(Result.Output);
}

FGitCommandResult FGitCommands::ListLocksDetailed()
{
	LOG_INFO("Listing Git LFS locks", "Git");
	FGitCommandResult Result = ExecuteGitCommandDetailed({"lfs", "locks"});

	if (Result.bSuccess)
	{
		LOG_SUCCESS("Successfully retrieved lock list", "Git");
		GLoggingSystem->LogGitCommand("git lfs locks", true, Result.ExecutionTime, Result.Output);
	}
	else
	{
		LOG_ERROR("Failed to list locks", "Git", Result.ErrorMessage);
		GLoggingSystem->LogGitCommand("git lfs locks", false, Result.ExecutionTime, "", Result.ErrorMessage);

		// Provide user guidance based on error type
		if (Result.ErrorMessage.find("not a git repository") != std::string::npos)
		{
			LOG_WARNING(GLoggingSystem->CreateGuidanceMessage("not_git_repo"), "Guidance");
		}
		else if (Result.ErrorMessage.find("git-lfs") != std::string::npos)
		{
			LOG_WARNING(GLoggingSystem->CreateGuidanceMessage("git_lfs_not_found"), "Guidance");
		}
	}

	return Result;
}

bool FGitCommands::UnlockFile(const std::string& FilePath, std::string& OutErrorMessage)
{
	LOG_INFO("Unlocking file: " + FilePath, "Git");

	if (!ValidateFilePath(FilePath, OutErrorMessage))
	{
		LOG_ERROR("File validation failed for unlock", "Git", OutErrorMessage);
		return false;
	}

	FGitCommandResult Result = ExecuteGitCommandDetailed({"lfs", "unlock", FilePath});

	// Enhanced error message with detailed diagnostics
	if (!Result.bSuccess)
	{
		OutErrorMessage = CreateDetailedErrorMessage("unlock", FilePath, Result);
	}
	else
	{
		OutErrorMessage = Result.ErrorMessage;
	}

	GLoggingSystem->LogGitCommand("git lfs unlock " + FilePath, Result.bSuccess, Result.ExecutionTime,
		Result.Output, Result.ErrorMessage);

	if (Result.bSuccess)
	{
		LOG_SUCCESS("Successfully unlocked file: " + FilePath, "Git");
		GLoggingSystem->LogOperationResult("Unlock " + FilePath, true);
	}
	else
	{
		LOG_ERROR("Failed to unlock file: " + FilePath, "Git", OutErrorMessage);
		GLoggingSystem->LogOperationResult("Unlock " + FilePath, false, OutErrorMessage);

		// Provide enhanced user guidance based on error analysis
		std::string GuidanceMessage = AnalyzeUnlockError(Result, FilePath, false);
		if (!GuidanceMessage.empty())
		{
			LOG_WARNING(GuidanceMessage, "Guidance");
		}
	}

	return Result.bSuccess;
}

bool FGitCommands::ForceUnlockFile(const std::string& FilePath, std::string& OutErrorMessage)
{
	LOG_INFO("Force unlocking file: " + FilePath, "Git");

	if (!ValidateFilePath(FilePath, OutErrorMessage))
	{
		LOG_ERROR("File validation failed for force unlock", "Git", OutErrorMessage);
		return false;
	}

	FGitCommandResult Result = ExecuteGitCommandDetailed({"lfs", "unlock", "--force", FilePath});

	// Debug logging before success detection
	LOG_DEBUG("Raw force unlock result - Success: " + std::string(Result.bSuccess ? "true" : "false") + 
		", Exit code: " + std::to_string(Result.ExitCode), "Git");

	// Apply special handling for Git LFS force unlock success detection
	HandleGitLfsForceUnlockResult(Result);

	// Debug logging after success detection
	LOG_DEBUG("After success detection - Success: " + std::string(Result.bSuccess ? "true" : "false"), "Git");

	// Enhanced error message with detailed diagnostics
	if (!Result.bSuccess)
	{
		OutErrorMessage = CreateDetailedErrorMessage("force unlock", FilePath, Result);
	}
	else
	{
		OutErrorMessage = Result.ErrorMessage;
	}

	GLoggingSystem->LogGitCommand("git lfs unlock --force " + FilePath, Result.bSuccess, Result.ExecutionTime,
		Result.Output, Result.ErrorMessage);

	if (Result.bSuccess)
	{
		LOG_SUCCESS("Successfully force unlocked file: " + FilePath, "Git");
		GLoggingSystem->LogOperationResult("Force unlock " + FilePath, true);
	}
	else
	{
		LOG_ERROR("Failed to force unlock file: " + FilePath, "Git", OutErrorMessage);
		GLoggingSystem->LogOperationResult("Force unlock " + FilePath, false, OutErrorMessage);

		// Provide enhanced user guidance based on error analysis
		std::string GuidanceMessage = AnalyzeUnlockError(Result, FilePath, true);
		if (!GuidanceMessage.empty())
		{
			LOG_WARNING(GuidanceMessage, "Guidance");
		}
	}

	return Result.bSuccess;
}

std::future<FLockInfoArray> FGitCommands::ListLocksAsync(const FAsyncConfig& Config,
	std::function<void()> CompletionCallback)
{
	return std::async(std::launch::async, [this, Config, CompletionCallback]()
	{
		ActiveOperations++;
		LOG_INFO("Starting async lock list operation", "Git");

		try
		{
			if (CancellationToken->load())
			{
				LOG_INFO("Lock list operation cancelled", "Git");
				ActiveOperations--;

				// Trigger completion callback even on cancellation
				if (CompletionCallback)
				{
					CompletionCallback();
				}

				return FLockInfoArray{};
			}

			FGitCommandResult Result = ExecuteGitCommandDetailed({"lfs", "locks"}, Config.Timeout);

			if (CancellationToken->load())
			{
				LOG_INFO("Lock list operation cancelled after execution", "Git");
				ActiveOperations--;

				// Trigger completion callback even on cancellation
				if (CompletionCallback)
				{
					CompletionCallback();
				}

				return FLockInfoArray{};
			}

			ActiveOperations--;

			GLoggingSystem->LogGitCommand("git lfs locks (async)", Result.bSuccess, Result.ExecutionTime,
				Result.Output, Result.ErrorMessage);

			if (!Result.bSuccess)
			{
				LOG_ERROR("Async lock list failed", "Git", Result.ErrorMessage);

				// Provide guidance for common async operation errors
				if (Result.ErrorMessage.find("timeout") != std::string::npos)
				{
					LOG_WARNING(GLoggingSystem->CreateGuidanceMessage("timeout"), "Guidance");
				}
				else if (Result.ErrorMessage.find("network") != std::string::npos)
				{
					LOG_WARNING(GLoggingSystem->CreateGuidanceMessage("network_error"), "Guidance");
				}

				// Trigger completion callback even on error
				if (CompletionCallback)
				{
					CompletionCallback();
				}

				return FLockInfoArray{};
			}

			FLockInfoArray Locks = ParseLocksOutput(Result.Output);
			LOG_SUCCESS("Async lock list completed, found " + std::to_string(Locks.size()) + " locks", "Git");

			// Trigger completion callback
			if (CompletionCallback)
			{
				CompletionCallback();
			}

			return Locks;
		}
		catch (const std::exception& e)
		{
			ActiveOperations--;
			LOG_ERROR("Exception in async lock list operation", "Git", e.what());

			// Trigger completion callback even on exception
			if (CompletionCallback)
			{
				CompletionCallback();
			}

			return FLockInfoArray{};
		}
		catch (...)
		{
			ActiveOperations--;
			LOG_ERROR("Unknown exception in async lock list operation", "Git");

			// Trigger completion callback even on unknown exception
			if (CompletionCallback)
			{
				CompletionCallback();
			}

			return FLockInfoArray{};
		}
	});
}

std::future<bool> FGitCommands::UnlockFileAsync(const std::string& FilePath,
	std::function<void(const std::string&)> ErrorCallback,
	const FAsyncConfig& Config,
	std::function<void()> CompletionCallback)
{
	return std::async(std::launch::async, [this, FilePath, ErrorCallback, Config, CompletionCallback]()
	{
		ActiveOperations++;
		LOG_INFO("Starting async unlock operation for: " + FilePath, "Git");

		try
		{
			if (CancellationToken->load())
			{
				LOG_INFO("Async unlock operation cancelled for: " + FilePath, "Git");
				ActiveOperations--;

				// Trigger completion callback even on cancellation
				if (CompletionCallback)
				{
					CompletionCallback();
				}

				return false;
			}

			std::string ValidationError;
			if (!ValidateFilePath(FilePath, ValidationError))
			{
				LOG_ERROR("File validation failed in async unlock", "Git", ValidationError);
				if (ErrorCallback)
				{
					ErrorCallback(ValidationError);
				}
				ActiveOperations--;

				// Trigger completion callback even on validation error
				if (CompletionCallback)
				{
					CompletionCallback();
				}

				return false;
			}

			FGitCommandResult Result = ExecuteGitCommandDetailed({"lfs", "unlock", FilePath}, Config.Timeout);

			if (CancellationToken->load())
			{
				LOG_INFO("Async unlock operation cancelled after execution for: " + FilePath, "Git");
				ActiveOperations--;

				// Trigger completion callback even on cancellation
				if (CompletionCallback)
				{
					CompletionCallback();
				}

				return false;
			}

			ActiveOperations--;

			GLoggingSystem->LogGitCommand("git lfs unlock " + FilePath + " (async)", Result.bSuccess,
				Result.ExecutionTime, Result.Output, Result.ErrorMessage);

			if (Result.bSuccess)
			{
				LOG_SUCCESS("Async unlock completed successfully for: " + FilePath, "Git");
				GLoggingSystem->LogOperationResult("Async unlock " + FilePath, true);
			}
			else
			{
				// Create detailed error message
				std::string DetailedError = CreateDetailedErrorMessage("async unlock", FilePath, Result);

				LOG_ERROR("Async unlock failed for: " + FilePath, "Git", DetailedError);
				GLoggingSystem->LogOperationResult("Async unlock " + FilePath, false, DetailedError);

				if (ErrorCallback)
				{
					ErrorCallback(DetailedError);
				}

				// Provide enhanced user guidance
				std::string GuidanceMessage = AnalyzeUnlockError(Result, FilePath, false);
				if (!GuidanceMessage.empty())
				{
					LOG_WARNING(GuidanceMessage, "Guidance");
				}
			}

			// Trigger completion callback
			if (CompletionCallback)
			{
				CompletionCallback();
			}

			return Result.bSuccess;
		}
		catch (const std::exception& e)
		{
			ActiveOperations--;
			std::string ErrorMsg = "Exception in async unlock operation: " + std::string(e.what());
			LOG_ERROR(ErrorMsg, "Git");
			if (ErrorCallback)
			{
				ErrorCallback(ErrorMsg);
			}

			// Trigger completion callback even on exception
			if (CompletionCallback)
			{
				CompletionCallback();
			}

			return false;
		}
		catch (...)
		{
			ActiveOperations--;
			std::string ErrorMsg = "Unknown exception in async unlock operation";
			LOG_ERROR(ErrorMsg, "Git");
			if (ErrorCallback)
			{
				ErrorCallback(ErrorMsg);
			}

			// Trigger completion callback even on unknown exception
			if (CompletionCallback)
			{
				CompletionCallback();
			}

			return false;
		}
	});
}

std::future<bool> FGitCommands::ForceUnlockFileAsync(const std::string& FilePath,
	std::function<void(const std::string&)> ErrorCallback,
	const FAsyncConfig& Config,
	std::function<void()> CompletionCallback)
{
	return std::async(std::launch::async, [this, FilePath, ErrorCallback, Config, CompletionCallback]()
	{
		ActiveOperations++;
		LOG_INFO("Starting async force unlock operation for: " + FilePath, "Git");

		try
		{
			if (CancellationToken->load())
			{
				LOG_INFO("Async force unlock operation cancelled for: " + FilePath, "Git");
				ActiveOperations--;

				// Trigger completion callback even on cancellation
				if (CompletionCallback)
				{
					CompletionCallback();
				}

				return false;
			}

			std::string ValidationError;
			if (!ValidateFilePath(FilePath, ValidationError))
			{
				LOG_ERROR("File validation failed in async force unlock", "Git", ValidationError);
				if (ErrorCallback)
				{
					ErrorCallback(ValidationError);
				}
				ActiveOperations--;

				// Trigger completion callback even on validation error
				if (CompletionCallback)
				{
					CompletionCallback();
				}

				return false;
			}

			FGitCommandResult Result = ExecuteGitCommandDetailed({"lfs", "unlock", "--force", FilePath}, Config.Timeout);

			if (CancellationToken->load())
			{
				LOG_INFO("Async force unlock operation cancelled after execution for: " + FilePath, "Git");
				ActiveOperations--;

				// Trigger completion callback even on cancellation
				if (CompletionCallback)
				{
					CompletionCallback();
				}

				return false;
			}

			// Apply special handling for Git LFS force unlock success detection
			HandleGitLfsForceUnlockResult(Result);

			ActiveOperations--;

			GLoggingSystem->LogGitCommand("git lfs unlock --force " + FilePath + " (async)", Result.bSuccess,
				Result.ExecutionTime, Result.Output, Result.ErrorMessage);

			if (Result.bSuccess)
			{
				LOG_SUCCESS("Async force unlock completed successfully for: " + FilePath, "Git");
				GLoggingSystem->LogOperationResult("Async force unlock " + FilePath, true);
			}
			else
			{
				// Create detailed error message
				std::string DetailedError = CreateDetailedErrorMessage("async force unlock", FilePath, Result);

				LOG_ERROR("Async force unlock failed for: " + FilePath, "Git", DetailedError);
				GLoggingSystem->LogOperationResult("Async force unlock " + FilePath, false, DetailedError);

				if (ErrorCallback)
				{
					ErrorCallback(DetailedError);
				}

				// Provide enhanced user guidance
				std::string GuidanceMessage = AnalyzeUnlockError(Result, FilePath, true);
				if (!GuidanceMessage.empty())
				{
					LOG_WARNING(GuidanceMessage, "Guidance");
				}
			}

			// Trigger completion callback
			if (CompletionCallback)
			{
				CompletionCallback();
			}

			return Result.bSuccess;
		}
		catch (const std::exception& e)
		{
			ActiveOperations--;
			std::string ErrorMsg = "Exception in async force unlock operation: " + std::string(e.what());
			LOG_ERROR(ErrorMsg, "Git");
			if (ErrorCallback)
			{
				ErrorCallback(ErrorMsg);
			}

			// Trigger completion callback even on exception
			if (CompletionCallback)
			{
				CompletionCallback();
			}

			return false;
		}
		catch (...)
		{
			ActiveOperations--;
			std::string ErrorMsg = "Unknown exception in async force unlock operation";
			LOG_ERROR(ErrorMsg, "Git");
			if (ErrorCallback)
			{
				ErrorCallback(ErrorMsg);
			}

			// Trigger completion callback even on unknown exception
			if (CompletionCallback)
			{
				CompletionCallback();
			}

			return false;
		}
	});
}

bool FGitCommands::IsValidGitRepo() const
{
	if (RepoPath.empty())
	{
		return false;
	}

	std::filesystem::path GitPath = std::filesystem::path(RepoPath) / ".git";
	return std::filesystem::exists(GitPath);
}

bool FGitCommands::IsGitAvailable() const
{
	return IsCommandAvailable("git");
}

bool FGitCommands::IsGitLfsAvailable() const
{
	if (!IsGitAvailable())
	{
		return false;
	}

	// Use a shorter timeout for availability checks to avoid hanging
	FGitCommandResult Result = ExecuteGitCommandDetailed({"lfs", "version"}, std::chrono::milliseconds(5000));

	// Log detailed information for debugging intermittent issues
	if (!Result.bSuccess)
	{
		LOG_DEBUG("Git LFS availability check failed: " + Result.ErrorMessage, "Git");
	}

	return Result.bSuccess;
}

bool FGitCommands::IsGitLfsInitialized() const
{
	if (!IsValidGitRepo() || !IsGitLfsAvailable())
	{
		return false;
	}

	// Check if .gitattributes exists or if there are LFS tracked files
	std::filesystem::path AttributesPath = std::filesystem::path(RepoPath) / ".gitattributes";
	if (std::filesystem::exists(AttributesPath))
	{
		return true;
	}

	// Check if git lfs track has any tracked patterns
	FGitCommandResult Result = ExecuteGitCommandDetailed({"lfs", "track"});
	return Result.bSuccess && !Result.Output.empty();
}

FGitCommandResult FGitCommands::ValidateRepository() const
{
	FGitCommandResult ValidationResult;
	ValidationResult.bSuccess = true;
	std::stringstream DiagnosticStream;

	// Check if repository path exists
	if (RepoPath.empty())
	{
		ValidationResult.bSuccess = false;
		ValidationResult.ErrorMessage = "Repository path is empty";
		return ValidationResult;
	}

	if (!std::filesystem::exists(RepoPath))
	{
		ValidationResult.bSuccess = false;
		ValidationResult.ErrorMessage = "Repository path does not exist: " + RepoPath;
		return ValidationResult;
	}

	DiagnosticStream << "Repository path: " << RepoPath << "\n";

	// Check if Git is available
	if (!IsGitAvailable())
	{
		ValidationResult.bSuccess = false;
		ValidationResult.ErrorMessage = "Git is not available on this system. Please install Git.";
		return ValidationResult;
	}

	std::string GitVersion = GetGitVersion();
	DiagnosticStream << "Git version: " << GitVersion << "\n";

	// Check if it's a valid Git repository
	if (!IsValidGitRepo())
	{
		ValidationResult.bSuccess = false;
		ValidationResult.ErrorMessage = "Not a valid Git repository: " + RepoPath;
		return ValidationResult;
	}

	DiagnosticStream << "Valid Git repository: Yes\n";

	// Check if Git LFS is available
	if (!IsGitLfsAvailable())
	{
		ValidationResult.bSuccess = false;
		ValidationResult.ErrorMessage = "Git LFS is not available. Please install Git LFS.";
		return ValidationResult;
	}

	std::string LfsVersion = GetGitLfsVersion();
	DiagnosticStream << "Git LFS version: " << LfsVersion << "\n";

	// Check if Git LFS is initialized
	if (!IsGitLfsInitialized())
	{
		ValidationResult.bSuccess = false;
		ValidationResult.ErrorMessage = "Git LFS is not initialized in this repository. Run 'git lfs track' to track files.";
		return ValidationResult;
	}

	DiagnosticStream << "Git LFS initialized: Yes\n";

	// Test basic Git LFS functionality
	FGitCommandResult LfsTest = ExecuteGitCommandDetailed({"lfs", "locks"});
	if (!LfsTest.bSuccess)
	{
		ValidationResult.bSuccess = false;
		ValidationResult.ErrorMessage = "Git LFS locks command failed: " + LfsTest.ErrorMessage;
		return ValidationResult;
	}

	DiagnosticStream << "Git LFS locks command: Working\n";
	ValidationResult.Output = DiagnosticStream.str();

	return ValidationResult;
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

void FGitCommands::CancelAllOperations()
{
	CancellationToken->store(true);
}

size_t FGitCommands::GetActiveOperationCount() const
{
	return ActiveOperations.load();
}

FGitCommandResult FGitCommands::ExecuteGitCommandDetailed(const std::vector<std::string>& Args,
	std::chrono::milliseconds Timeout) const
{
	auto StartTime = std::chrono::steady_clock::now();

	// Build git command
	std::stringstream CommandStream;
	CommandStream << "cd \"" << RepoPath << "\" && git";

	for (const auto& Arg : Args)
	{
		// Escape arguments that might contain spaces or special characters
		if (Arg.find(' ') != std::string::npos || Arg.find('"') != std::string::npos)
		{
			CommandStream << " \"" << Arg << "\"";
		}
		else
		{
			CommandStream << " " << Arg;
		}
	}

	std::string Command = CommandStream.str();

	FGitCommandResult Result = ExecuteCommandWithTimeout(Command, Timeout, CancellationToken);
	Result.ExecutionTime = std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now() - StartTime);

	return Result;
}

bool FGitCommands::ExecuteGitCommand(const std::vector<std::string>& Args, std::string& OutResult, std::string& OutError) const
{
	FGitCommandResult Result = ExecuteGitCommandDetailed(Args);
	OutResult = Result.Output;
	OutError = Result.ErrorMessage;
	return Result.bSuccess;
}

FGitCommandResult FGitCommands::ExecuteCommandWithTimeout(const std::string& Command,
	std::chrono::milliseconds Timeout,
	const std::shared_ptr<std::atomic<bool>>& CancelToken) const
{
	FGitCommandResult Result;

#ifdef _WIN32
	// Windows implementation with timeout
	SECURITY_ATTRIBUTES SecurityAttrs;
	SecurityAttrs.nLength = sizeof(SECURITY_ATTRIBUTES);
	SecurityAttrs.bInheritHandle = TRUE;
	SecurityAttrs.lpSecurityDescriptor = NULL;

	HANDLE ReadPipe, WritePipe;
	if (!CreatePipe(&ReadPipe, &WritePipe, &SecurityAttrs, 0))
	{
		Result.ErrorMessage = "Failed to create pipe";
		return Result;
	}

	STARTUPINFOA StartupInfo;
	PROCESS_INFORMATION ProcessInfo;
	ZeroMemory(&StartupInfo, sizeof(StartupInfo));
	StartupInfo.cb = sizeof(StartupInfo);
	StartupInfo.hStdOutput = WritePipe;
	StartupInfo.hStdError = WritePipe;
	StartupInfo.dwFlags |= STARTF_USESTDHANDLES;

	ZeroMemory(&ProcessInfo, sizeof(ProcessInfo));

	std::string CmdCommand = "cmd.exe /C " + Command;
	if (!CreateProcessA(NULL, const_cast<char*>(CmdCommand.c_str()), NULL, NULL, TRUE, 0, NULL, NULL, &StartupInfo, &ProcessInfo))
	{
		Result.ErrorMessage = "Failed to create process";
		CloseHandle(ReadPipe);
		CloseHandle(WritePipe);
		return Result;
	}

	CloseHandle(WritePipe);

	// Read output with timeout
	std::string Output;
	char Buffer[4096];
	DWORD BytesRead;
	auto StartTime = std::chrono::steady_clock::now();

	while (true)
	{
		if (CancelToken && CancelToken->load())
		{
			TerminateProcess(ProcessInfo.hProcess, 1);
			Result.ErrorMessage = "Operation cancelled";
			break;
		}

		if (std::chrono::steady_clock::now() - StartTime > Timeout)
		{
			TerminateProcess(ProcessInfo.hProcess, 1);
			Result.ErrorMessage = "Operation timed out";
			break;
		}

		DWORD Available;
		if (!PeekNamedPipe(ReadPipe, NULL, 0, NULL, &Available, NULL))
		{
			break;
		}

		if (Available > 0)
		{
			if (ReadFile(ReadPipe, Buffer, sizeof(Buffer) - 1, &BytesRead, NULL))
			{
				Buffer[BytesRead] = '\0';
				Output += Buffer;
			}
		}

		DWORD ExitCode;
		if (GetExitCodeProcess(ProcessInfo.hProcess, &ExitCode) && ExitCode != STILL_ACTIVE)
		{
			Result.ExitCode = static_cast<int>(ExitCode);
			Result.bSuccess = (ExitCode == 0);
			break;
		}

		Sleep(10);
	}

	// Read any remaining output
	while (ReadFile(ReadPipe, Buffer, sizeof(Buffer) - 1, &BytesRead, NULL) && BytesRead > 0)
	{
		Buffer[BytesRead] = '\0';
		Output += Buffer;
	}

	CloseHandle(ProcessInfo.hProcess);
	CloseHandle(ProcessInfo.hThread);
	CloseHandle(ReadPipe);

	if (Result.bSuccess)
	{
		Result.Output = Output;
	}
	else if (Result.ErrorMessage.empty())
	{
		Result.ErrorMessage = Output;
	}

#else
	// Unix implementation with timeout
	std::unique_ptr<FILE, decltype(&pclose)> Pipe(popen((Command + " 2>&1").c_str(), "r"), pclose);
	if (!Pipe)
	{
		Result.ErrorMessage = "Failed to execute command";
		return Result;
	}

	std::string Output;
	char Buffer[4096];
	auto StartTime = std::chrono::steady_clock::now();

	while (true)
	{
		if (CancelToken && CancelToken->load())
		{
			Result.ErrorMessage = "Operation cancelled";
			break;
		}

		if (std::chrono::steady_clock::now() - StartTime > Timeout)
		{
			Result.ErrorMessage = "Operation timed out";
			break;
		}

		if (fgets(Buffer, sizeof(Buffer), Pipe.get()) != nullptr)
		{
			Output += Buffer;
		}
		else
		{
			break;
		}
	}

	int ExitCode = pclose(Pipe.release());
	Result.ExitCode = WEXITSTATUS(ExitCode);
	Result.bSuccess = (Result.ExitCode == 0);

	if (Result.bSuccess)
	{
		Result.Output = Output;
	}
	else if (Result.ErrorMessage.empty())
	{
		Result.ErrorMessage = Output;
	}
#endif

	return Result;
}

FLockInfoArray FGitCommands::ParseLocksOutput(const std::string& Output) const
{
	FLockInfoArray Locks;
	std::istringstream Stream(Output);
	std::string Line;

	while (std::getline(Stream, Line))
	{
		// Skip empty lines and header lines
		if (Line.empty() || Line.find("Locked files:") != std::string::npos)
		{
			continue;
		}

		// Parse line format: "path/to/file.ext username ID:lockid"
		// Use regex for more robust parsing
		std::regex LockPattern(R"(^(\S+)\s+(\S+)\s+ID:\S+)");
		std::smatch Matches;

		if (std::regex_match(Line, Matches, LockPattern))
		{
			std::string FilePath = Matches[1].str();
			std::string User = Matches[2].str();

			// Extract filename from path
			std::filesystem::path Path(FilePath);
			std::string FileName = Path.filename().string();
			std::string DirectoryPath = Path.parent_path().string();

			Locks.emplace_back(User, FileName, DirectoryPath);
		}
		else
		{
			// Fallback to simple parsing for compatibility
			std::istringstream LineStream(Line);
			std::string FilePath, User;

			if (LineStream >> FilePath >> User)
			{
				std::filesystem::path Path(FilePath);
				std::string FileName = Path.filename().string();
				std::string DirectoryPath = Path.parent_path().string();

				Locks.emplace_back(User, FileName, DirectoryPath);
			}
		}
	}

	return Locks;
}

bool FGitCommands::ValidateFilePath(const std::string& FilePath, std::string& OutErrorMessage) const
{
	if (FilePath.empty())
	{
		OutErrorMessage = "File path cannot be empty";
		return false;
	}

	// Check for invalid characters
	const std::string InvalidChars = "<>:\"|?*";
	for (char c : InvalidChars)
	{
		if (FilePath.find(c) != std::string::npos)
		{
			OutErrorMessage = "File path contains invalid character: " + std::string(1, c);
			return false;
		}
	}

	// Check if path is too long (Windows has 260 char limit, Unix typically 4096)
#ifdef _WIN32
	const size_t MaxPathLength = 260;
#else
	const size_t MaxPathLength = 4096;
#endif

	if (FilePath.length() > MaxPathLength)
	{
		OutErrorMessage = "File path is too long (max " + std::to_string(MaxPathLength) + " characters)";
		return false;
	}

	// Normalize path separators
	std::string NormalizedPath = FilePath;
	std::replace(NormalizedPath.begin(), NormalizedPath.end(), '\\', '/');

	// Check if file exists in repository
	std::filesystem::path FullPath = std::filesystem::path(RepoPath) / NormalizedPath;
	if (!std::filesystem::exists(FullPath))
	{
		OutErrorMessage = "File does not exist: " + FilePath;
		return false;
	}

	return true;
}

bool FGitCommands::IsCommandAvailable(const std::string& Command) const
{
#ifdef _WIN32
	std::string TestCommand = "where " + Command + " >nul 2>&1";
#else
	std::string TestCommand = "which " + Command + " >/dev/null 2>&1";
#endif

	return system(TestCommand.c_str()) == 0;
}

std::string FGitCommands::GetGitVersion() const
{
	FGitCommandResult Result = ExecuteGitCommandDetailed({"--version"});
	if (Result.bSuccess)
	{
		// Extract version number from output like "git version 2.34.1"
		std::regex VersionPattern(R"(git version (\d+\.\d+\.\d+))");
		std::smatch Matches;
		if (std::regex_search(Result.Output, Matches, VersionPattern))
		{
			return Matches[1].str();
		}
		return Result.Output;
	}
	return "Unknown";
}

std::string FGitCommands::GetGitLfsVersion() const
{
	FGitCommandResult Result = ExecuteGitCommandDetailed({"lfs", "version"});
	if (Result.bSuccess)
	{
		// Extract version number from output like "git-lfs/2.13.3"
		std::regex VersionPattern(R"(git-lfs/(\d+\.\d+\.\d+))");
		std::smatch Matches;
		if (std::regex_search(Result.Output, Matches, VersionPattern))
		{
			return Matches[1].str();
		}
		return Result.Output;
	}
	return "Unknown";
}

std::string FGitCommands::CreateDetailedErrorMessage(const std::string& Operation, const std::string& FilePath, const FGitCommandResult& Result) const
{
	std::stringstream DetailedError;

	// Start with the basic error message
	DetailedError << "Failed to " << Operation << " file '" << FilePath << "'";

	// Add exit code information
	if (Result.ExitCode != -1)
	{
		DetailedError << " (Exit code: " << Result.ExitCode << ")";
	}

	// Add execution time
	DetailedError << " [Took " << Result.ExecutionTime.count() << "ms]";

	// Add the raw error message if available
	if (!Result.ErrorMessage.empty())
	{
		DetailedError << "\nError details: " << Result.ErrorMessage;
	}

	// Add any output that might contain useful information
	if (!Result.Output.empty() && Result.Output != Result.ErrorMessage)
	{
		DetailedError << "\nCommand output: " << Result.Output;
	}

	// Try to get lock owner information for additional context
	std::string LockOwnerInfo = GetLockOwnerInfo(FilePath);
	if (!LockOwnerInfo.empty())
	{
		DetailedError << "\nLock information: " << LockOwnerInfo;
	}

	// Add repository context
	DetailedError << "\nRepository: " << RepoPath;

	return DetailedError.str();
}

std::string FGitCommands::AnalyzeUnlockError(const FGitCommandResult& Result, const std::string& /* FilePath */, bool bForceUnlock) const
{
	std::string ErrorMessage = Result.ErrorMessage + " " + Result.Output;
	std::transform(ErrorMessage.begin(), ErrorMessage.end(), ErrorMessage.begin(), ::tolower);

	// Analyze common error patterns and provide specific guidance
	if (ErrorMessage.find("permission denied") != std::string::npos ||
		ErrorMessage.find("access denied") != std::string::npos)
	{
		if (bForceUnlock)
		{
			return "Permission denied even with force unlock. This may indicate:\n"
				   "• Insufficient repository permissions\n"
				   "• Network authentication issues\n"
				   "• Server-side access restrictions\n"
				   "Try: Check your Git credentials and repository permissions";
		}
		else
		{
			return "Permission denied. The file may be locked by another user.\n"
				   "Try: Use force unlock (U) if you have admin permissions, or contact the lock owner";
		}
	}

	if (ErrorMessage.find("not locked") != std::string::npos ||
		ErrorMessage.find("no lock found") != std::string::npos)
	{
		return "File is not currently locked or lock has already been released.\n"
			   "Try: Refresh the lock list (r) to see current status";
	}

	if (ErrorMessage.find("timeout") != std::string::npos ||
		ErrorMessage.find("timed out") != std::string::npos)
	{
		return "Operation timed out. This may indicate:\n"
			   "• Slow network connection\n"
			   "• Server overload\n"
			   "• Large file processing delays\n"
			   "Try: Check network connection and retry the operation";
	}

	if (ErrorMessage.find("network") != std::string::npos ||
		ErrorMessage.find("connection") != std::string::npos ||
		ErrorMessage.find("unreachable") != std::string::npos)
	{
		return "Network connectivity issue. This may indicate:\n"
			   "• No internet connection\n"
			   "• Git LFS server unavailable\n"
			   "• Firewall blocking Git LFS traffic\n"
			   "Try: Check network connection and Git LFS server status";
	}

	if (ErrorMessage.find("authentication") != std::string::npos ||
		ErrorMessage.find("unauthorized") != std::string::npos ||
		ErrorMessage.find("401") != std::string::npos)
	{
		return "Authentication failed. This may indicate:\n"
			   "• Expired or invalid Git credentials\n"
			   "• Missing Git LFS access permissions\n"
			   "• Two-factor authentication required\n"
			   "Try: Update your Git credentials or check repository access";
	}

	if (ErrorMessage.find("not found") != std::string::npos ||
		ErrorMessage.find("404") != std::string::npos)
	{
		return "File or lock not found. This may indicate:\n"
			   "• File has been moved or deleted\n"
			   "• Lock ID is invalid or expired\n"
			   "• Repository configuration issues\n"
			   "Try: Refresh the lock list (r) and verify file exists";
	}

	if (ErrorMessage.find("conflict") != std::string::npos ||
		ErrorMessage.find("409") != std::string::npos)
	{
		return "Lock conflict detected. This may indicate:\n"
			   "• File is locked by another user\n"
			   "• Concurrent unlock operations\n"
			   "• Stale lock information\n"
			   "Try: Refresh lock list (r) and use force unlock (U) if necessary";
	}

	if (ErrorMessage.find("server error") != std::string::npos ||
		ErrorMessage.find("500") != std::string::npos ||
		ErrorMessage.find("502") != std::string::npos ||
		ErrorMessage.find("503") != std::string::npos)
	{
		return "Git LFS server error. This may indicate:\n"
			   "• Temporary server issues\n"
			   "• Server maintenance in progress\n"
			   "• Repository storage problems\n"
			   "Try: Wait a few minutes and retry the operation";
	}

	if (ErrorMessage.find("quota") != std::string::npos ||
		ErrorMessage.find("storage") != std::string::npos)
	{
		return "Storage or quota issue. This may indicate:\n"
			   "• Repository storage quota exceeded\n"
			   "• Git LFS bandwidth limits reached\n"
			   "• Insufficient disk space\n"
			   "Try: Contact repository administrator about storage limits";
	}

	if (ErrorMessage.find("is locked by") != std::string::npos)
	{
		return "Unlock failed because " + Result.ErrorMessage;
	}

	if (ErrorMessage.find("cannot unlock file") != std::string::npos)
	{
		return "Unlock failed because " + Result.ErrorMessage;
	}

	// If no specific pattern matches, provide general guidance
	return "Unlock operation failed with an unrecognized error.\n"
		   "Error details: " + Result.ErrorMessage + "\n"
		   "Try: Check the error details above, verify network connection, and ensure Git LFS is properly configured";
}

std::string FGitCommands::GetLockOwnerInfo(const std::string& FilePath) const
{
	// Try to get current lock information for the specific file
	FGitCommandResult Result = ExecuteGitCommandDetailed({"lfs", "locks", "--path", FilePath});

	if (Result.bSuccess && !Result.Output.empty())
	{
		// Parse the lock information to extract owner details
		std::istringstream Stream(Result.Output);
		std::string Line;

		while (std::getline(Stream, Line))
		{
			if (Line.empty() || Line.find("Locked files:") != std::string::npos)
			{
				continue;
			}

			// Parse line format: "path/to/file.ext username ID:lockid"
			std::regex LockPattern(R"(^(\S+)\s+(\S+)\s+ID:(\S+))");
			std::smatch Matches;

			if (std::regex_match(Line, Matches, LockPattern))
			{
				std::string LockPath = Matches[1].str();
				std::string User = Matches[2].str();
				std::string LockId = Matches[3].str();

				// Check if this matches our file path
				if (LockPath == FilePath || LockPath.find(FilePath) != std::string::npos)
				{
					return "Locked by: " + User + " (Lock ID: " + LockId + ")";
				}
			}
		}
	}

	// If we can't get specific lock info, try to get general repository info
	std::string RepoInfo = "Repository: " + RepoPath;

	// Add Git LFS server information if available
	FGitCommandResult ConfigResult = ExecuteGitCommandDetailed({"config", "--get", "lfs.url"});
	if (ConfigResult.bSuccess && !ConfigResult.Output.empty())
	{
		std::string LfsUrl = ConfigResult.Output;
		// Remove trailing newline
		if (!LfsUrl.empty() && LfsUrl.back() == '\n')
		{
			LfsUrl.pop_back();
		}
		RepoInfo += "\nGit LFS Server: " + LfsUrl;
	}

	return RepoInfo;
}

void FGitCommands::HandleGitLfsForceUnlockResult(FGitCommandResult& Result) const
{
	// Special handling for Git LFS force unlock - it may succeed even with warnings
	// Check if the output contains success indicators even if exit code is non-zero
	if (!Result.bSuccess && !Result.Output.empty())
	{
		// Debug logging to see what we're actually getting
		LOG_DEBUG("Force unlock failed with exit code " + std::to_string(Result.ExitCode), "Git");
		LOG_DEBUG("Output: '" + Result.Output + "'", "Git");
		LOG_DEBUG("Error: '" + Result.ErrorMessage + "'", "Git");
		
		std::string LowerOutput = Result.Output;
		std::string LowerError = Result.ErrorMessage;
		std::transform(LowerOutput.begin(), LowerOutput.end(), LowerOutput.begin(), ::tolower);
		std::transform(LowerError.begin(), LowerError.end(), LowerError.begin(), ::tolower);
		
		// Combine output and error message for analysis
		std::string CombinedOutput = LowerOutput + " " + LowerError;
		
		// Git LFS force unlock often succeeds but outputs warnings to stderr
		// Look for success indicators in the output
		bool HasSuccessIndicator = false;
		bool HasErrorIndicator = false;
		
		// Check for success patterns
		if (CombinedOutput.find("unlocked") != std::string::npos || 
			CombinedOutput.find("removed") != std::string::npos ||
			CombinedOutput.find("unlock") != std::string::npos)
		{
			HasSuccessIndicator = true;
			LOG_DEBUG("Found success indicator in output", "Git");
		}
		
		// Check for actual error patterns (not just warnings)
		if (CombinedOutput.find("permission denied") != std::string::npos ||
			CombinedOutput.find("access denied") != std::string::npos ||
			CombinedOutput.find("authentication failed") != std::string::npos ||
			CombinedOutput.find("not found") != std::string::npos ||
			CombinedOutput.find("network error") != std::string::npos)
		{
			HasErrorIndicator = true;
			LOG_DEBUG("Found error indicator in output", "Git");
		}
		
		// If we have success indicators and no real errors, consider it successful
		// Also consider it successful if it's just warnings
		if (HasSuccessIndicator && !HasErrorIndicator)
		{
			Result.bSuccess = true;
			LOG_DEBUG("Force unlock detected as successful based on success indicators", "Git");
		}
		else if (!HasErrorIndicator && CombinedOutput.find("warning") != std::string::npos)
		{
			Result.bSuccess = true;
			LOG_DEBUG("Force unlock detected as successful - warnings only, no errors", "Git");
		}
		else
		{
			LOG_DEBUG("No success indicators found or errors detected", "Git");
		}
	}
}
