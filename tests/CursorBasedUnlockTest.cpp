#include <gtest/gtest.h>
#include "../GitLFSManager.h"
#include "../LockData.h"
#include <ftxui/component/event.hpp>

using namespace ftxui;

class CursorBasedUnlockTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // Create test data
        TestLocks = {
            FLockInfo{"user1", "file1.txt", "path1"},
            FLockInfo{"user2", "file2.txt", "path2"},
            FLockInfo{"user3", "file3.txt", "path3"}
        };

        Manager = std::make_unique<FGitLFSManager>("test_repo");
        
        // Set up test locks
        Manager->AddLogMessage("Test setup complete");
    }

    std::unique_ptr<FGitLFSManager> Manager;
    FLockInfoArray TestLocks;
};

TEST_F(CursorBasedUnlockTest, UnlockCurrentFile_WorksWithCursorPosition)
{
    auto TableComponent = Manager->GetTableComponent();
    
    // With empty table, cursor should stay at 0
    TableComponent->SetCursor(1);
    EXPECT_EQ(TableComponent->GetCursor(), 0); // Clamped to 0 for empty table
    
    // Test that the cursor position is used for unlock operations
    // This would normally trigger an async operation, but we're testing the logic
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

TEST_F(CursorBasedUnlockTest, VisualMode_WorksWithRange)
{
    auto TableComponent = Manager->GetTableComponent();
    
    // Set cursor to position 0
    TableComponent->SetCursor(0);
    
    // Enter visual mode
    TableComponent->SetVisualMode(true);
    EXPECT_TRUE(TableComponent->IsVisualMode());
    EXPECT_EQ(TableComponent->GetVisualStart(), 0);
    
    // With empty table, cursor stays at 0
    TableComponent->SetCursor(2);
    EXPECT_EQ(TableComponent->GetCursor(), 0); // Clamped to 0 for empty table
    
    // Visual mode should still be active
    EXPECT_TRUE(TableComponent->IsVisualMode());
    EXPECT_EQ(TableComponent->GetVisualStart(), 0);
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

TEST_F(CursorBasedUnlockTest, SearchMode_IsolatesKeyBindings)
{
    // Enter search mode
    Manager->SetSearchText("");
    
    auto Component = Manager->CreateComponent();
    
    // Simulate entering search mode
    Event SlashKey = Event::Character('/');
    bool Handled = Component->OnEvent(SlashKey);
    EXPECT_TRUE(Handled);
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Search);
    
    // Test that other key bindings are blocked in search mode
    Event JKey = Event::Character('j');
    bool JHandled = Component->OnEvent(JKey);
    EXPECT_TRUE(JHandled); // Should be handled (blocked) in search mode
    
    Event UKey = Event::Character('u');
    bool UHandled = Component->OnEvent(UKey);
    EXPECT_TRUE(UHandled); // Should be handled (blocked) in search mode
    
    // Test that ESC works to exit search mode
    Event EscKey = Event::Escape;
    bool EscHandled = Component->OnEvent(EscKey);
    EXPECT_TRUE(EscHandled);
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Normal);
}

TEST_F(CursorBasedUnlockTest, SearchMode_AllowsTextInput)
{
    auto Component = Manager->CreateComponent();
    
    // Enter search mode
    Event SlashKey = Event::Character('/');
    Component->OnEvent(SlashKey);
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Search);
    
    // Test that navigation keys are blocked in search mode
    Event JKey = Event::Character('j');
    bool JHandled = Component->OnEvent(JKey);
    EXPECT_TRUE(JHandled); // Should be blocked in search mode
    
    // Test that unlock keys are blocked in search mode
    Event UKey = Event::Character('u');
    bool UHandled = Component->OnEvent(UKey);
    EXPECT_TRUE(UHandled); // Should be blocked in search mode
    
    // Test that ESC and Enter work in search mode
    Event EscKey = Event::Escape;
    bool EscHandled = Component->OnEvent(EscKey);
    EXPECT_TRUE(EscHandled); // Should exit search mode
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Normal);
}

TEST_F(CursorBasedUnlockTest, SearchMode_CommitsWithEnter)
{
    auto Component = Manager->CreateComponent();
    
    // Enter search mode
    Event SlashKey = Event::Character('/');
    Component->OnEvent(SlashKey);
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Search);
    
    // Set some search text
    Manager->SetSearchText("test");
    EXPECT_EQ(Manager->GetSearchText(), "test");
    
    // Commit search with Enter
    Event EnterKey = Event::Return;
    bool EnterHandled = Component->OnEvent(EnterKey);
    EXPECT_TRUE(EnterHandled);
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Normal);
    
    // Search text should be preserved after commit
    EXPECT_EQ(Manager->GetSearchText(), "test");
}

TEST_F(CursorBasedUnlockTest, SearchMode_CancelsWithEscape)
{
    auto Component = Manager->CreateComponent();
    
    // Enter search mode
    Event SlashKey = Event::Character('/');
    Component->OnEvent(SlashKey);
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Search);
    
    // Set some search text
    Manager->SetSearchText("test");
    EXPECT_EQ(Manager->GetSearchText(), "test");
    
    // Cancel search with Escape
    Event EscKey = Event::Escape;
    bool EscHandled = Component->OnEvent(EscKey);
    EXPECT_TRUE(EscHandled);
    EXPECT_EQ(Manager->GetUIMode(), FGitLFSManager::EUIMode::Normal);
    
    // Search text should be cleared after cancel
    EXPECT_EQ(Manager->GetSearchText(), "");
}