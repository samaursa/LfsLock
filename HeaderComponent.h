#pragma once

#include <ftxui/dom/elements.hpp>
#include <string>

/**
 * Header component showing repository info and status
 */
class FHeaderComponent
{
public:
	/** Constructor */
	FHeaderComponent(const std::string& InRepoPath);

	/** Create header element */
	ftxui::Element CreateElement(int TotalLocks, int SelectedCount, bool bIsLoading) const;

private:
	std::string RepoPath;
};