#include "GitLFSManager.h"
#include "LoggingSystem.h"
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <filesystem>
#include <algorithm>

using namespace ftxui;

FGitLFSManager::FGitLFSManager(const std::string& InRepoPath)
	: bIsLoading(false)
	, CurrentMode(EUIMode::Normal)
	, bLfsAvailabilityChecked(false)
	, bLfsAvailable(false)
	, Screen(nullptr)
{
	// Use provided path or auto-detect repository path
	std::string RepoPath = InRepoPath;
	if (RepoPath.empty())
	{
		RepoPath = FGitCommands::FindGitRepoRoot();
		if (RepoPath.empty())
		{
			RepoPath = std::filesystem::current_path().string();
		}
	}

	GitCommands = std::make_unique<FGitCommands>(RepoPath);

	// Initialize components
	Table = std::make_shared<FTableComponent>(
		[this](int Index) { OnRowToggle(Index); },
		[this] { return GetFilteredLocks(); },
		[this] { return SearchText; }
	);

	Header = std::make_unique<FHeaderComponent>(RepoPath);

	LOG_INFO("Git LFS Manager started", "System");
	LOG_INFO("Repository: " + RepoPath, "System");
	LOG_INFO("Press 'r' to refresh locks, 'q' to quit", "Help");

	// Perform initial refresh to populate the interface
	RefreshLocks();
}

FGitLFSManager::~FGitLFSManager() = default;

