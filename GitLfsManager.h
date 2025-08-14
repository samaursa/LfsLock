#pragma once

#include "GitCommands.h"
#include "LockData.h"
#include "TableComponent.h"
#include "HeaderComponent.h"
#include "FooterComponent.h"
#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <memory>
#include <set>
#include <future>

/**
 * Main application class managing the Git LFS UI
 */
class FGitLFSManager
{
public:
	/** UI modes */
	enum class EUIMode
	{
		Normal,
		Search,
		Command
	};

	/** Constructor with optional repository path */
	explicit FGitLFSManager(const std::string& InRepoPath = "");

	/** Destructor */
	~FGitLFSManager();

	/** Create and return the main UI component */
	ftxui::Component CreateComponent();

	/** Run the application */
	void Run();

	/** Public methods for testing */
	EUIMode GetUIMode() const;
	const std::vector<std::string>& GetLogLines() const;
	const std::string& GetSearchText() const;
	const std::string& GetCommandText() const;
	void SetSearchText(const std::string& Text);
	void AddLogMessage(const std::string& Message);
	std::shared_ptr<FTableComponent> GetTableComponent();

private:
	/** Git command handler */
	std::unique_ptr<FGitCommands> GitCommands;

	/** UI Components */
	std::shared_ptr<FTableComponent> Table;
	std::unique_ptr<FHeaderComponent> Header;

	/** Current lock data */
	FLockInfoArray CurrentLocks;
	std::string SearchText;
	std::string CommandText;
	bool bIsLoading;
	EUIMode CurrentMode;
	
	/** Git LFS availability cache */
	bool bLfsAvailabilityChecked;
	bool bLfsAvailable;

	/** Structure to track unlock operations */
	struct FUnlockOperation
	{
		std::future<bool> Future;
		std::string FilePath;
		bool bForceUnlock;
		
		FUnlockOperation(std::future<bool>&& InFuture, const std::string& InFilePath, bool bInForceUnlock)
			: Future(std::move(InFuture)), FilePath(InFilePath), bForceUnlock(bInForceUnlock) {}
	};

	/** Async operation futures */
	std::future<FLockInfoArray> ListLocksFuture;
	std::vector<FUnlockOperation> UnlockOperations;

	/** Main UI component */
	ftxui::Component MainComponent;
	
	/** Screen reference for triggering UI refreshes */
	ftxui::ScreenInteractive* Screen;

	/** UI event handlers */
	void OnRefresh();
	void OnUnlockSelected();
	void OnForceUnlockSelected();
	void OnRowToggle(int Index);
	void OnClearLog();
	void OnQuit();

	/** Mode management */
	void EnterSearchMode();
	void EnterCommandMode();
	void ExitCurrentMode();
	void CommitSearch();
	void CommitCommand();

	/** Background operations */
	void RefreshLocks();
	void UnlockCurrentFile(bool bForce);
	void UnlockFiles(bool bForce);

	/** Utility functions */
	void AddErrorMessage(const std::string& Message);
	void CheckAsyncOperations();
	FLockInfoArray GetFilteredLocks();
	
	/** Callback to trigger UI refresh when async operations complete */
	void TriggerUIRefresh();

	/** Create main layout */
	ftxui::Element CreateLayout();
	
	/** Create log display section */
	ftxui::Element CreateLogSection();
};
