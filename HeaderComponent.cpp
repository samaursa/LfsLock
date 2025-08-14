#include "HeaderComponent.h"
#include <ftxui/dom/elements.hpp>

using namespace ftxui;

FHeaderComponent::FHeaderComponent(const std::string& InRepoPath)
	: RepoPath(InRepoPath)
{
}

Element FHeaderComponent::CreateElement(int TotalLocks, int SelectedCount, bool bIsLoading) const
{
	Elements StatusElements;
	
	if (bIsLoading)
	{
		StatusElements.push_back(text("⏳") | color(Color::Yellow));
		StatusElements.push_back(text(" Loading...") | color(Color::Yellow));
	}
	else
	{
		StatusElements.push_back(text("●") | color(Color::Green));
		StatusElements.push_back(text(" Connected") | color(Color::Green));
		StatusElements.push_back(text(" • ") | color(Color::GrayLight));
		StatusElements.push_back(text(std::to_string(TotalLocks)) | color(Color::White) | bold);
		StatusElements.push_back(text(" locks") | color(Color::GrayLight));
		
		if (SelectedCount > 0)
		{
			StatusElements.push_back(text(" • ") | color(Color::GrayLight));
			StatusElements.push_back(text(std::to_string(SelectedCount)) | color(Color::Blue) | bold);
			StatusElements.push_back(text(" selected") | color(Color::Blue));
		}
	}

	return hbox({
		hbox({
			text("📁 ") | color(Color::Blue),
			text(RepoPath) | color(Color::White) | bold
		}),
		filler(),
		hbox(StatusElements)
	}) | bgcolor(Color::RGB(35, 35, 35)) | size(HEIGHT, EQUAL, 1);
}