Component FGitLFSManager::CreateComponent()
{
	auto TableComponent = Table->CreateComponent();

	// Create search input component
	auto SearchInput = Input(&SearchText, "");
	auto CommandInput = Input(&CommandText, "");

	// Create a simple container - we'll handle focus manually
	MainComponent = Container::Vertical({
		TableComponent,
		SearchInput,
		CommandInput
	});

	return Renderer(MainComponent, [this, TableComponent, SearchInput, CommandInput]
	{
		// Check for completed async operations
		CheckAsyncOperations();

		const auto& Selected = Table->GetSelectedIndices();

		Elements MainElements;

		// Header
		MainElements.push_back(Header->CreateElement(CurrentLocks.size(), Selected.size(), bIsLoading));
		MainElements.push_back(separator());

		// Create fixed-height log section first
		auto LogElement = CreateLogSection() | size(HEIGHT, EQUAL, 20);

		// Create table section with scrolling
		auto TableElement = TableComponent->Render() | flex;

		// Main content area - structured to preserve log height
		auto MainContentArea = vbox({
			TableElement,  // Already has flex modifier
			separator(),
			LogElement  // No flex modifier - keeps fixed size
		});

		MainElements.push_back(MainContentArea | flex);

		// Command line area
		MainElements.push_back(separator());

		// Status/Command line
		if (CurrentMode == EUIMode::Search)
		{
			auto SearchLine = hbox({
				text("/") | color(Color::Yellow),
				SearchInput->Render() | flex
			});
			MainElements.push_back(SearchLine);
		}
		else if (CurrentMode == EUIMode::Command)
		{
			auto CommandLine = hbox({
				text(":") | color(Color::Yellow),
				CommandInput->Render() | flex
			});
			MainElements.push_back(CommandLine);
		}
		else
		{
			// Show status line with recent log message
			std::string StatusMessage = GLoggingSystem->GetMostRecentMessage();
			MainElements.push_back(text(StatusMessage) | color(Color::GrayLight));
		}

		// Footer with key bindings
		MainElements.push_back(FFooterComponent::CreateElement(Table->IsVisualMode()));

		return vbox(MainElements) | border;
	}) | CatchEvent([this, TableComponent, SearchInput, CommandInput](Event event) {
		// Handle different modes
		if (CurrentMode == EUIMode::Search)
		{
			if (event == Event::Return)
			{
				CommitSearch();
				return true;
			}
			if (event == Event::Escape)
			{
				ExitCurrentMode();
				return true;
			}
			// Forward all other events to search input
			return SearchInput->OnEvent(event);
		}
		else if (CurrentMode == EUIMode::Command)
		{
			if (event == Event::Return)
			{
				CommitCommand();
				return true;
			}
			if (event == Event::Escape)
			{
				ExitCurrentMode();
				return true;
			}
			// Forward all other events to command input
			return CommandInput->OnEvent(event);
		}
		else // Normal mode
		{
			// Search activation
			if (event == Event::Character('/'))
			{
				EnterSearchMode();
				return true;
			}

			// Command activation
			if (event == Event::Character(':'))
			{
				EnterCommandMode();
				return true;
			}

			// Vim-like shortcuts
			if (event == Event::Character('r'))
			{
				OnRefresh();
				return true;
			}
			if (event == Event::Character('u'))
			{
				OnUnlockSelected();
				return true;
			}
			if (event == Event::Character('U'))
			{
				OnForceUnlockSelected();
				return true;
			}
			if (event == Event::Character('c'))
			{
				OnClearLog();
				return true;
			}
			if (event == Event::Character('q'))
			{
				OnQuit();
				return true;
			}

			// Escape key handling
			if (event == Event::Escape)
			{
				// If there's an active search, clear it while maintaining cursor position
				if (!SearchText.empty())
				{
					SearchText.clear();
					LOG_INFO("Search cleared", "UI");
					return true;
				}
				
				// Clear all selections and exit modes
				Table->ClearSelections();
				Table->SetVisualMode(false);
				return true;
			}

			// Handle navigation keys
			if (event == Event::Character('j') || event == Event::ArrowDown)
			{
				Table->MoveCursor(1);
				return true;
			}
			if (event == Event::Character('k') || event == Event::ArrowUp)
			{
				Table->MoveCursor(-1);
				return true;
			}
			if (event == Event::Character('g'))
			{
				static std::chrono::steady_clock::time_point LastGPressTime;
				static bool bWaitingForSecondG = false;

				auto now = std::chrono::steady_clock::now();
				if (bWaitingForSecondG)
				{
					// Check if second 'g' came within reasonable time (500ms)
					if (std::chrono::duration_cast<std::chrono::milliseconds>(now - LastGPressTime).count() < 500)
					{
						Table->SetCursor(0); // Go to first row
						bWaitingForSecondG = false;
						return true;
					}
				}
				// First 'g' or timeout - start waiting for second 'g'
				bWaitingForSecondG = true;
				LastGPressTime = now;
				return true;
			}
			if (event == Event::Character('G'))
			{
				auto FilteredLocks = GetFilteredLocks();
				if (!FilteredLocks.empty())
				{
					Table->SetCursor(static_cast<int>(FilteredLocks.size()) - 1); // Go to last row
				}
				return true;
			}

			if (event == Event::Character('v'))
			{
				Table->SetVisualMode(!Table->IsVisualMode());
				return true;
			}
			if (event == Event::Character('V'))
			{
				Table->SelectAll();
				return true;
			}
			if (event == Event::PageUp)
			{
				Table->MoveCursor(-10);
				return true;
			}
			if (event == Event::PageDown)
			{
				Table->MoveCursor(10);
				return true;
			}
			// Ctrl+Arrow keys for faster navigation
			if (event == Event::ArrowUpCtrl)
			{
				Table->MoveCursor(-5);
				return true;
			}
			if (event == Event::ArrowDownCtrl)
			{
				Table->MoveCursor(5);
				return true;
			}
			// Vim-style half-page navigation
			if (event == Event::Character(static_cast<char>(21))) // Ctrl+U
			{
				Table->MoveCursor(-15); // Half page up
				return true;
			}
			if (event == Event::Character(static_cast<char>(4))) // Ctrl+D
			{
				Table->MoveCursor(15); // Half page down
				return true;
			}
			if (event == Event::Home)
			{
				Table->SetCursor(0);
				return true;
			}
			if (event == Event::End)
			{
				auto FilteredLocks = GetFilteredLocks();
				if (!FilteredLocks.empty())
				{
					Table->SetCursor(static_cast<int>(FilteredLocks.size()) - 1);
				}
				return true;
			}

			// If no specific handling, don't consume the event
			return false;
		}
	});
}

void FGitLFSManager::Run()
{
	auto ScreenInstance = ScreenInteractive::Fullscreen();
	Screen = &ScreenInstance;
	ScreenInstance.Loop(CreateComponent());
}

void FGitLFSManager::OnRefresh()
{
	if (bIsLoading) return;

	LOG_INFO("User requested lock refresh", "UI");

	// Reset LFS availability cache on refresh in case Git LFS was installed
	bLfsAvailabilityChecked = false;

	RefreshLocks();
}

