#include "GitLFSManager.h"
#include "UIComponents.h"
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <filesystem>
#include <algorithm>

using namespace ftxui;

FGitLFSManager::FGitLFSManager()
	: bIsLoading(false)
	, bButtonsEnabled(true)
{
	// Auto-detect repository path
	RepoPath = FGitCommands::FindGitRepoRoot();
	if (RepoPath.empty())
	{
		RepoPath = std::filesystem::current_path().string();
	}

	GitCommands = std::make_unique<FGitCommands>(RepoPath);
	
	AddLogMessage("Git LFS Manager started");
	if (!RepoPath.empty())
	{
		AddLogMessage("Auto-detected repository: " + RepoPath);
	}
}

FGitLFSManager::~FGitLFSManager() = default;

Component FGitLFSManager::CreateComponent()
{
	auto RepoInput = FUIComponents::CreateRepoPathInput(RepoPath);
	auto SearchInput = FUIComponents::CreateSearchInput(SearchText);
	auto ButtonRow = FUIComponents::CreateButtonRow(
		[this] { OnListLocks(); },
		[this] { OnUnlockSelected(); },
		[this] { OnForceUnlockSelected(); },
		bButtonsEnabled
	);
	auto LogViewer = FUIComponents::CreateLogViewer(LogLines);

	auto ClearLogButton = Button("Clear Log", [this] { ClearLog(); });

	MainComponent = Container::Vertical({
		RepoInput,
		SearchInput,
		ButtonRow,
		ClearLogButton
	});

	return Renderer(MainComponent, [this, RepoInput, SearchInput, ButtonRow, LogViewer, ClearLogButton]
	{
		// Update git commands repo path if changed
		if (GitCommands->GetRepoPath() != RepoPath)
		{
			GitCommands->SetRepoPath(RepoPath);
		}

		// Check for completed async operations
		CheckAsyncOperations();

		return vbox({
			RepoInput->Render(),
			separator(),
			SearchInput->Render(),
			separator(),
			CreateTableComponent()->Render() | flex,
			separator(),
			ButtonRow->Render(),
			separator(),
			LogViewer->Render(),
			ClearLogButton->Render() | center,
			CreateStatusBar()
		});
	});
}

void FGitLFSManager::Run()
{
	auto Screen = ScreenInteractive::Fullscreen();
	Screen.Loop(CreateComponent());
}

void FGitLFSManager::OnListLocks()
{
	if (bIsLoading)
	{
		return;
	}

	AddLogMessage("Listing Git LFS locks...");
	RefreshLocks();
}

void FGitLFSManager::OnUnlockSelected()
{
	if (SelectedIndices.empty())
	{
		AddLogMessage("No files selected");
		return;
	}

	UnlockFiles(false);
}

void FGitLFSManager::OnForceUnlockSelected()
{
	if (SelectedIndices.empty())
	{
		AddLogMessage("No files selected");
		return;
	}

	UnlockFiles(true);
}

void FGitLFSManager::OnRowClicked(int Index)
{
	if (SelectedIndices.find(Index) != SelectedIndices.end())
	{
		SelectedIndices.erase(Index);
	}
	else
	{
		SelectedIndices.insert(Index);
	}
}

void FGitLFSManager::OnSearchChanged()
{
	// Search is handled in real-time by the UI filtering
}

void FGitLFSManager::RefreshLocks()
{
	if (!GitCommands->IsValidGitRepo())
	{
		AddErrorMessage("Not a valid Git repository: " + RepoPath);
		return;
	}

	bIsLoading = true;
	UpdateButtonStates();
	
	ListLocksFuture = GitCommands->ListLocksAsync();
}

void FGitLFSManager::UnlockFiles(bool bForce)
{
	if (SelectedIndices.empty())
	{
		return;
	}

	auto FilteredLocks = GetFilteredLocks();
	std::string Operation = bForce ? "Force unlocking" : "Unlocking";
	
	AddLogMessage(Operation + " " + std::to_string(SelectedIndices.size()) + " file(s)...");

	bIsLoading = true;
	UpdateButtonStates();

	for (int Index : SelectedIndices)
	{
		if (Index >= 0 && Index < static_cast<int>(FilteredLocks.size()))
		{
			const auto& Lock = FilteredLocks[Index];
			
			if (bForce)
			{
				UnlockFutures.push_back(GitCommands->ForceUnlockFileAsync(
					Lock.GetFullPath(),
					[this](const std::string& Error) { AddErrorMessage(Error); }
				));
			}
			else
			{
				UnlockFutures.push_back(GitCommands->UnlockFileAsync(
					Lock.GetFullPath(),
					[this](const std::string& Error) { AddErrorMessage(Error); }
				));
			}
		}
	}
}

