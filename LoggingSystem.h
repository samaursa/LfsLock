#pragma once

#include <string>
#include <vector>
#include <chrono>
#include <memory>
#include <functional>

/**
 * Log entry levels for categorizing messages
 */
enum class ELogLevel
{
	Debug = 0,
	Info = 1,
	Success = 2,
	Warning = 3,
	Error = 4
};

/**
 * Represents a single log entry with timestamp and metadata
 */
struct FLogEntry
{
	std::chrono::system_clock::time_point Timestamp;
	ELogLevel Level;
	std::string Message;
	std::string Category;
	std::string Details;
	
	FLogEntry(ELogLevel InLevel, const std::string& InMessage, 
		const std::string& InCategory = "", const std::string& InDetails = "")
		: Timestamp(std::chrono::system_clock::now())
		, Level(InLevel)
		, Message(InMessage)
		, Category(InCategory)
		, Details(InDetails)
	{
	}
	
	/** Get formatted timestamp string */
	std::string GetFormattedTimestamp() const;
	
	/** Get formatted log entry string */
	std::string GetFormattedEntry() const;
	
	/** Get level as string */
	std::string GetLevelString() const;
};

/**
 * Configuration for the logging system
 */
struct FLoggingConfig
{
	size_t MaxLogEntries = 100;
	bool bIncludeTimestamps = true;
	bool bIncludeCategories = true;
	bool bColorizeOutput = true;
	ELogLevel MinLogLevel = ELogLevel::Info;
};

/**
 * Comprehensive logging system for Git LFS operations and user feedback
 */
class FLoggingSystem
{
public:
	/** Constructor with optional configuration */
	explicit FLoggingSystem(const FLoggingConfig& Config = {});
	
	/** Destructor */
	~FLoggingSystem() = default;
	
	/** Log an info message */
	void LogInfo(const std::string& Message, const std::string& Category = "");
	
	/** Log a warning message */
	void LogWarning(const std::string& Message, const std::string& Category = "");
	
	/** Log an error message with optional diagnostic details */
	void LogError(const std::string& Message, const std::string& Category = "", 
		const std::string& DiagnosticDetails = "");
	
	/** Log a success message */
	void LogSuccess(const std::string& Message, const std::string& Category = "");
	
	/** Log a debug message */
	void LogDebug(const std::string& Message, const std::string& Category = "");
	
	/** Log a Git command execution with timing information */
	void LogGitCommand(const std::string& Command, bool bSuccess, 
		std::chrono::milliseconds ExecutionTime, const std::string& Output = "",
		const std::string& ErrorMessage = "");
	
	/** Log an operation result with detailed information */
	void LogOperationResult(const std::string& Operation, bool bSuccess, 
		const std::string& Details = "");
	
	/** Get all log entries */
	const std::vector<FLogEntry>& GetLogEntries() const { return LogEntries; }
	
	/** Get formatted log entries as strings */
	std::vector<std::string> GetFormattedLogEntries() const;
	
	/** Get recent log entries (last N entries) */
	std::vector<FLogEntry> GetRecentEntries(size_t Count) const;
	
	/** Clear all log entries */
	void ClearLog();
	
	/** Get the most recent log message */
	std::string GetMostRecentMessage() const;
	
	/** Get count of entries by level */
	size_t GetEntryCountByLevel(ELogLevel Level) const;
	
	/** Check if there are any error entries */
	bool HasErrors() const;
	
	/** Check if there are any warning entries */
	bool HasWarnings() const;
	
	/** Set logging configuration */
	void SetConfig(const FLoggingConfig& Config);
	
	/** Get current configuration */
	const FLoggingConfig& GetConfig() const { return Config; }
	
	/** Create user guidance message for common error scenarios */
	std::string CreateGuidanceMessage(const std::string& ErrorType, 
		const std::string& Context = "") const;

private:
	/** Current logging configuration */
	FLoggingConfig Config;
	
	/** Storage for log entries */
	std::vector<FLogEntry> LogEntries;
	
	/** Add a log entry with automatic size management */
	void AddLogEntry(const FLogEntry& Entry);
	
	/** Manage log size to prevent memory issues */
	void ManageLogSize();
	
	/** Format diagnostic information for error messages */
	std::string FormatDiagnosticInfo(const std::string& ErrorMessage, 
		const std::string& Context) const;
};

/**
 * Global logging instance for easy access throughout the application
 */
extern std::unique_ptr<FLoggingSystem> GLoggingSystem;

/**
 * Convenience macros for logging
 */
#define LOG_INFO(Message, ...) if (GLoggingSystem) GLoggingSystem->LogInfo(Message, ##__VA_ARGS__)
#define LOG_WARNING(Message, ...) if (GLoggingSystem) GLoggingSystem->LogWarning(Message, ##__VA_ARGS__)
#define LOG_ERROR(Message, ...) if (GLoggingSystem) GLoggingSystem->LogError(Message, ##__VA_ARGS__)
#define LOG_SUCCESS(Message, ...) if (GLoggingSystem) GLoggingSystem->LogSuccess(Message, ##__VA_ARGS__)
#define LOG_DEBUG(Message, ...) if (GLoggingSystem) GLoggingSystem->LogDebug(Message, ##__VA_ARGS__)