void FGitLFSManager::OnUnlockSelected()
{
	auto FilteredLocks = GetFilteredLocks();
	int CursorPos = Table->GetCursor();

	if (FilteredLocks.empty() || CursorPos < 0 || CursorPos >= static_cast<int>(FilteredLocks.size()))
	{
		LOG_WARNING("No valid file at cursor position for unlock operation", "UI");
		return;
	}

	if (bIsLoading)
	{
		LOG_WARNING("Cannot unlock files while another operation is in progress", "UI");
		return;
	}

	// Check if we're in visual mode and have a range selected
	if (Table->IsVisualMode())
	{
		UnlockFiles(false);
	}
	else
	{
		// Unlock just the file at cursor position
		UnlockCurrentFile(false);
	}
}

void FGitLFSManager::OnForceUnlockSelected()
{
	auto FilteredLocks = GetFilteredLocks();
	int CursorPos = Table->GetCursor();

	if (FilteredLocks.empty() || CursorPos < 0 || CursorPos >= static_cast<int>(FilteredLocks.size()))
	{
		LOG_WARNING("No valid file at cursor position for force unlock operation", "UI");
		return;
	}

	if (bIsLoading)
	{
		LOG_WARNING("Cannot force unlock files while another operation is in progress", "UI");
		return;
	}

	// Check if we're in visual mode and have a range selected
	if (Table->IsVisualMode())
	{
		UnlockFiles(true);
	}
	else
	{
		// Force unlock just the file at cursor position
		UnlockCurrentFile(true);
	}
}

void FGitLFSManager::OnQuit()
{
	// Cancel any ongoing operations
	GitCommands->CancelAllOperations();

	// Exit the application
	exit(0);
}

void FGitLFSManager::OnClearLog()
{
	GLoggingSystem->ClearLog();
}

void FGitLFSManager::EnterSearchMode()
{
	CurrentMode = EUIMode::Search;
	SearchText.clear();
	LOG_INFO("Entered search mode", "UI");
}

void FGitLFSManager::EnterCommandMode()
{
	CurrentMode = EUIMode::Command;
	CommandText.clear();
	LOG_INFO("Entered command mode", "UI");
}

void FGitLFSManager::ExitCurrentMode()
{
	if (CurrentMode == EUIMode::Search)
	{
		SearchText.clear();
		LOG_INFO("Search cancelled", "UI");
	}
	else if (CurrentMode == EUIMode::Command)
	{
		CommandText.clear();
		LOG_INFO("Command cancelled", "UI");
	}

	CurrentMode = EUIMode::Normal;
}

void FGitLFSManager::CommitSearch()
{
	CurrentMode = EUIMode::Normal;
	if (SearchText.empty())
	{
		LOG_INFO("Search cleared", "UI");
	}
	else
	{
		LOG_INFO("Searching for: " + SearchText, "UI");
	}
}

void FGitLFSManager::CommitCommand()
{
	CurrentMode = EUIMode::Normal;

	// Process command
	if (CommandText == "q" || CommandText == "quit")
	{
		OnQuit();
	}
	else if (CommandText == "r" || CommandText == "refresh")
	{
		OnRefresh();
	}
	else if (CommandText == "clear")
	{
		OnClearLog();
	}
	else if (CommandText.empty())
	{
		LOG_INFO("Empty command", "UI");
	}
	else
	{
		LOG_WARNING("Unknown command: " + CommandText, "UI");
	}

	CommandText.clear();
}

// Public methods for testing
FGitLFSManager::EUIMode FGitLFSManager::GetUIMode() const
{
	return CurrentMode;
}

const std::vector<std::string>& FGitLFSManager::GetLogLines() const
{
	// Return formatted log entries from the logging system
	static std::vector<std::string> FormattedEntries;
	FormattedEntries = GLoggingSystem->GetFormattedLogEntries();
	return FormattedEntries;
}

const std::string& FGitLFSManager::GetSearchText() const
{
	return SearchText;
}

const std::string& FGitLFSManager::GetCommandText() const
{
	return CommandText;
}

void FGitLFSManager::SetSearchText(const std::string& Text)
{
	SearchText = Text;
}