void FGitLFSManager::AddLogMessage(const std::string& Message)
{
	LogLines.push_back(Message);
	if (LogLines.size() > 100) // Limit log size
	{
		LogLines.erase(LogLines.begin());
	}
}

void FGitLFSManager::AddErrorMessage(const std::string& Message)
{
	AddLogMessage("Error: " + Message);
}

void FGitLFSManager::ClearLog()
{
	LogLines.clear();
}

void FGitLFSManager::UpdateButtonStates()
{
	bButtonsEnabled = !bIsLoading;
}

void FGitLFSManager::CheckAsyncOperations()
{
	// Check list locks operation
	if (ListLocksFuture.valid() && 
		ListLocksFuture.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
	{
		CurrentLocks = ListLocksFuture.get();
		SelectedIndices.clear();
		
		AddLogMessage("Found " + std::to_string(CurrentLocks.size()) + " locked file(s)");
		
		bIsLoading = false;
		UpdateButtonStates();
	}

	// Check unlock operations
	for (auto It = UnlockFutures.begin(); It != UnlockFutures.end();)
	{
		if (It->wait_for(std::chrono::seconds(0)) == std::future_status::ready)
		{
			bool bSuccess = It->get();
			if (bSuccess)
			{
				AddLogMessage("File unlocked successfully");
			}
			It = UnlockFutures.erase(It);
		}
		else
		{
			++It;
		}
	}

	// If all unlock operations are complete, refresh locks
	if (UnlockFutures.empty() && bIsLoading)
	{
		bIsLoading = false;
		UpdateButtonStates();
		RefreshLocks(); // Refresh to show updated lock status
	}
}

FLockInfoArray FGitLFSManager::GetFilteredLocks() const
{
	return FUIComponents::FilterLocks(CurrentLocks, SearchText);
}

Component FGitLFSManager::CreateTableComponent()
{
	return Renderer([this]
	{
		auto FilteredLocks = GetFilteredLocks();
		
		if (FilteredLocks.empty())
		{
			return text("No locks found") | center | border;
		}

		// Create clickable table
		Elements Rows;
		
		// Header
		auto HeaderRow = hbox({
			text("☐") | size(WIDTH, EQUAL, 3),
			separator(),
			text("User") | size(WIDTH, EQUAL, 15) | center,
			separator(),
			text("File Name") | size(WIDTH, EQUAL, 30),
			separator(),
			text("File Path") | flex
		});
		Rows.push_back(HeaderRow | bold);

		// Data rows
		for (size_t i = 0; i < FilteredLocks.size(); ++i)
		{
			const auto& Lock = FilteredLocks[i];
			bool bIsSelected = SelectedIndices.find(i) != SelectedIndices.end();
			Color UserColor = FUIComponents::GetUserColor(Lock.User);

			auto Row = hbox({
				text(bIsSelected ? "☑" : "☐") | size(WIDTH, EQUAL, 3),
				separator(),
				text(Lock.User) | size(WIDTH, EQUAL, 15) | center | color(UserColor),
				separator(),
				text(Lock.FileName) | size(WIDTH, EQUAL, 30),
				separator(),
				text(Lock.GetDisplayPath()) | flex
			});

			if (bIsSelected)
			{
				Row = Row | bgcolor(Color::RGB(50, 50, 100));
			}

			Rows.push_back(Row);
		}

		return vbox(Rows) | border;
	});
}

Component FGitLFSManager::CreateControlsComponent()
{
	return Container::Vertical({});
}

Element FGitLFSManager::CreateStatusBar() const
{
	std::string Status;
	if (bIsLoading)
	{
		Status = "Loading...";
	}
	else
	{
		Status = "Ready - " + std::to_string(CurrentLocks.size()) + " locks, " + 
		         std::to_string(SelectedIndices.size()) + " selected";
	}

	return hbox({
		text(Status),
		separator(),
		text("Repository: " + (RepoPath.empty() ? "Not set" : RepoPath))
	}) | border;
}