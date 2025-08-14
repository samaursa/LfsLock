#include <gtest/gtest.h>
#include "../GitLfsManager.h"
#include "../GitCommands.h"
#include <ftxui/component/event.hpp>
#include <memory>

using namespace ftxui;

class VimLikeInterfaceTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // Create manager with empty repo path for testing
        Manager = std::make_unique<FGitLFSManager>("");
        Component = Manager->CreateComponent();
    }

    void TearDown() override
    {
        Manager.reset();
    }

    std::unique_ptr<FGitLFSManager> Manager;
    ftxui::Component Component;
};

// Test search mode activation
TEST_F(VimLikeInterfaceTest, SearchModeActivation)
{
    // Initial mode should be normal
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Normal);
    
    // Press '/' to activate search
    Event SearchEvent = Event::Character('/');
    bool Handled = Component->OnEvent(SearchEvent);
    EXPECT_TRUE(Handled);
    
    // Should switch to search mode
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Search);
}

// Test command mode activation
TEST_F(VimLikeInterfaceTest, CommandModeActivation)
{
    // Initial mode should be normal
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Normal);
    
    // Press ':' to activate command mode
    Event CommandEvent = Event::Character(':');
    bool Handled = Component->OnEvent(CommandEvent);
    EXPECT_TRUE(Handled);
    
    // Should switch to command mode
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Command);
}

// Test search commit
TEST_F(VimLikeInterfaceTest, SearchCommit)
{
    // Enter search mode
    Event SearchEvent = Event::Character('/');
    Component->OnEvent(SearchEvent);
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Search);
    
    // Set some search text
    Manager->SetSearchText("test");
    
    // Press Enter to commit search
    Event EnterEvent = Event::Return;
    bool Handled = Component->OnEvent(EnterEvent);
    EXPECT_TRUE(Handled);
    
    // Should return to normal mode
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Normal);
    
    // Search text should be preserved
    EXPECT_EQ(Manager->GetSearchText(), "test");
}

// Test vim-like refresh with 'r' key
TEST_F(VimLikeInterfaceTest, VimRefreshWithRKey)
{
    // Get initial log size
    size_t InitialLogSize = Manager->GetLogLines().size();
    
    // Press 'r' to refresh
    Event RefreshEvent = Event::Character('r');
    bool Handled = Component->OnEvent(RefreshEvent);
    EXPECT_TRUE(Handled);
    
    // Should have added a refresh message to log
    const auto& LogLines = Manager->GetLogLines();
    EXPECT_GT(LogLines.size(), InitialLogSize);
    
    // Check if refresh message was added
    bool RefreshMessageFound = false;
    for (const auto& Line : LogLines)
    {
        if (Line.find("Refreshing") != std::string::npos)
        {
            RefreshMessageFound = true;
            break;
        }
    }
    EXPECT_TRUE(RefreshMessageFound);
}

// Test log clearing with 'c' key
TEST_F(VimLikeInterfaceTest, LogClearingWithCKey)
{
    // Add some log messages first
    Manager->AddLogMessage("Test message 1");
    Manager->AddLogMessage("Test message 2");
    Manager->AddLogMessage("Test message 3");
    
    size_t LogSizeBeforeClear = Manager->GetLogLines().size();
    EXPECT_GT(LogSizeBeforeClear, 0);
    
    // Press 'c' to clear log
    Event ClearEvent = Event::Character('c');
    bool Handled = Component->OnEvent(ClearEvent);
    EXPECT_TRUE(Handled);
    
    // Log should be cleared (only the "Log cleared" message should remain)
    const auto& LogLines = Manager->GetLogLines();
    EXPECT_EQ(LogLines.size(), 1);
    EXPECT_EQ(LogLines[0], "Log cleared");
}