std::shared_ptr<FTableComponent> FGitLFSManager::GetTableComponent()
{
	return Table;
}

void FGitLFSManager::OnRowToggle(int Index)
{
	// The actual toggle logic is now handled in TableComponent::ToggleSelection(int Index)
	// This callback can be used for additional logic if needed in the future
}

void FGitLFSManager::RefreshLocks()
{
	LOG_INFO("Checking repository validity", "System");

	if (!GitCommands->IsValidGitRepo())
	{
		LOG_ERROR("Not a valid Git repository: " + GitCommands->GetRepoPath(), "System");
		LOG_WARNING(GLoggingSystem->CreateGuidanceMessage("not_git_repo", GitCommands->GetRepoPath()), "Guidance");
		return;
	}

	LOG_INFO("Repository is valid, starting lock refresh", "System");
	bIsLoading = true;
	
	// Create a callback that triggers UI refresh when the operation completes
	auto CompletionCallback = [this]() {
		TriggerUIRefresh();
	};
	
	ListLocksFuture = GitCommands->ListLocksAsync({}, CompletionCallback);
}

void FGitLFSManager::UnlockCurrentFile(bool bForce)
{
	auto FilteredLocks = GetFilteredLocks();
	int CursorPos = Table->GetCursor();

	if (CursorPos < 0 || CursorPos >= static_cast<int>(FilteredLocks.size()))
	{
		LOG_ERROR("Invalid cursor position for unlock operation", "UI");
		return;
	}

	const auto& Lock = FilteredLocks[CursorPos];
	std::string FilePath = Lock.GetFullPath();
	std::string Operation = bForce ? "Force unlocking" : "Unlocking";

	// Validate repository state before starting operations
	if (!GitCommands->IsValidGitRepo())
	{
		LOG_ERROR("Cannot unlock file: Not a valid Git repository", "System");
		LOG_WARNING(GLoggingSystem->CreateGuidanceMessage("not_git_repo"), "Guidance");
		return;
	}

	// Check Git LFS availability with cached result to avoid repeated checks
	if (!bLfsAvailabilityChecked)
	{
		bLfsAvailable = GitCommands->IsGitLfsAvailable();
		bLfsAvailabilityChecked = true;

		if (!bLfsAvailable)
		{
			LOG_ERROR("Git LFS is not available on this system", "System");
			LOG_WARNING(GLoggingSystem->CreateGuidanceMessage("git_lfs_not_found"), "Guidance");
		}
	}

	if (!bLfsAvailable)
	{
		LOG_ERROR("Cannot unlock file: Git LFS is not available", "System");
		return;
	}

	LOG_INFO(Operation + " file: " + FilePath, "Operation");

	bIsLoading = true;

	// Create error callback that includes file path for better error reporting
	auto ErrorCallback = [this, FilePath, bForce](const std::string& Error) {
		std::string Operation = bForce ? "Force unlock" : "Unlock";
		LOG_ERROR(Operation + " failed for '" + FilePath + "'", "Operation", Error);
	};

	if (bForce)
	{
		UnlockOperations.emplace_back(
			GitCommands->ForceUnlockFileAsync(FilePath, ErrorCallback, {}, [this]() { TriggerUIRefresh(); }),
			FilePath,
			true
		);
	}
	else
	{
		UnlockOperations.emplace_back(
			GitCommands->UnlockFileAsync(FilePath, ErrorCallback, {}, [this]() { TriggerUIRefresh(); }),
			FilePath,
			false
		);
	}
}

