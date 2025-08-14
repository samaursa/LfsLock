#include "LoggingSystem.h"
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <unordered_map>

// Global logging instance
std::unique_ptr<FLoggingSystem> GLoggingSystem = std::make_unique<FLoggingSystem>();

std::string FLogEntry::GetFormattedTimestamp() const
{
	auto TimeT = std::chrono::system_clock::to_time_t(Timestamp);
	auto Ms = std::chrono::duration_cast<std::chrono::milliseconds>(
		Timestamp.time_since_epoch()) % 1000;
	
	std::stringstream ss;
	ss << std::put_time(std::localtime(&TimeT), "%H:%M:%S");
	ss << '.' << std::setfill('0') << std::setw(3) << Ms.count();
	return ss.str();
}

std::string FLogEntry::GetLevelString() const
{
	switch (Level)
	{
		case ELogLevel::Info: return "INFO";
		case ELogLevel::Warning: return "WARN";
		case ELogLevel::Error: return "ERROR";
		case ELogLevel::Success: return "SUCCESS";
		case ELogLevel::Debug: return "DEBUG";
		default: return "UNKNOWN";
	}
}

std::string FLogEntry::GetFormattedEntry() const
{
	std::stringstream ss;
	
	// Add timestamp
	ss << "[" << GetFormattedTimestamp() << "]";
	
	// Add level
	ss << " [" << GetLevelString() << "]";
	
	// Add category if present
	if (!Category.empty())
	{
		ss << " [" << Category << "]";
	}
	
	// Add main message
	ss << " " << Message;
	
	// Add details if present
	if (!Details.empty())
	{
		ss << " - " << Details;
	}
	
	return ss.str();
}

FLoggingSystem::FLoggingSystem(const FLoggingConfig& InConfig)
	: Config(InConfig)
{
	LogEntries.reserve(Config.MaxLogEntries + 10); // Reserve some extra space
}

void FLoggingSystem::LogInfo(const std::string& Message, const std::string& Category)
{
	if (Config.MinLogLevel <= ELogLevel::Info)
	{
		AddLogEntry(FLogEntry(ELogLevel::Info, Message, Category));
	}
}

void FLoggingSystem::LogWarning(const std::string& Message, const std::string& Category)
{
	if (Config.MinLogLevel <= ELogLevel::Warning)
	{
		AddLogEntry(FLogEntry(ELogLevel::Warning, Message, Category));
	}
}

void FLoggingSystem::LogError(const std::string& Message, const std::string& Category, 
	const std::string& DiagnosticDetails)
{
	if (Config.MinLogLevel <= ELogLevel::Error)
	{
		std::string FormattedDetails = DiagnosticDetails;
		if (!DiagnosticDetails.empty())
		{
			FormattedDetails = FormatDiagnosticInfo(Message, DiagnosticDetails);
		}
		
		AddLogEntry(FLogEntry(ELogLevel::Error, Message, Category, FormattedDetails));
	}
}

void FLoggingSystem::LogSuccess(const std::string& Message, const std::string& Category)
{
	if (Config.MinLogLevel <= ELogLevel::Success)
	{
		AddLogEntry(FLogEntry(ELogLevel::Success, Message, Category));
	}
}

void FLoggingSystem::LogDebug(const std::string& Message, const std::string& Category)
{
	if (Config.MinLogLevel <= ELogLevel::Debug)
	{
		AddLogEntry(FLogEntry(ELogLevel::Debug, Message, Category));
	}
}

void FLoggingSystem::LogGitCommand(const std::string& Command, bool bSuccess, 
	std::chrono::milliseconds ExecutionTime, const std::string& Output,
	const std::string& ErrorMessage)
{
	std::stringstream ss;
	ss << "Git command: " << Command;
	
	std::stringstream details;
	details << "Execution time: " << ExecutionTime.count() << "ms";
	
	if (bSuccess)
	{
		if (!Output.empty())
		{
			details << ", Output: " << Output.substr(0, 200); // Limit output length
			if (Output.length() > 200)
			{
				details << "...";
			}
		}
		AddLogEntry(FLogEntry(ELogLevel::Success, ss.str(), "Git", details.str()));
	}
	else
	{
		if (!ErrorMessage.empty())
		{
			details << ", Error: " << ErrorMessage;
		}
		LogError(ss.str(), "Git", details.str());
	}
}

void FLoggingSystem::LogOperationResult(const std::string& Operation, bool bSuccess, 
	const std::string& Details)
{
	std::string message = "Operation: " + Operation;
	
	if (bSuccess)
	{
		AddLogEntry(FLogEntry(ELogLevel::Success, message, "Operation", Details));
	}
	else
	{
		LogError(message, "Operation", Details);
	}
}

