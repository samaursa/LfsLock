#include "SidebarComponent.h"
#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>
#include <algorithm>
#include <set>

using namespace ftxui;

FSidebarComponent::FSidebarComponent(
	std::string& InSearchText,
	bool& InSearchMode,
	std::function<void()> OnRefresh,
	std::function<void()> OnUnlock,
	std::function<void()> OnForceUnlock,
	std::function<void()> OnCopyPaths)
	: SearchText(InSearchText)
	, bSearchMode(InSearchMode)
	, OnRefreshCallback(OnRefresh)
	, OnUnlockCallback(OnUnlock)
	, OnForceUnlockCallback(OnForceUnlock)
	, OnCopyPathsCallback(OnCopyPaths)
	, bButtonsEnabled(true)
{
}

Component FSidebarComponent::CreateComponent()
{
	SearchInput = Input(&SearchText, "🔍 Search files, users, paths...");
	auto ActionButtons = CreateActionButtons();
	auto UserFilters = CreateUserFilters();

	auto MainContainer = Container::Vertical({SearchInput, UserFilters, ActionButtons});

	return Renderer(MainContainer, [=] {
		Elements SidebarElements;
		
		// Search section with enhanced styling
		SidebarElements.push_back(
			hbox({
				text("🔍 ") | color(Color::Blue),
				text("SEARCH") | bold | color(Color::White)
			}) | bgcolor(Color::RGB(50, 50, 50))
		);
		SidebarElements.push_back(separator());
		
		auto SearchElement = SearchInput->Render();
		if (bSearchMode)
		{
			SearchElement = SearchElement | focus | border;
		}
		SidebarElements.push_back(SearchElement);
		
		// Show search results info with better styling
		if (!SearchText.empty())
		{
			SidebarElements.push_back(
				text("Press Esc to clear") | dim | color(Color::Yellow)
			);
		}
		else
		{
			SidebarElements.push_back(
				text("Press '/' to search") | dim | color(Color::GrayLight)
			);
		}
		
		SidebarElements.push_back(separator());
		
		// User filters section
		SidebarElements.push_back(UserFilters->Render());
		
		SidebarElements.push_back(separator());
		
		// Action buttons
		SidebarElements.push_back(ActionButtons->Render());

		return vbox(SidebarElements);
	}) | CatchEvent([this](Event event) {
		// Handle search mode events
		if (bSearchMode)
		{
			if (event == Event::Return || event == Event::Tab)
			{
				bSearchMode = false;
				return true;
			}
		}
		return false;
	});
}

void FSidebarComponent::UpdateUsers(const FLockInfoArray& Locks)
{
	std::map<std::string, int> UserCounts;

	// Count locks per user
	for (const auto& Lock : Locks)
	{
		UserCounts[Lock.User]++;
	}

	// Update user list while preserving selections
	std::set<std::string> PreviousSelections = GetSelectedUsers();
	Users.clear();
	UserCheckboxes.clear();

	const std::vector<Color> UserColors = {
		Color::RGB(255, 107, 107), // Red
		Color::RGB(78, 205, 196),  // Teal
		Color::RGB(69, 183, 209),  // Blue
		Color::RGB(249, 202, 36),  // Yellow
		Color::RGB(108, 92, 231),  // Purple
		Color::RGB(255, 159, 67),  // Orange
		Color::RGB(129, 236, 236), // Cyan
		Color::RGB(255, 121, 198)  // Pink
	};

	int ColorIndex = 0;
	for (const auto& [UserName, Count] : UserCounts)
	{
		FUserInfo UserInfo;
		UserInfo.Name = UserName;
		UserInfo.Count = Count;
		UserInfo.bSelected = PreviousSelections.empty() || PreviousSelections.find(UserName) != PreviousSelections.end();
		UserInfo.Color = UserColors[ColorIndex % UserColors.size()];
		ColorIndex++;

		Users.push_back(UserInfo);
	}

	// Sort by count descending
	std::sort(Users.begin(), Users.end(),
		[](const FUserInfo& A, const FUserInfo& B) { return A.Count > B.Count; });
		
	// Create checkboxes for each user
	for (auto& User : Users)
	{
		UserCheckboxes.push_back(Checkbox(&User.Name, &User.bSelected));
	}
}

std::set<std::string> FSidebarComponent::GetSelectedUsers() const
{
	std::set<std::string> Selected;
	for (const auto& User : Users)
	{
		if (User.bSelected)
		{
			Selected.insert(User.Name);
		}
	}
	return Selected;
}

void FSidebarComponent::SetButtonsEnabled(bool bEnabled)
{
	bButtonsEnabled = bEnabled;
}

Component FSidebarComponent::CreateUserFilters()
{
	if (Users.empty() || UserCheckboxes.empty())
	{
		return Renderer([] {
			return vbox({
				text("USERS") | bold | color(Color::GrayLight),
				separator(),
				text("No users found") | dim
			});
		});
	}

	auto UserContainer = Container::Vertical(UserCheckboxes);

	return Renderer(UserContainer, [this, UserContainer] {
		Elements UserElements;
		UserElements.push_back(
			hbox({
				text("👥 ") | color(Color::Green),
				text("USERS") | bold | color(Color::White)
			}) | bgcolor(Color::RGB(50, 50, 50))
		);
		UserElements.push_back(separator());

		if (Users.empty())
		{
			UserElements.push_back(
				text("No users found") | dim | color(Color::GrayLight) | center
			);
		}
		else
		{
			for (size_t i = 0; i < Users.size() && i < UserCheckboxes.size(); ++i)
			{
				const auto& User = Users[i];
				auto UserRow = hbox({
					text("●") | color(User.Color),
					text(" "),
					UserCheckboxes[i]->Render(),
					filler(),
					text("(" + std::to_string(User.Count) + ")") | color(Color::GrayLight) | bold
				});
				UserElements.push_back(UserRow);
			}
		}

		return vbox(UserElements);
	});
}

Component FSidebarComponent::CreateActionButtons()
{
	auto RefreshButton = Button("🔄 Refresh (R)", OnRefreshCallback);
	auto UnlockButton = Button("🔓 Unlock Selected (U)", OnUnlockCallback);
	auto ForceUnlockButton = Button("⚠️ Force Unlock (Shift+U)", OnForceUnlockCallback);
	auto CopyButton = Button("📋 Copy Paths", OnCopyPathsCallback);

	auto ButtonContainer = Container::Vertical({
		RefreshButton,
		UnlockButton,
		ForceUnlockButton,
		CopyButton
	});

	return Renderer(ButtonContainer, [=] {
		auto ButtonStyle = bButtonsEnabled ? nothing : dim;
		return vbox({
			hbox({
				text("⚡ ") | color(Color::Yellow),
				text("ACTIONS") | bold | color(Color::White)
			}) | bgcolor(Color::RGB(50, 50, 50)),
			separator(),
			RefreshButton->Render() | ButtonStyle | border,
			text("") | size(HEIGHT, EQUAL, 1),
			UnlockButton->Render() | ButtonStyle | border,
			text("") | size(HEIGHT, EQUAL, 1),
			ForceUnlockButton->Render() | ButtonStyle | border | color(Color::Red),
			text("") | size(HEIGHT, EQUAL, 1),
			CopyButton->Render() | ButtonStyle | border
		});
	});
}