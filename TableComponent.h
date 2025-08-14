#pragma once

#include "LockData.h"
#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>
#include <set>
#include <map>
#include <functional>
#include <chrono>

/**
 * Main table component for displaying locks
 */
class FTableComponent
{
public:
	/** Constructor */
	FTableComponent(
		std::function<void(int)> OnRowToggle,
		std::function<FLockInfoArray()> GetFilteredLocks,
		std::function<std::string()> GetSearchText
	);

	/** Create the table component */
	ftxui::Component CreateComponent();

	/** Navigation and selection */
	void MoveCursor(int Delta);
	void SetCursor(int Index);
	void ToggleSelection();
	void ToggleSelection(int Index);
	void SelectRange(int Start, int End);
	void SelectAll();
	void ClearSelections();

	/** Visual mode */
	void SetVisualMode(bool bEnabled);
	bool IsVisualMode() const { return bVisualMode; }

	/** Get current state */
	int GetCursor() const { return Cursor; }
	const std::set<int>& GetSelectedIndices() const { return SelectedIndices; }
	int GetVisualStart() const { return VisualStart; }
	
	/** Check if waiting for second 'g' in gg sequence */
	bool IsWaitingForSecondG() const { return bWaitingForSecondG; }
	
	/** Reset navigation state (useful for testing) */
	void ResetNavigationState();

	/** Get user color (public for testing) */
	ftxui::Color GetUserColor(const std::string& User) const;
	
	/** Get color assignment statistics for testing */
	static std::map<std::string, ftxui::Color> GetUserColorAssignments();
	
	/** Clear color assignments for testing */
	static void ClearUserColorAssignments();
	
	/** Helper function to compare colors for testing */
	static bool ColorsEqual(const ftxui::Color& Color1, const ftxui::Color& Color2);
	
	/** Get color index for a user (for testing) */
	size_t GetUserColorIndex(const std::string& User) const;
	
	/** Calculate responsive column widths based on terminal size */
	struct ColumnWidths
	{
		int CursorWidth = 2;
		int UserWidth = 15;
		int FileWidth = 30;
		int StatusWidth = 12;
		// Path width is flexible
	};
	
	ColumnWidths CalculateColumnWidths() const;

private:
	/** Callbacks */
	std::function<void(int)> OnRowToggleCallback;
	std::function<FLockInfoArray()> GetFilteredLocksCallback;
	std::function<std::string()> GetSearchTextCallback;

	/** State */
	int Cursor;
	std::set<int> SelectedIndices;
	bool bVisualMode;
	int VisualStart;
	
	/** Navigation state for multi-key sequences */
	bool bWaitingForSecondG;
	std::chrono::steady_clock::time_point LastGPressTime;

	/** Create table header */
	ftxui::Element CreateHeader() const;

	/** Create table rows */
	ftxui::Elements CreateRows() const;
	
	/** Highlight search matches in text */
	ftxui::Element HighlightSearchMatches(const std::string& Text, const std::string& SearchTerm) const;
};