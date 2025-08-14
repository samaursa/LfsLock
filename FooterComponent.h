#pragma once

#include <ftxui/dom/elements.hpp>

/**
 * Footer component showing hotkeys and version info
 */
class FFooterComponent
{
public:
	/** Create footer element */
	static ftxui::Element CreateElement(bool bIsVisualMode = false);

private:
	/** Create hotkey display */
	static ftxui::Element CreateHotkey(const std::string& Key, const std::string& Action);
};