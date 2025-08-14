#include "UIComponents.h"
#include <ftxui/component/component.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/color.hpp>
#include <algorithm>
#include <sstream>

using namespace ftxui;

// Static member definitions
const std::vector<Color> FUIComponents::UserColors = {
	Color::RGB(255, 204, 204), // Light red
	Color::RGB(204, 255, 204), // Light green
	Color::RGB(204, 204, 255), // Light blue
	Color::RGB(255, 204, 153), // Light orange
	Color::RGB(153, 204, 255), // Light cyan
	Color::RGB(255, 153, 204), // Light pink
	Color::RGB(153, 255, 204), // Light mint
	Color::RGB(204, 153, 255)  // Light purple
};

std::map<std::string, Color> FUIComponents::UserColorMap;
int FUIComponents::ColorIndex = 0;

Element FUIComponents::CreateLockTable(
	const FLockInfoArray& Locks,
	const std::set<int>& SelectedIndices,
	const std::string& FilterText)
{
	if (Locks.empty())
	{
		return text("No locks found") | center;
	}

	// Filter locks if needed
	FLockInfoArray FilteredLocks = FilterText.empty() ? Locks : FilterLocks(Locks, FilterText);

	// Create table headers
	auto HeaderRow = hbox({
		text("☐") | size(WIDTH, EQUAL, 3),
		separator(),
		text("User") | size(WIDTH, EQUAL, 15) | center,
		separator(),
		text("File Name") | size(WIDTH, EQUAL, 30),
		separator(),
		text("File Path") | flex
	});

	Elements Rows;
	Rows.push_back(HeaderRow | bold);

	// Create data rows
	for (size_t i = 0; i < FilteredLocks.size(); ++i)
	{
		const auto& Lock = FilteredLocks[i];
		bool bIsSelected = SelectedIndices.find(i) != SelectedIndices.end();
		Color UserColor = GetUserColor(Lock.User);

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
}

Component FUIComponents::CreateSearchInput(std::string& SearchText)
{
	auto InputComponent = Input(&SearchText, "Search files, users, or paths...");
	
	return Renderer(InputComponent, [&SearchText, InputComponent]
	{
		return hbox({
			text("Search: "),
			InputComponent->Render() | flex
		});
	});
}

Component FUIComponents::CreateRepoPathInput(std::string& RepoPath)
{
	auto InputComponent = Input(&RepoPath, "Repository path...");
	
	return Renderer(InputComponent, [&RepoPath, InputComponent]
	{
		return hbox({
			text("Repository: "),
			InputComponent->Render() | flex,
			text(" [Browse not available in console]") | dim
		});
	});
}

Component FUIComponents::CreateButtonRow(
	std::function<void()> OnListLocks,
	std::function<void()> OnUnlock,
	std::function<void()> OnForceUnlock,
	bool bButtonsEnabled)
{
	auto ListButton = Button("List Git LFS Locks", OnListLocks);
	auto UnlockButton = Button("Unlock Selected", OnUnlock);
	auto ForceUnlockButton = Button("Force Unlock Selected", OnForceUnlock);

	return Renderer(Container::Horizontal({ListButton, UnlockButton, ForceUnlockButton}), 
		[=]
		{
			auto ButtonStyle = bButtonsEnabled ? nothing : dim;
			return hbox({
				ListButton->Render() | ButtonStyle,
				separator(),
				UnlockButton->Render() | ButtonStyle,
				separator(),
				ForceUnlockButton->Render() | ButtonStyle | color(Color::Red)
			}) | center;
		});
}

Component FUIComponents::CreateLogViewer(const std::vector<std::string>& LogLines)
{
	return Renderer([&LogLines]
	{
		Elements LogElements;
		for (const auto& Line : LogLines)
		{
			if (Line.find("Error:") != std::string::npos)
			{
				LogElements.push_back(text(Line) | color(Color::Red));
			}
			else if (Line.find("Command:") != std::string::npos)
			{
				LogElements.push_back(text(Line) | color(Color::Yellow));
			}
			else
			{
				LogElements.push_back(text(Line));
			}
		}

		if (LogElements.empty())
		{
			LogElements.push_back(text("No log messages") | dim);
		}

		return vbox(LogElements) | border | size(HEIGHT, EQUAL, 6);
	});
}

Color FUIComponents::GetUserColor(const std::string& User)
{
	auto It = UserColorMap.find(User);
	if (It != UserColorMap.end())
	{
		return It->second;
	}

	Color NewColor = UserColors[ColorIndex % UserColors.size()];
	UserColorMap[User] = NewColor;
	ColorIndex++;
	
	return NewColor;
}

FLockInfoArray FUIComponents::FilterLocks(const FLockInfoArray& Locks, const std::string& FilterText)
{
	if (FilterText.empty())
	{
		return Locks;
	}

	FLockInfoArray FilteredLocks;
	std::string LowerFilter = FilterText;
	std::transform(LowerFilter.begin(), LowerFilter.end(), LowerFilter.begin(), ::tolower);

	for (const auto& Lock : Locks)
	{
		std::string LowerUser = Lock.User;
		std::string LowerFileName = Lock.FileName;
		std::string LowerFilePath = Lock.FilePath;
		
		std::transform(LowerUser.begin(), LowerUser.end(), LowerUser.begin(), ::tolower);
		std::transform(LowerFileName.begin(), LowerFileName.end(), LowerFileName.begin(), ::tolower);
		std::transform(LowerFilePath.begin(), LowerFilePath.end(), LowerFilePath.begin(), ::tolower);

		if (LowerUser.find(LowerFilter) != std::string::npos ||
			LowerFileName.find(LowerFilter) != std::string::npos ||
			LowerFilePath.find(LowerFilter) != std::string::npos)
		{
			FilteredLocks.push_back(Lock);
		}
	}

	return FilteredLocks;
}

Component FUIComponents::CreateRowCheckbox(bool& bSelected)
{
	return Checkbox("", &bSelected);
}