#include "FooterComponent.h"
#include <ftxui/dom/elements.hpp>

using namespace ftxui;

Element FFooterComponent::CreateElement(bool bIsVisualMode)
{
	Elements Hotkeys = {
		CreateHotkey("j/k", "Navigate"),
		CreateHotkey("gg/G", "Top/Bottom"),
		CreateHotkey("PgUp/PgDn", "Fast Nav"),
		CreateHotkey("Space", "Select"),
		CreateHotkey("v/V", "Visual/All"),
		CreateHotkey("/", "Search"),
		CreateHotkey("u/U", "Unlock"),
		CreateHotkey("r", "Refresh"),
		CreateHotkey("q", "Quit"),
		CreateHotkey("Esc", "Clear")
	};

	auto HotkeySection = hbox(Hotkeys) | flex;
	auto VersionSection = text("Git LFS Lock Manager v1.0") | color(Color::GrayLight);

	Elements FooterContent;
	
	if (bIsVisualMode)
	{
		FooterContent.push_back(
			text("-- VISUAL MODE --") | 
			color(Color::Black) | 
			bgcolor(Color::Red) | 
			bold
		);
		FooterContent.push_back(text(" "));
	}
	
	FooterContent.push_back(HotkeySection);
	FooterContent.push_back(filler());
	FooterContent.push_back(VersionSection);

	return hbox(FooterContent) | bgcolor(Color::RGB(45, 45, 45)) | size(HEIGHT, EQUAL, 1);
}

Element FFooterComponent::CreateHotkey(const std::string& Key, const std::string& Action)
{
	return hbox({
		text(Key) | bgcolor(Color::RGB(70, 70, 70)) | color(Color::White) | bold,
		text(" " + Action + " ")
	}) | color(Color::GrayLight);
}