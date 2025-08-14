#pragma once

#include "GitCommands.h"
#include "LockData.h"
#include <ftxui/component/component.hpp>
#include <memory>
#include <set>
#include <future>

/**
 * Main application class managing the Git LFS UI
 */
class FGitLFSManager
{
public:
	/** Constructor */
	FGitLFSManager();

	/** Destructor */
	~FGitLFSManager();

	/** Create and return the main UI component */
	ftxui::Component CreateComponent();

	/** Run the application */
	void Run();

private:
	/** Git command handler */
	std::unique_ptr<FGitCommands> GitCommands;

	/** Current lock data */
	FLockInfoArray CurrentLocks;

	/** Selected lock indices */
	std::set<int> SelectedIndices;

	/** UI state */
	std::string SearchText;
	std::string RepoPath;
	std::vector<std::string> LogLines;
	bool bIsLoading;
	bool bButtonsEnabled;

	/** Async operation futures */
	std::future<FLockInfoArray> ListLocksFuture;
	std::vector<std::future<bool>> UnlockFutures;

	/** Main UI component */
	ftxui::Component MainComponent;

	/** UI event handlers */
	void OnListLocks();
	void OnUnlockSelected();
	void OnForceUnlockSelected();
	void OnRowClicked(int Index);
	void OnSearchChanged();

	/** Background operations */
	void RefreshLocks();
	void UnlockFiles(bool bForce);

	/** Utility functions */
	void AddLogMessage(const std::string& Message);
	void AddErrorMessage(const std::string& Message);
	void ClearLog();
	void UpdateButtonStates();
	void CheckAsyncOperations();
	FLockInfoArray GetFilteredLocks() const;

	/** Create UI components */
	ftxui::Component CreateTableComponent();
	ftxui::Component CreateControlsComponent();
	ftxui::Element CreateStatusBar() const;
};