// Test Escape key clears selections and exits modes
TEST_F(VimLikeInterfaceTest, EscapeKeyClearsSelectionsAndExitsModes)
{
    auto Table = Manager->GetTableComponent();
    
    // Set visual mode first (this doesn't require data)
    Table->SetVisualMode(true);
    EXPECT_TRUE(Table->IsVisualMode());
    
    // Press Escape
    Event EscapeEvent = Event::Escape;
    bool Handled = Component->OnEvent(EscapeEvent);
    EXPECT_TRUE(Handled);
    
    // Visual mode should be off and selections should be cleared
    EXPECT_FALSE(Table->IsVisualMode());
    EXPECT_TRUE(Table->GetSelectedIndices().empty());
}

// Test Escape key in search mode
TEST_F(VimLikeInterfaceTest, EscapeKeyInSearchMode)
{
    // Activate search mode
    Event SearchEvent = Event::Character('/');
    Component->OnEvent(SearchEvent);
    
    // Add some search text
    Manager->SetSearchText("test search");
    EXPECT_FALSE(Manager->GetSearchText().empty());
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Search);
    
    // Press Escape
    Event EscapeEvent = Event::Escape;
    bool Handled = Component->OnEvent(EscapeEvent);
    EXPECT_TRUE(Handled);
    
    // Search text should be cleared and should return to normal mode
    EXPECT_TRUE(Manager->GetSearchText().empty());
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Normal);
}

// Test Escape key in command mode
TEST_F(VimLikeInterfaceTest, EscapeKeyInCommandMode)
{
    // Activate command mode
    Event CommandEvent = Event::Character(':');
    Component->OnEvent(CommandEvent);
    
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Command);
    
    // Press Escape
    Event EscapeEvent = Event::Escape;
    bool Handled = Component->OnEvent(EscapeEvent);
    EXPECT_TRUE(Handled);
    
    // Should return to normal mode
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Normal);
}

// Test Escape key clears committed search in normal mode
TEST_F(VimLikeInterfaceTest, EscapeKeyClearsCommittedSearch)
{
    auto Table = Manager->GetTableComponent();
    
    // Set up a committed search (search text exists but not in search mode)
    Manager->SetSearchText("test search");
    EXPECT_FALSE(Manager->GetSearchText().empty());
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Normal);
    
    // Set cursor position to test that it's maintained
    Table->SetCursor(2);
    int OriginalCursor = Table->GetCursor();
    
    // Press Escape in normal mode
    Event EscapeEvent = Event::Escape;
    bool Handled = Component->OnEvent(EscapeEvent);
    EXPECT_TRUE(Handled);
    
    // Search text should be cleared but cursor position maintained
    EXPECT_TRUE(Manager->GetSearchText().empty());
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Normal);
    EXPECT_EQ(Table->GetCursor(), OriginalCursor);
}

// Test vim-like unlock shortcuts
TEST_F(VimLikeInterfaceTest, VimUnlockShortcuts)
{
    // Test 'u' key for unlock
    Event UnlockEvent = Event::Character('u');
    bool Handled = Component->OnEvent(UnlockEvent);
    EXPECT_TRUE(Handled);
    
    // Test 'U' key for force unlock
    Event ForceUnlockEvent = Event::Character('U');
    Handled = Component->OnEvent(ForceUnlockEvent);
    EXPECT_TRUE(Handled);
}

// Test enhanced vim navigation (basic test for now)
TEST_F(VimLikeInterfaceTest, EnhancedVimNavigation)
{
    // For now, just test that the component is responsive
    // Enhanced navigation can be added later
    EXPECT_TRUE(Component != nullptr);
}

// Test command execution
TEST_F(VimLikeInterfaceTest, CommandExecution)
{
    // Enter command mode
    Event CommandEvent = Event::Character(':');
    Component->OnEvent(CommandEvent);
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Command);
    
    // The command text would be set by the input component in real usage
    // For testing, we can't easily simulate typing, but we can test the commit
    Event EnterEvent = Event::Return;
    bool Handled = Component->OnEvent(EnterEvent);
    EXPECT_TRUE(Handled);
    
    // Should return to normal mode
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Normal);
}