void FGitLFSManager::UnlockFiles(bool bForce)
{
	// This method is used for visual mode - unlock the visual range
	if (!Table->IsVisualMode())
	{
		LOG_ERROR("UnlockFiles called but not in visual mode", "UI");
		return;
	}

	auto FilteredLocks = GetFilteredLocks();
	int VisualStart = Table->GetVisualStart();
	int VisualEnd = Table->GetCursor();

	// Ensure proper range
	if (VisualStart > VisualEnd)
	{
		std::swap(VisualStart, VisualEnd);
	}

	if (VisualStart < 0 || VisualEnd >= static_cast<int>(FilteredLocks.size()))
	{
		LOG_ERROR("Invalid visual selection range for unlock operation", "UI");
		return;
	}

	std::string Operation = bForce ? "Force unlocking" : "Unlocking";
	int FileCount = VisualEnd - VisualStart + 1;

	// Validate repository state before starting operations
	if (!GitCommands->IsValidGitRepo())
	{
		LOG_ERROR("Cannot unlock files: Not a valid Git repository", "System");
		LOG_WARNING(GLoggingSystem->CreateGuidanceMessage("not_git_repo"), "Guidance");
		return;
	}

	// Check Git LFS availability with cached result to avoid repeated checks
	if (!bLfsAvailabilityChecked)
	{
		bLfsAvailable = GitCommands->IsGitLfsAvailable();
		bLfsAvailabilityChecked = true;

		if (!bLfsAvailable)
		{
			LOG_ERROR("Git LFS is not available on this system", "System");
			LOG_WARNING(GLoggingSystem->CreateGuidanceMessage("git_lfs_not_found"), "Guidance");
		}
	}

	if (!bLfsAvailable)
	{
		LOG_ERROR("Cannot unlock files: Git LFS is not available", "System");
		return;
	}

	LOG_INFO(Operation + " " + std::to_string(FileCount) + " file(s) in visual selection", "Operation");

	bIsLoading = true;

	// Start async unlock operations for the visual range
	for (int Index = VisualStart; Index <= VisualEnd; ++Index)
	{
		const auto& Lock = FilteredLocks[Index];
		std::string FilePath = Lock.GetFullPath();

		LOG_INFO("  - " + FilePath, "Operation");

		// Create error callback that includes file path for better error reporting
		auto ErrorCallback = [this, FilePath, bForce](const std::string& Error) {
			std::string Operation = bForce ? "Force unlock" : "Unlock";
			LOG_ERROR(Operation + " failed for '" + FilePath + "'", "Operation", Error);
		};

		if (bForce)
		{
			UnlockOperations.emplace_back(
				GitCommands->ForceUnlockFileAsync(FilePath, ErrorCallback, {}, [this]() { TriggerUIRefresh(); }),
				FilePath,
				true
			);
		}
		else
		{
			UnlockOperations.emplace_back(
				GitCommands->UnlockFileAsync(FilePath, ErrorCallback, {}, [this]() { TriggerUIRefresh(); }),
				FilePath,
				false
			);
		}
	}
}

void FGitLFSManager::AddLogMessage(const std::string& Message)
{
	// Delegate to the logging system
	LOG_INFO(Message, "Legacy");
}

void FGitLFSManager::AddErrorMessage(const std::string& Message)
{
	// Delegate to the logging system
	LOG_ERROR(Message, "Legacy");
}