std::vector<std::string> FLoggingSystem::GetFormattedLogEntries() const
{
	std::vector<std::string> FormattedEntries;
	FormattedEntries.reserve(LogEntries.size());
	
	for (const auto& Entry : LogEntries)
	{
		if (!Config.bIncludeTimestamps && !Config.bIncludeCategories)
		{
			// Simple format - just message
			FormattedEntries.push_back(Entry.Message);
		}
		else
		{
			FormattedEntries.push_back(Entry.GetFormattedEntry());
		}
	}
	
	return FormattedEntries;
}

std::vector<FLogEntry> FLoggingSystem::GetRecentEntries(size_t Count) const
{
	if (LogEntries.empty() || Count == 0)
	{
		return {};
	}
	
	size_t StartIndex = LogEntries.size() > Count ? LogEntries.size() - Count : 0;
	return std::vector<FLogEntry>(LogEntries.begin() + StartIndex, LogEntries.end());
}

void FLoggingSystem::ClearLog()
{
	LogEntries.clear();
	LogInfo("Log cleared", "System");
}

std::string FLoggingSystem::GetMostRecentMessage() const
{
	if (LogEntries.empty())
	{
		return "Ready";
	}
	
	return LogEntries.back().Message;
}

size_t FLoggingSystem::GetEntryCountByLevel(ELogLevel Level) const
{
	return std::count_if(LogEntries.begin(), LogEntries.end(),
		[Level](const FLogEntry& Entry) { return Entry.Level == Level; });
}

bool FLoggingSystem::HasErrors() const
{
	return GetEntryCountByLevel(ELogLevel::Error) > 0;
}

bool FLoggingSystem::HasWarnings() const
{
	return GetEntryCountByLevel(ELogLevel::Warning) > 0;
}

void FLoggingSystem::SetConfig(const FLoggingConfig& InConfig)
{
	Config = InConfig;
	ManageLogSize(); // Apply new size limits immediately
}

std::string FLoggingSystem::CreateGuidanceMessage(const std::string& ErrorType, 
	const std::string& Context) const
{
	static const std::unordered_map<std::string, std::string> GuidanceMessages = {
		{"git_not_found", "Git is not installed or not in PATH. Please install Git and ensure it's accessible from the command line."},
		{"git_lfs_not_found", "Git LFS is not installed. Please install Git LFS using 'git lfs install' or download from https://git-lfs.github.io/"},
		{"not_git_repo", "This directory is not a Git repository. Please navigate to a Git repository or initialize one with 'git init'."},
		{"git_lfs_not_initialized", "Git LFS is not initialized in this repository. Run 'git lfs install' and 'git lfs track \"*.ext\"' for your file types."},
		{"network_error", "Network connectivity issue. Please check your internet connection and Git remote configuration."},
		{"permission_denied", "Permission denied. You may not have the necessary permissions to unlock this file. Contact the file owner or repository administrator."},
		{"file_not_found", "The specified file was not found. Please verify the file path and ensure the file exists in the repository."},
		{"lock_not_owned", "You cannot unlock a file that you don't own. Use force unlock (U) if you have the necessary permissions."},
		{"repository_busy", "The repository is busy with another operation. Please wait for the current operation to complete."},
		{"timeout", "The operation timed out. This may be due to network issues or a slow Git LFS server. Try again or check your connection."},
		{"invalid_file_path", "The file path contains invalid characters or is too long. Please check the file path format."},
		{"git_lfs_server_error", "Git LFS server error. The remote server may be temporarily unavailable. Try again later."}
	};
	
	auto it = GuidanceMessages.find(ErrorType);
	if (it != GuidanceMessages.end())
	{
		std::string guidance = it->second;
		if (!Context.empty())
		{
			guidance += " Context: " + Context;
		}
		return guidance;
	}
	
	return "An unexpected error occurred. Please check the error details and try again.";
}

void FLoggingSystem::AddLogEntry(const FLogEntry& Entry)
{
	LogEntries.push_back(Entry);
	ManageLogSize();
}

void FLoggingSystem::ManageLogSize()
{
	if (LogEntries.size() > Config.MaxLogEntries)
	{
		// Remove oldest entries, keeping the most recent ones
		size_t ExcessEntries = LogEntries.size() - Config.MaxLogEntries;
		LogEntries.erase(LogEntries.begin(), LogEntries.begin() + ExcessEntries);
	}
}

std::string FLoggingSystem::FormatDiagnosticInfo(const std::string& ErrorMessage, 
	const std::string& Context) const
{
	std::stringstream ss;
	
	// Add context information
	if (!Context.empty())
	{
		ss << "Context: " << Context;
	}
	
	// Add timestamp for when the error occurred
	auto now = std::chrono::system_clock::now();
	auto timeT = std::chrono::system_clock::to_time_t(now);
	ss << ", Occurred at: " << std::put_time(std::localtime(&timeT), "%Y-%m-%d %H:%M:%S");
	
	// Add system information that might be relevant
	ss << ", System: ";
#ifdef _WIN32
	ss << "Windows";
#else
	ss << "Unix/Linux";
#endif
	
	return ss.str();
}