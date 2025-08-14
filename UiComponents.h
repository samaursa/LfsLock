#pragma once

#include "LockData.h"
#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>
#include <map>
#include <set>

/**
 * UI utility functions and components for FTXUI
 */
class FUIComponents
{
public:
	/** Color palette for user differentiation */
	static const std::vector<ftxui::Color> UserColors;

	/** Create a table component for lock data */
	static ftxui::Element CreateLockTable(
		const FLockInfoArray& Locks,
		const std::set<int>& SelectedIndices,
		const std::string& FilterText = ""
	);

	/** Create search input component */
	static ftxui::Component CreateSearchInput(std::string& SearchText);

	/** Create repository path input component */
	static ftxui::Component CreateRepoPathInput(std::string& RepoPath);

	/** Create button row component */
	static ftxui::Component CreateButtonRow(
		std::function<void()> OnListLocks,
		std::function<void()> OnUnlock,
		std::function<void()> OnForceUnlock,
		bool bButtonsEnabled = true
	);

	/** Create log viewer component */
	static ftxui::Component CreateLogViewer(const std::vector<std::string>& LogLines);

	/** Get color for user */
	static ftxui::Color GetUserColor(const std::string& User);

	/** Filter locks based on search text */
	static FLockInfoArray FilterLocks(const FLockInfoArray& Locks, const std::string& FilterText);

	/** Create selection checkbox for table row */
	static ftxui::Component CreateRowCheckbox(bool& bSelected);

private:
	/** User to color mapping */
	static std::map<std::string, ftxui::Color> UserColorMap;
	static int ColorIndex;
};