void FGitLFSManager::CheckAsyncOperations()
{
	// Check list locks operation
	if (ListLocksFuture.valid() &&
		ListLocksFuture.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
	{
		// Store current cursor position before refresh
		int PreviousCursor = Table->GetCursor();
		
		CurrentLocks = ListLocksFuture.get();
		Table->ClearSelections();
		
		// Restore cursor position, but clamp to valid range
		if (!CurrentLocks.empty())
		{
			int MaxIndex = static_cast<int>(CurrentLocks.size()) - 1;
			int RestoredCursor = std::min(PreviousCursor, MaxIndex);
			Table->SetCursor(RestoredCursor);
		}
		else
		{
			Table->SetCursor(0);
		}

		LOG_SUCCESS("Found " + std::to_string(CurrentLocks.size()) + " locked file(s)", "System");

		bIsLoading = false;
	}

	// Check unlock operations
	int CompletedOperations = 0;
	int SuccessfulOperations = 0;

	for (auto It = UnlockOperations.begin(); It != UnlockOperations.end();)
	{
		if (It->Future.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
		{
			bool bSuccess = It->Future.get();
			CompletedOperations++;

			if (bSuccess)
			{
				SuccessfulOperations++;
				std::string Operation = It->bForceUnlock ? "Force unlocked" : "Unlocked";
				LOG_SUCCESS(Operation + " successfully: " + It->FilePath, "Operation");
			}
			// Note: Error details were already logged by the error callback with full details

			It = UnlockOperations.erase(It);
		}
		else
		{
			++It;
		}
	}

	// Log completion summary if operations completed
	if (CompletedOperations > 0)
	{
		LOG_INFO("Completed " + std::to_string(CompletedOperations) + " unlock operation(s), " +
			std::to_string(SuccessfulOperations) + " successful", "Operation");
	}

	// If all unlock operations are complete, refresh locks
	if (UnlockOperations.empty() && bIsLoading && !ListLocksFuture.valid())
	{
		bIsLoading = false;
		RefreshLocks(); // Refresh to show updated lock status
	}
}

FLockInfoArray FGitLFSManager::GetFilteredLocks()
{
	FLockInfoArray Filtered = CurrentLocks;

	// Apply search text filter
	if (!SearchText.empty())
	{
		FLockInfoArray SearchFiltered;
		std::string LowerSearch = SearchText;
		std::transform(LowerSearch.begin(), LowerSearch.end(), LowerSearch.begin(), ::tolower);

		for (const auto& Lock : Filtered)
		{
			std::string LowerUser = Lock.User;
			std::string LowerFile = Lock.FileName;
			std::string LowerPath = Lock.FilePath;
			std::string LowerFullPath = Lock.GetFullPath();

			std::transform(LowerUser.begin(), LowerUser.end(), LowerUser.begin(), ::tolower);
			std::transform(LowerFile.begin(), LowerFile.end(), LowerFile.begin(), ::tolower);
			std::transform(LowerPath.begin(), LowerPath.end(), LowerPath.begin(), ::tolower);
			std::transform(LowerFullPath.begin(), LowerFullPath.end(), LowerFullPath.begin(), ::tolower);

			if (LowerUser.find(LowerSearch) != std::string::npos ||
				LowerFile.find(LowerSearch) != std::string::npos ||
				LowerPath.find(LowerSearch) != std::string::npos ||
				LowerFullPath.find(LowerSearch) != std::string::npos)
			{
				SearchFiltered.push_back(Lock);
			}
		}
		Filtered = SearchFiltered;
	}

	return Filtered;
}

Element FGitLFSManager::CreateLayout()
{
	const auto& Selected = Table->GetSelectedIndices();

	return vbox({
		Header->CreateElement(CurrentLocks.size(), Selected.size(), bIsLoading),
		separator(),
		hbox({
			vbox({
				text("SIDEBAR") | bold,
				separator(),
				text("Search, filters, and actions would go here")
			}) | size(WIDTH, EQUAL, 30) | border,
			separator(),
			vbox({
				text("TABLE") | bold,
				separator(),
				text("Lock data table would go here")
			}) | flex | border
		}) | flex,
		separator(),
		FFooterComponent::CreateElement(Table->IsVisualMode())
	});
}

Element FGitLFSManager::CreateLogSection()
{
	// Get recent log entries (more entries for the larger log panel)
	auto RecentEntries = GLoggingSystem->GetRecentEntries(15);

	Elements LogElements;
	LogElements.push_back(text("Recent Activity") | bold | color(Color::Cyan) | center);
	LogElements.push_back(separator());

	if (RecentEntries.empty())
	{
		LogElements.push_back(text("No recent activity") | color(Color::GrayLight) | center);
	}
	else
	{
		for (const auto& Entry : RecentEntries)
		{
			// Format: [HH:MM:SS] [LEVEL] Message
			std::string FormattedTime = Entry.GetFormattedTimestamp();
			std::string LevelStr = Entry.GetLevelString();

			// Choose color based on log level
			Color LogColor = Color::White;
			switch (Entry.Level)
			{
				case ELogLevel::Error:
					LogColor = Color::Red;
					break;
				case ELogLevel::Warning:
					LogColor = Color::Yellow;
					break;
				case ELogLevel::Success:
					LogColor = Color::Green;
					break;
				case ELogLevel::Info:
					LogColor = Color::Cyan;
					break;
				case ELogLevel::Debug:
					LogColor = Color::GrayLight;
					break;
			}

			// Create compact single-line log entries
			std::string LogLine = "[" + FormattedTime + "] [" + LevelStr + "] " + Entry.Message;
			LogElements.push_back(text(LogLine) | color(LogColor));
		}
	}

	// Create a bordered log section that fills available space
	return vbox(LogElements) | border | vscroll_indicator | yframe;
}

void FGitLFSManager::TriggerUIRefresh()
{
	if (Screen)
	{
		Screen->PostEvent(ftxui::Event::Custom);
	}
}
