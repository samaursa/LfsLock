#pragma once

#include "LockData.h"
#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>
#include <map>
#include <functional>
#include <set>

/**
 * Sidebar component with search and user filters
 */
class FSidebarComponent
{
public:
	/** Constructor */
	FSidebarComponent(
		std::string& InSearchText,
		bool& InSearchMode,
		std::function<void()> OnRefresh,
		std::function<void()> OnUnlock,
		std::function<void()> OnForceUnlock,
		std::function<void()> OnCopyPaths
	);

	/** Create the sidebar component */
	ftxui::Component CreateComponent();

	/** Update user list from lock data */
	void UpdateUsers(const FLockInfoArray& Locks);

	/** Get selected users for filtering */
	std::set<std::string> GetSelectedUsers() const;

	/** Update button states */
	void SetButtonsEnabled(bool bEnabled);

private:
	/** References */
	std::string& SearchText;
	bool& bSearchMode;

	/** Callbacks */
	std::function<void()> OnRefreshCallback;
	std::function<void()> OnUnlockCallback;
	std::function<void()> OnForceUnlockCallback;
	std::function<void()> OnCopyPathsCallback;

	/** User data */
	struct FUserInfo
	{
		std::string Name;
		int Count;
		bool bSelected;
		ftxui::Color Color;
	};
	std::vector<FUserInfo> Users;
	bool bButtonsEnabled;
	
	/** Search component */
	ftxui::Component SearchInput;
	
	/** User filter components */
	std::vector<ftxui::Component> UserCheckboxes;

	/** Create user filter section */
	ftxui::Component CreateUserFilters();

	/** Create action buttons */
	ftxui::Component CreateActionButtons();
};