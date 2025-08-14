#include "GitLFSManager.h"
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <filesystem>
#include <algorithm>

using namespace ftxui;

FGitLFSManager::FGitLFSManager(const std::string& InRepoPath)
	: bIsLoading(false)
	, CurrentMode(EUIMode::Normal)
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

	AddLogMessage("Git LFS Manager started");
	AddLogMessage("Repository: " + RepoPath);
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
		
		// Main table (full width) - make it scrollable
		MainElements.push_back(TableComponent->Render() | flex | vscroll_indicator | yframe);
		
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
			std::string StatusMessage = LogLines.empty() ? "Ready" : LogLines.back();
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
				// Clear all selections and exit modes
				Table->ClearSelections();
				Table->SetVisualMode(false);
				return true;
			}
			
			// Forward all other events (navigation, etc.) to the TableComponent
			return TableComponent->OnEvent(event);
		}
	});
}

void FGitLFSManager::Run()
{
	auto Screen = ScreenInteractive::Fullscreen();
	Screen.Loop(CreateComponent());
}

void FGitLFSManager::OnRefresh()
{
	if (bIsLoading) return;

	AddLogMessage("Refreshing locks...");
	RefreshLocks();
}

void FGitLFSManager::OnUnlockSelected()
{
	auto FilteredLocks = GetFilteredLocks();
	int CursorPos = Table->GetCursor();
	
	if (FilteredLocks.empty() || CursorPos < 0 || CursorPos >= static_cast<int>(FilteredLocks.size()))
	{
		AddLogMessage("Warning: No valid file at cursor position for unlock operation");
		return;
	}

	if (bIsLoading)
	{
		AddLogMessage("Warning: Cannot unlock files while another operation is in progress");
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
		AddLogMessage("Warning: No valid file at cursor position for force unlock operation");
		return;
	}

	if (bIsLoading)
	{
		AddLogMessage("Warning: Cannot force unlock files while another operation is in progress");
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
	LogLines.clear();
	AddLogMessage("Log cleared");
}

void FGitLFSManager::EnterSearchMode()
{
	CurrentMode = EUIMode::Search;
	SearchText.clear();
	AddLogMessage("Search mode - type to search, Enter to apply, Esc to cancel");
}

void FGitLFSManager::EnterCommandMode()
{
	CurrentMode = EUIMode::Command;
	CommandText.clear();
	AddLogMessage("Command mode - type command, Enter to execute, Esc to cancel");
}

void FGitLFSManager::ExitCurrentMode()
{
	if (CurrentMode == EUIMode::Search)
	{
		SearchText.clear();
		AddLogMessage("Search cancelled");
	}
	else if (CurrentMode == EUIMode::Command)
	{
		CommandText.clear();
		AddLogMessage("Command cancelled");
	}
	
	CurrentMode = EUIMode::Normal;
}

void FGitLFSManager::CommitSearch()
{
	CurrentMode = EUIMode::Normal;
	if (SearchText.empty())
	{
		AddLogMessage("Search cleared");
	}
	else
	{
		AddLogMessage("Searching for: " + SearchText);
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
		AddLogMessage("Empty command");
	}
	else
	{
		AddLogMessage("Unknown command: " + CommandText);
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
	return LogLines;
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
	if (!GitCommands->IsValidGitRepo())
	{
		AddErrorMessage("Not a valid Git repository: " + GitCommands->GetRepoPath());
		return;
	}

	bIsLoading = true;
	ListLocksFuture = GitCommands->ListLocksAsync();
}

void FGitLFSManager::UnlockCurrentFile(bool bForce)
{
	auto FilteredLocks = GetFilteredLocks();
	int CursorPos = Table->GetCursor();
	
	if (CursorPos < 0 || CursorPos >= static_cast<int>(FilteredLocks.size()))
	{
		AddErrorMessage("Invalid cursor position for unlock operation");
		return;
	}

	const auto& Lock = FilteredLocks[CursorPos];
	std::string FilePath = Lock.GetFullPath();
	std::string Operation = bForce ? "Force unlocking" : "Unlocking";

	// Validate repository state before starting operations
	if (!GitCommands->IsValidGitRepo())
	{
		AddErrorMessage("Cannot unlock file: Not a valid Git repository");
		return;
	}

	if (!GitCommands->IsGitLfsAvailable())
	{
		AddErrorMessage("Cannot unlock file: Git LFS is not available");
		return;
	}

	AddLogMessage(Operation + " file: " + FilePath);

	bIsLoading = true;

	// Create error callback that includes file path for better error reporting
	auto ErrorCallback = [this, FilePath, bForce](const std::string& Error) {
		std::string Operation = bForce ? "Force unlock" : "Unlock";
		AddErrorMessage(Operation + " failed for '" + FilePath + "': " + Error);
	};

	if (bForce)
	{
		UnlockOperations.emplace_back(
			GitCommands->ForceUnlockFileAsync(FilePath, ErrorCallback),
			FilePath,
			true
		);
	}
	else
	{
		UnlockOperations.emplace_back(
			GitCommands->UnlockFileAsync(FilePath, ErrorCallback),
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
		AddLogMessage("Error: UnlockFiles called but not in visual mode");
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
		AddErrorMessage("Invalid visual selection range for unlock operation");
		return;
	}

	std::string Operation = bForce ? "Force unlocking" : "Unlocking";
	int FileCount = VisualEnd - VisualStart + 1;

	// Validate repository state before starting operations
	if (!GitCommands->IsValidGitRepo())
	{
		AddErrorMessage("Cannot unlock files: Not a valid Git repository");
		return;
	}

	if (!GitCommands->IsGitLfsAvailable())
	{
		AddErrorMessage("Cannot unlock files: Git LFS is not available");
		return;
	}

	AddLogMessage(Operation + " " + std::to_string(FileCount) + " file(s) in visual selection...");

	bIsLoading = true;

	// Start async unlock operations for the visual range
	for (int Index = VisualStart; Index <= VisualEnd; ++Index)
	{
		const auto& Lock = FilteredLocks[Index];
		std::string FilePath = Lock.GetFullPath();

		AddLogMessage("  - " + FilePath);

		// Create error callback that includes file path for better error reporting
		auto ErrorCallback = [this, FilePath, bForce](const std::string& Error) {
			std::string Operation = bForce ? "Force unlock" : "Unlock";
			AddErrorMessage(Operation + " failed for '" + FilePath + "': " + Error);
		};

		if (bForce)
		{
			UnlockOperations.emplace_back(
				GitCommands->ForceUnlockFileAsync(FilePath, ErrorCallback),
				FilePath,
				true
			);
		}
		else
		{
			UnlockOperations.emplace_back(
				GitCommands->UnlockFileAsync(FilePath, ErrorCallback),
				FilePath,
				false
			);
		}
	}
}

void FGitLFSManager::AddLogMessage(const std::string& Message)
{
	LogLines.push_back(Message);
	if (LogLines.size() > 50) // Limit log size
	{
		LogLines.erase(LogLines.begin());
	}
}

void FGitLFSManager::AddErrorMessage(const std::string& Message)
{
	AddLogMessage("Error: " + Message);
}

void FGitLFSManager::CheckAsyncOperations()
{
	// Check list locks operation
	if (ListLocksFuture.valid() &&
		ListLocksFuture.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
	{
		CurrentLocks = ListLocksFuture.get();
		Table->ClearSelections();
		Table->SetCursor(0);

		AddLogMessage("Found " + std::to_string(CurrentLocks.size()) + " locked file(s)");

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
				AddLogMessage(Operation + " successfully: " + It->FilePath);
			}
			else
			{
				// Error was already logged by the error callback
				std::string Operation = It->bForceUnlock ? "Force unlock" : "Unlock";
				AddLogMessage(Operation + " failed: " + It->FilePath);
			}
			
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
		AddLogMessage("Completed " + std::to_string(CompletedOperations) + " unlock operation(s), " + 
			std::to_string(SuccessfulOperations) + " successful");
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
