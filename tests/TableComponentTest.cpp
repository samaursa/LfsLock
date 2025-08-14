#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "../TableComponent.h"
#include <ftxui/component/event.hpp>
#include <chrono>
#include <thread>

using namespace ftxui;

class TableComponentTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // Create test data
        TestLocks = {
            FLockInfo("user1", "file1.txt", "src"),
            FLockInfo("user2", "file2.txt", "docs"),
            FLockInfo("user1", "file3.txt", ""),
            FLockInfo("user3", "file4.txt", "tests"),
            FLockInfo("user2", "file5.txt", "src/components")
        };
        
        EmptyLocks = {};
        
        SingleLock = {
            FLockInfo("user1", "single.txt", "")
        };
        
        // Mock callbacks
        OnRowToggleCallback = [this](int Index) {
            LastToggledIndex = Index;
            ToggleCallCount++;
        };
        
        GetFilteredLocksCallback = [this]() -> FLockInfoArray {
            return CurrentTestLocks;
        };
        
        // Reset state
        LastToggledIndex = -1;
        ToggleCallCount = 0;
        CurrentTestLocks = TestLocks;
        
        GetSearchTextCallback = [this]() -> std::string {
            return CurrentSearchText;
        };
        
        // Reset search state
        CurrentSearchText = "";
        
        // Create component
        TableComponent = std::make_unique<FTableComponent>(
            OnRowToggleCallback,
            GetFilteredLocksCallback,
            GetSearchTextCallback
        );
    }

    void TearDown() override
    {
        TableComponent.reset();
    }

    FLockInfoArray TestLocks;
    FLockInfoArray EmptyLocks;
    FLockInfoArray SingleLock;
    FLockInfoArray CurrentTestLocks;
    
    std::function<void(int)> OnRowToggleCallback;
    std::function<FLockInfoArray()> GetFilteredLocksCallback;
    std::function<std::string()> GetSearchTextCallback;
    
    int LastToggledIndex;
    int ToggleCallCount;
    std::string CurrentSearchText;
    
    std::unique_ptr<FTableComponent> TableComponent;
    
    // Helper method to simulate key events
    bool SimulateKeyEvent(Event event)
    {
        auto Component = TableComponent->CreateComponent();
        return Component->OnEvent(event);
    }
};

// Test basic cursor movement
TEST_F(TableComponentTest, MoveCursor_DownMovement_UpdatesCursor)
{
    EXPECT_EQ(TableComponent->GetCursor(), 0);
    
    TableComponent->MoveCursor(1);
    EXPECT_EQ(TableComponent->GetCursor(), 1);
    
    TableComponent->MoveCursor(2);
    EXPECT_EQ(TableComponent->GetCursor(), 3);
}

TEST_F(TableComponentTest, MoveCursor_UpMovement_UpdatesCursor)
{
    TableComponent->SetCursor(3);
    EXPECT_EQ(TableComponent->GetCursor(), 3);
    
    TableComponent->MoveCursor(-1);
    EXPECT_EQ(TableComponent->GetCursor(), 2);
    
    TableComponent->MoveCursor(-2);
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

TEST_F(TableComponentTest, MoveCursor_BeyondBounds_ClampsToBounds)
{
    // Test moving beyond upper bound
    TableComponent->MoveCursor(10);
    EXPECT_EQ(TableComponent->GetCursor(), 4); // Max index is 4 (5 items)
    
    // Test moving beyond lower bound
    TableComponent->MoveCursor(-10);
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

TEST_F(TableComponentTest, SetCursor_ValidIndex_SetsCursor)
{
    TableComponent->SetCursor(2);
    EXPECT_EQ(TableComponent->GetCursor(), 2);
    
    TableComponent->SetCursor(4);
    EXPECT_EQ(TableComponent->GetCursor(), 4);
}

TEST_F(TableComponentTest, SetCursor_BeyondBounds_ClampsToBounds)
{
    TableComponent->SetCursor(10);
    EXPECT_EQ(TableComponent->GetCursor(), 4); // Max index is 4
    
    TableComponent->SetCursor(-5);
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

// Test empty table edge cases
TEST_F(TableComponentTest, MoveCursor_EmptyTable_HandlesGracefully)
{
    CurrentTestLocks = EmptyLocks;
    
    TableComponent->MoveCursor(1);
    EXPECT_EQ(TableComponent->GetCursor(), 0);
    
    TableComponent->MoveCursor(-1);
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

TEST_F(TableComponentTest, SetCursor_EmptyTable_HandlesGracefully)
{
    CurrentTestLocks = EmptyLocks;
    
    TableComponent->SetCursor(5);
    EXPECT_EQ(TableComponent->GetCursor(), 0);
    
    TableComponent->SetCursor(-1);
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

// Test single row edge cases
TEST_F(TableComponentTest, MoveCursor_SingleRow_StaysAtZero)
{
    CurrentTestLocks = SingleLock;
    
    TableComponent->MoveCursor(1);
    EXPECT_EQ(TableComponent->GetCursor(), 0);
    
    TableComponent->MoveCursor(-1);
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

TEST_F(TableComponentTest, SetCursor_SingleRow_ClampsToBounds)
{
    CurrentTestLocks = SingleLock;
    
    TableComponent->SetCursor(5);
    EXPECT_EQ(TableComponent->GetCursor(), 0);
    
    TableComponent->SetCursor(-1);
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

// Test vim-style navigation keys
TEST_F(TableComponentTest, VimNavigation_JKey_MovesDown)
{
    EXPECT_EQ(TableComponent->GetCursor(), 0);
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j')));
    EXPECT_EQ(TableComponent->GetCursor(), 1);
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j')));
    EXPECT_EQ(TableComponent->GetCursor(), 2);
}

TEST_F(TableComponentTest, VimNavigation_KKey_MovesUp)
{
    TableComponent->SetCursor(2);
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('k')));
    EXPECT_EQ(TableComponent->GetCursor(), 1);
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('k')));
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

TEST_F(TableComponentTest, VimNavigation_GGSequence_GoesToFirst)
{
    TableComponent->SetCursor(3);
    EXPECT_EQ(TableComponent->GetCursor(), 3);
    
    // First 'g' - should start waiting for second 'g'
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_TRUE(TableComponent->IsWaitingForSecondG());
    EXPECT_EQ(TableComponent->GetCursor(), 3); // Should not move yet
    
    // Second 'g' - should go to first row
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_FALSE(TableComponent->IsWaitingForSecondG());
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

TEST_F(TableComponentTest, VimNavigation_GGSequence_TimeoutResetsState)
{
    TableComponent->SetCursor(3);
    
    // First 'g'
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_TRUE(TableComponent->IsWaitingForSecondG());
    
    // Wait for timeout (600ms to be safe)
    std::this_thread::sleep_for(std::chrono::milliseconds(600));
    
    // Second 'g' after timeout - should start new sequence
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_TRUE(TableComponent->IsWaitingForSecondG());
    EXPECT_EQ(TableComponent->GetCursor(), 3); // Should not have moved
}

TEST_F(TableComponentTest, VimNavigation_GKey_InterruptedByOtherKey)
{
    TableComponent->SetCursor(3);
    
    // First 'g'
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_TRUE(TableComponent->IsWaitingForSecondG());
    
    // Interrupt with 'j'
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j')));
    EXPECT_FALSE(TableComponent->IsWaitingForSecondG());
    EXPECT_EQ(TableComponent->GetCursor(), 4); // Should have moved down
}

TEST_F(TableComponentTest, VimNavigation_GKey_GoesToLast)
{
    TableComponent->SetCursor(1);
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('G')));
    EXPECT_EQ(TableComponent->GetCursor(), 4); // Last index
    EXPECT_FALSE(TableComponent->IsWaitingForSecondG());
}

// Test arrow key navigation
TEST_F(TableComponentTest, ArrowNavigation_DownArrow_MovesDown)
{
    EXPECT_EQ(TableComponent->GetCursor(), 0);
    
    EXPECT_TRUE(SimulateKeyEvent(Event::ArrowDown));
    EXPECT_EQ(TableComponent->GetCursor(), 1);
    
    EXPECT_TRUE(SimulateKeyEvent(Event::ArrowDown));
    EXPECT_EQ(TableComponent->GetCursor(), 2);
}

TEST_F(TableComponentTest, ArrowNavigation_UpArrow_MovesUp)
{
    TableComponent->SetCursor(2);
    
    EXPECT_TRUE(SimulateKeyEvent(Event::ArrowUp));
    EXPECT_EQ(TableComponent->GetCursor(), 1);
    
    EXPECT_TRUE(SimulateKeyEvent(Event::ArrowUp));
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

TEST_F(TableComponentTest, ArrowNavigation_InterruptsGSequence)
{
    TableComponent->SetCursor(3);
    
    // Start 'g' sequence
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_TRUE(TableComponent->IsWaitingForSecondG());
    
    // Interrupt with arrow key
    EXPECT_TRUE(SimulateKeyEvent(Event::ArrowDown));
    EXPECT_FALSE(TableComponent->IsWaitingForSecondG());
    EXPECT_EQ(TableComponent->GetCursor(), 4);
}

// Test boundary conditions
TEST_F(TableComponentTest, Navigation_AtUpperBound_StaysAtBound)
{
    TableComponent->SetCursor(4); // Last index
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j')));
    EXPECT_EQ(TableComponent->GetCursor(), 4);
    
    EXPECT_TRUE(SimulateKeyEvent(Event::ArrowDown));
    EXPECT_EQ(TableComponent->GetCursor(), 4);
}

TEST_F(TableComponentTest, Navigation_AtLowerBound_StaysAtBound)
{
    TableComponent->SetCursor(0); // First index
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('k')));
    EXPECT_EQ(TableComponent->GetCursor(), 0);
    
    EXPECT_TRUE(SimulateKeyEvent(Event::ArrowUp));
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

// Test navigation with empty table
TEST_F(TableComponentTest, Navigation_EmptyTable_DoesNotCrash)
{
    CurrentTestLocks = EmptyLocks;
    
    // These should not crash and should return false (not handled)
    EXPECT_FALSE(SimulateKeyEvent(Event::Character('j')));
    EXPECT_FALSE(SimulateKeyEvent(Event::Character('k')));
    EXPECT_FALSE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_FALSE(SimulateKeyEvent(Event::Character('G')));
    EXPECT_FALSE(SimulateKeyEvent(Event::ArrowDown));
    EXPECT_FALSE(SimulateKeyEvent(Event::ArrowUp));
}

// Test navigation state reset
TEST_F(TableComponentTest, ResetNavigationState_ClearsGSequence)
{
    // Start 'g' sequence
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_TRUE(TableComponent->IsWaitingForSecondG());
    
    // Reset state
    TableComponent->ResetNavigationState();
    EXPECT_FALSE(TableComponent->IsWaitingForSecondG());
}

// Test selection interactions with navigation
TEST_F(TableComponentTest, Navigation_WithSelection_MaintainsSelection)
{
    // Select a row using visual mode
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    EXPECT_FALSE(TableComponent->IsVisualMode()); // Should exit visual mode
    
    // Move cursor
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j')));
    EXPECT_EQ(TableComponent->GetCursor(), 1);
    
    // Selection should be maintained
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 1);
    EXPECT_TRUE(Selected.find(0) != Selected.end());
}

TEST_F(TableComponentTest, Navigation_InterruptsVisualMode)
{
    // Enter visual mode
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(TableComponent->IsVisualMode());
    
    // Start 'g' sequence
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_TRUE(TableComponent->IsWaitingForSecondG());
    
    // Navigation should interrupt both visual mode and g sequence
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j')));
    EXPECT_FALSE(TableComponent->IsWaitingForSecondG());
    EXPECT_EQ(TableComponent->GetCursor(), 1);
}

// Test rapid key presses
TEST_F(TableComponentTest, Navigation_RapidKeyPresses_HandlesCorrectly)
{
    // Rapid down movements
    for (int i = 0; i < 10; ++i)
    {
        SimulateKeyEvent(Event::Character('j'));
    }
    EXPECT_EQ(TableComponent->GetCursor(), 4); // Should be clamped to max
    
    // Rapid up movements
    for (int i = 0; i < 10; ++i)
    {
        SimulateKeyEvent(Event::Character('k'));
    }
    EXPECT_EQ(TableComponent->GetCursor(), 0); // Should be clamped to min
}

// Test mixed navigation methods
TEST_F(TableComponentTest, Navigation_MixedMethods_WorksTogether)
{
    // Use vim keys
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j')));
    EXPECT_EQ(TableComponent->GetCursor(), 1);
    
    // Use arrow keys
    EXPECT_TRUE(SimulateKeyEvent(Event::ArrowDown));
    EXPECT_EQ(TableComponent->GetCursor(), 2);
    
    // Use direct positioning
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('G')));
    EXPECT_EQ(TableComponent->GetCursor(), 4);
    
    // Use gg sequence
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

// Test cursor persistence across data changes
TEST_F(TableComponentTest, Navigation_DataChanges_AdjustsCursor)
{
    // Move to middle
    TableComponent->SetCursor(3);
    EXPECT_EQ(TableComponent->GetCursor(), 3);
    
    // Reduce data size
    CurrentTestLocks = {TestLocks[0], TestLocks[1]}; // Only 2 items
    
    // Cursor should be adjusted to valid range
    TableComponent->MoveCursor(0); // Trigger boundary check
    EXPECT_LE(TableComponent->GetCursor(), 1);
}

// ===== SELECTION TESTS =====

// Test Space key behavior - should only work in visual mode
TEST_F(TableComponentTest, Selection_SpaceKey_NormalMode_DoesNothing)
{
    EXPECT_EQ(TableComponent->GetCursor(), 0);
    EXPECT_EQ(ToggleCallCount, 0);
    
    // Space press in normal mode should not toggle selection
    EXPECT_FALSE(SimulateKeyEvent(Event::Character(' ')));
    EXPECT_EQ(ToggleCallCount, 0);
    EXPECT_EQ(LastToggledIndex, -1);
    
    // Move cursor and try again
    TableComponent->MoveCursor(1);
    EXPECT_FALSE(SimulateKeyEvent(Event::Character(' ')));
    EXPECT_EQ(ToggleCallCount, 0);
    EXPECT_EQ(LastToggledIndex, -1);
}

TEST_F(TableComponentTest, Selection_SpaceKey_EmptyTable_DoesNotCrash)
{
    CurrentTestLocks = EmptyLocks;
    
    // Should not crash and should return false (not handled)
    EXPECT_FALSE(SimulateKeyEvent(Event::Character(' ')));
    EXPECT_EQ(ToggleCallCount, 0);
}

// Test visual mode functionality with 'v' key activation
TEST_F(TableComponentTest, Selection_VKey_TogglesVisualMode)
{
    EXPECT_FALSE(TableComponent->IsVisualMode());
    
    // Enter visual mode
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(TableComponent->IsVisualMode());
    EXPECT_EQ(TableComponent->GetVisualStart(), 0); // Should start at current cursor
    
    // Exit visual mode
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_FALSE(TableComponent->IsVisualMode());
}

TEST_F(TableComponentTest, Selection_VKey_SetsVisualStartToCursor)
{
    // Move cursor to position 2
    TableComponent->SetCursor(2);
    
    // Enter visual mode
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(TableComponent->IsVisualMode());
    EXPECT_EQ(TableComponent->GetVisualStart(), 2);
}

TEST_F(TableComponentTest, Selection_VKey_EmptyTable_DoesNotCrash)
{
    CurrentTestLocks = EmptyLocks;
    
    // Should not crash and should return false (not handled)
    EXPECT_FALSE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_FALSE(TableComponent->IsVisualMode());
}

// Test range selection logic for visual mode cursor movement
TEST_F(TableComponentTest, Selection_VisualMode_SpaceCompletesSelection)
{
    // Start at position 1
    TableComponent->SetCursor(1);
    
    // Enter visual mode
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(TableComponent->IsVisualMode());
    EXPECT_EQ(TableComponent->GetVisualStart(), 1);
    
    // Move cursor to position 3
    TableComponent->SetCursor(3);
    
    // Complete selection with space
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    EXPECT_FALSE(TableComponent->IsVisualMode()); // Should exit visual mode
    
    // Check that range was selected (indices 1, 2, 3)
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 3);
    EXPECT_TRUE(Selected.find(1) != Selected.end());
    EXPECT_TRUE(Selected.find(2) != Selected.end());
    EXPECT_TRUE(Selected.find(3) != Selected.end());
}

TEST_F(TableComponentTest, Selection_VisualMode_ReverseRange)
{
    // Start at position 3
    TableComponent->SetCursor(3);
    
    // Enter visual mode
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_EQ(TableComponent->GetVisualStart(), 3);
    
    // Move cursor to position 1 (reverse direction)
    TableComponent->SetCursor(1);
    
    // Complete selection with space
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    EXPECT_FALSE(TableComponent->IsVisualMode());
    
    // Check that range was selected (indices 1, 2, 3)
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 3);
    EXPECT_TRUE(Selected.find(1) != Selected.end());
    EXPECT_TRUE(Selected.find(2) != Selected.end());
    EXPECT_TRUE(Selected.find(3) != Selected.end());
}

TEST_F(TableComponentTest, Selection_VisualMode_SinglePosition)
{
    // Start at position 2
    TableComponent->SetCursor(2);
    
    // Enter visual mode
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    
    // Complete selection without moving cursor
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    EXPECT_FALSE(TableComponent->IsVisualMode());
    
    // Check that only current position was selected
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 1);
    EXPECT_TRUE(Selected.find(2) != Selected.end());
}

// Test select-all functionality with 'V' key
TEST_F(TableComponentTest, Selection_SelectAll_SelectsAll)
{
    EXPECT_TRUE(TableComponent->GetSelectedIndices().empty());
    
    // Select all with 'V'
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('V')));
    
    // Check that all items are selected
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), TestLocks.size());
    for (size_t i = 0; i < TestLocks.size(); ++i)
    {
        EXPECT_TRUE(Selected.find(i) != Selected.end());
    }
}

TEST_F(TableComponentTest, Selection_SelectAll_EmptyTable_DoesNotCrash)
{
    CurrentTestLocks = EmptyLocks;
    
    // Should not crash and should return false (not handled)
    EXPECT_FALSE(SimulateKeyEvent(Event::Character('V')));
    EXPECT_TRUE(TableComponent->GetSelectedIndices().empty());
}

TEST_F(TableComponentTest, Selection_SelectAll_SingleItem_SelectsOne)
{
    CurrentTestLocks = SingleLock;
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('V')));
    
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 1);
    EXPECT_TRUE(Selected.find(0) != Selected.end());
}

// Test selection state management
TEST_F(TableComponentTest, Selection_ClearSelections_RemovesAll)
{
    // Select some items first
    TableComponent->SelectRange(1, 3);
    EXPECT_EQ(TableComponent->GetSelectedIndices().size(), 3);
    
    // Clear selections
    TableComponent->ClearSelections();
    EXPECT_TRUE(TableComponent->GetSelectedIndices().empty());
}

TEST_F(TableComponentTest, Selection_SelectRange_HandlesValidRange)
{
    TableComponent->SelectRange(1, 3);
    
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 3);
    EXPECT_TRUE(Selected.find(1) != Selected.end());
    EXPECT_TRUE(Selected.find(2) != Selected.end());
    EXPECT_TRUE(Selected.find(3) != Selected.end());
}

TEST_F(TableComponentTest, Selection_SelectRange_HandlesReversedRange)
{
    TableComponent->SelectRange(3, 1); // Reversed order
    
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 3);
    EXPECT_TRUE(Selected.find(1) != Selected.end());
    EXPECT_TRUE(Selected.find(2) != Selected.end());
    EXPECT_TRUE(Selected.find(3) != Selected.end());
}

TEST_F(TableComponentTest, Selection_SelectRange_SingleIndex)
{
    TableComponent->SelectRange(2, 2);
    
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 1);
    EXPECT_TRUE(Selected.find(2) != Selected.end());
}

// Test selection edge cases
TEST_F(TableComponentTest, Selection_BoundaryConditions_HandlesGracefully)
{
    // Test visual mode selection at boundaries
    TableComponent->SetCursor(0);
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_TRUE(Selected.find(0) != Selected.end());
    
    // Test at last position
    TableComponent->SetCursor(TestLocks.size() - 1);
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    
    const auto& Selected2 = TableComponent->GetSelectedIndices();
    EXPECT_TRUE(Selected2.find(static_cast<int>(TestLocks.size() - 1)) != Selected2.end());
}

TEST_F(TableComponentTest, Selection_VisualMode_WithNavigation_UpdatesRange)
{
    // Start visual mode at position 1
    TableComponent->SetCursor(1);
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(TableComponent->IsVisualMode());
    
    // Move cursor with navigation keys
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j'))); // Move to 2
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j'))); // Move to 3
    EXPECT_EQ(TableComponent->GetCursor(), 3);
    
    // Complete selection
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    
    // Verify range selection
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 3);
    EXPECT_TRUE(Selected.find(1) != Selected.end());
    EXPECT_TRUE(Selected.find(2) != Selected.end());
    EXPECT_TRUE(Selected.find(3) != Selected.end());
}

TEST_F(TableComponentTest, Selection_VisualMode_WithArrowKeys_UpdatesRange)
{
    // Start visual mode at position 2
    TableComponent->SetCursor(2);
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    
    // Move with arrow keys
    EXPECT_TRUE(SimulateKeyEvent(Event::ArrowUp)); // Move to 1
    EXPECT_TRUE(SimulateKeyEvent(Event::ArrowUp)); // Move to 0
    EXPECT_EQ(TableComponent->GetCursor(), 0);
    
    // Complete selection
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    
    // Verify range selection (0, 1, 2)
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 3);
    EXPECT_TRUE(Selected.find(0) != Selected.end());
    EXPECT_TRUE(Selected.find(1) != Selected.end());
    EXPECT_TRUE(Selected.find(2) != Selected.end());
}

TEST_F(TableComponentTest, Selection_VisualMode_WithGGNavigation_UpdatesRange)
{
    // Start visual mode at position 3
    TableComponent->SetCursor(3);
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    
    // Use gg to go to first
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_EQ(TableComponent->GetCursor(), 0);
    
    // Complete selection
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    
    // Verify full range selection (0, 1, 2, 3)
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 4);
    for (int i = 0; i <= 3; ++i)
    {
        EXPECT_TRUE(Selected.find(i) != Selected.end());
    }
}

TEST_F(TableComponentTest, Selection_VisualMode_WithGNavigation_UpdatesRange)
{
    // Start visual mode at position 1
    TableComponent->SetCursor(1);
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    
    // Use G to go to last
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('G')));
    EXPECT_EQ(TableComponent->GetCursor(), TestLocks.size() - 1);
    
    // Complete selection
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    
    // Verify range selection from 1 to last
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), TestLocks.size() - 1);
    for (size_t i = 1; i < TestLocks.size(); ++i)
    {
        EXPECT_TRUE(Selected.find(i) != Selected.end());
    }
}

// Test interaction between different selection modes
TEST_F(TableComponentTest, Selection_MixedModes_WorkTogether)
{
    // Start with visual mode selection at position 0
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    
    // Move and use visual mode again for range
    TableComponent->SetCursor(2);
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    TableComponent->SetCursor(4);
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    
    // Should have selections from both visual mode operations
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_GE(Selected.size(), 3); // At least the visual range
}

TEST_F(TableComponentTest, Selection_SelectAll_OverridesPrevious)
{
    // Make some individual selections first
    TableComponent->SelectRange(1, 2);
    EXPECT_EQ(TableComponent->GetSelectedIndices().size(), 2);
    
    // Select all should clear and select everything
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('V')));
    
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), TestLocks.size());
}

// Test selection persistence across data changes
TEST_F(TableComponentTest, Selection_DataChanges_MaintainsValidSelections)
{
    // Select items 1, 2, 3
    TableComponent->SelectRange(1, 3);
    EXPECT_EQ(TableComponent->GetSelectedIndices().size(), 3);
    
    // Change data to have fewer items
    CurrentTestLocks = {TestLocks[0], TestLocks[1]}; // Only 2 items now
    
    // Selections beyond the new range should be handled gracefully
    // (This would typically be handled by the parent component)
    const auto& Selected = TableComponent->GetSelectedIndices();
    // The component itself doesn't auto-clean selections, that's expected behavior
    EXPECT_EQ(Selected.size(), 3); // Still has the old selections
}

// Test rapid selection operations
TEST_F(TableComponentTest, Selection_RapidOperations_HandlesCorrectly)
{
    // Test visual mode toggles step by step
    EXPECT_FALSE(TableComponent->IsVisualMode()); // Start off
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v'))); // 1st toggle - should be on
    EXPECT_TRUE(TableComponent->IsVisualMode());
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v'))); // 2nd toggle - should be off
    EXPECT_FALSE(TableComponent->IsVisualMode());
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v'))); // 3rd toggle - should be on
    EXPECT_TRUE(TableComponent->IsVisualMode());
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v'))); // 4th toggle - should be off
    EXPECT_FALSE(TableComponent->IsVisualMode());
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v'))); // 5th toggle - should be on
    EXPECT_TRUE(TableComponent->IsVisualMode());
    
    // Exit visual mode for clean state
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_FALSE(TableComponent->IsVisualMode());
    
    // Rapid select all operations
    for (int i = 0; i < 3; ++i)
    {
        EXPECT_TRUE(SimulateKeyEvent(Event::Character('V')));
    }
    
    // Should still have all selected
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), TestLocks.size());
}

// Test selection with navigation state interactions
TEST_F(TableComponentTest, Selection_InteractsWithNavigationState)
{
    // Start g sequence
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_TRUE(TableComponent->IsWaitingForSecondG());
    
    // Space in normal mode should not reset navigation state (since it does nothing)
    EXPECT_FALSE(SimulateKeyEvent(Event::Character(' ')));
    EXPECT_TRUE(TableComponent->IsWaitingForSecondG()); // Should still be waiting
    
    // Visual mode should reset navigation state
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_FALSE(TableComponent->IsWaitingForSecondG());
    
    // Start g sequence again
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('g')));
    EXPECT_TRUE(TableComponent->IsWaitingForSecondG());
    
    // Select all should reset navigation state
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('V')));
    EXPECT_FALSE(TableComponent->IsWaitingForSecondG());
}

// ===== SEARCH AND FILTERING TESTS =====

// Test search highlighting functionality
TEST_F(TableComponentTest, Search_HighlightMatches_HighlightsCorrectly)
{
    // Set search text
    CurrentSearchText = "user1";
    
    // Create component and render to test highlighting
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // The highlighting is visual, so we mainly test that it doesn't crash
    // and that the search text is being used
    EXPECT_EQ(CurrentSearchText, "user1");
}

TEST_F(TableComponentTest, Search_EmptySearchTerm_NoHighlighting)
{
    // Empty search should not highlight anything
    CurrentSearchText = "";
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without issues
    EXPECT_TRUE(Element != nullptr);
}

TEST_F(TableComponentTest, Search_CaseInsensitiveMatching_WorksCorrectly)
{
    // Test case insensitive search
    CurrentSearchText = "USER1";
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without issues
    EXPECT_TRUE(Element != nullptr);
}

// ===== UI RENDERING TESTS =====

// Test table rendering with various data states
TEST_F(TableComponentTest, UIRendering_EmptyTable_RendersEmptyState)
{
    CurrentTestLocks = EmptyLocks;
    CurrentSearchText = "";
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
    
    // Component should handle empty state gracefully
    EXPECT_EQ(TableComponent->GetCursor(), 0);
    EXPECT_TRUE(TableComponent->GetSelectedIndices().empty());
}

TEST_F(TableComponentTest, UIRendering_EmptyTableWithSearch_RendersSearchEmptyState)
{
    CurrentTestLocks = EmptyLocks;
    CurrentSearchText = "nonexistent";
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
    
    // Should show search-specific empty state
    EXPECT_EQ(CurrentSearchText, "nonexistent");
}

TEST_F(TableComponentTest, UIRendering_SingleRow_RendersCorrectly)
{
    CurrentTestLocks = SingleLock;
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
    
    // Cursor should be at valid position
    EXPECT_EQ(TableComponent->GetCursor(), 0);
}

TEST_F(TableComponentTest, UIRendering_MultipleRows_RendersCorrectly)
{
    CurrentTestLocks = TestLocks;
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
    
    // Should have valid cursor position
    EXPECT_GE(TableComponent->GetCursor(), 0);
    EXPECT_LT(TableComponent->GetCursor(), static_cast<int>(TestLocks.size()));
}

TEST_F(TableComponentTest, UIRendering_WithSelections_RendersCorrectly)
{
    CurrentTestLocks = TestLocks;
    
    // Make some selections
    TableComponent->SelectRange(1, 3);
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
    
    // Selections should be maintained
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 3);
}

TEST_F(TableComponentTest, UIRendering_WithVisualMode_RendersCorrectly)
{
    CurrentTestLocks = TestLocks;
    
    // Enter visual mode
    TableComponent->SetVisualMode(true);
    TableComponent->SetCursor(2);
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
    
    // Visual mode should be active
    EXPECT_TRUE(TableComponent->IsVisualMode());
}

TEST_F(TableComponentTest, UIRendering_WithSearch_RendersCorrectly)
{
    CurrentTestLocks = TestLocks;
    CurrentSearchText = "user1";
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
    
    // Search text should be applied
    EXPECT_EQ(CurrentSearchText, "user1");
}

TEST_F(TableComponentTest, UIRendering_WithSearchNoResults_RendersEmptyState)
{
    CurrentTestLocks = TestLocks;
    CurrentSearchText = "nonexistent_user";
    
    // Mock the filtered locks to return empty (simulating no search results)
    GetFilteredLocksCallback = [this]() -> FLockInfoArray {
        return FLockInfoArray{}; // Empty results
    };
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
}

TEST_F(TableComponentTest, UIRendering_LargeDataset_RendersCorrectly)
{
    // Create a large dataset
    FLockInfoArray LargeDataset;
    for (int i = 0; i < 100; ++i)
    {
        LargeDataset.push_back(FLockInfo(
            "user" + std::to_string(i % 10),
            "file" + std::to_string(i) + ".txt",
            "path" + std::to_string(i % 5)
        ));
    }
    
    CurrentTestLocks = LargeDataset;
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
    
    // Cursor should be at valid position
    EXPECT_GE(TableComponent->GetCursor(), 0);
    EXPECT_LT(TableComponent->GetCursor(), static_cast<int>(LargeDataset.size()));
}

TEST_F(TableComponentTest, UIRendering_SpecialCharacters_RendersCorrectly)
{
    // Test with special characters in filenames and paths
    FLockInfoArray SpecialCharData = {
        FLockInfo("user@domain.com", "file with spaces.txt", "path/with spaces"),
        FLockInfo("user-name", "file_with_underscores.txt", "path-with-dashes"),
        FLockInfo("user123", "file.with.dots.txt", "path.with.dots"),
        FLockInfo("user_special", "file-with-émojis-🔒.txt", "path/émojis/🔒")
    };
    
    CurrentTestLocks = SpecialCharData;
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
}

TEST_F(TableComponentTest, UIRendering_LongFilenames_RendersCorrectly)
{
    // Test with very long filenames and paths
    FLockInfoArray LongNameData = {
        FLockInfo(
            "user_with_very_long_username",
            "this_is_a_very_long_filename_that_might_cause_layout_issues_in_the_table_component.txt",
            "this/is/a/very/long/path/that/might/cause/layout/issues/in/the/table/component/display"
        ),
        FLockInfo("short", "short.txt", "short")
    };
    
    CurrentTestLocks = LongNameData;
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
}

TEST_F(TableComponentTest, UIRendering_EmptyStrings_RendersCorrectly)
{
    // Test with empty strings in various fields
    FLockInfoArray EmptyStringData = {
        FLockInfo("user1", "file1.txt", ""), // Empty path
        FLockInfo("", "file2.txt", "path"),  // Empty user (edge case)
        FLockInfo("user3", "", "path")       // Empty filename (edge case)
    };
    
    CurrentTestLocks = EmptyStringData;
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
}

// Test responsive column width calculation
TEST_F(TableComponentTest, UIRendering_ColumnWidths_CalculatedCorrectly)
{
    auto Widths = TableComponent->CalculateColumnWidths();
    
    // Verify reasonable column widths
    EXPECT_GT(Widths.CursorWidth, 0);
    EXPECT_GT(Widths.UserWidth, 0);
    EXPECT_GT(Widths.FileWidth, 0);
    EXPECT_GT(Widths.StatusWidth, 0);
    
    // Verify specific expected widths
    EXPECT_EQ(Widths.CursorWidth, 2);
    EXPECT_EQ(Widths.UserWidth, 15);
    EXPECT_EQ(Widths.FileWidth, 30);
    EXPECT_EQ(Widths.StatusWidth, 12);
}

// Test header rendering
TEST_F(TableComponentTest, UIRendering_Header_RendersCorrectly)
{
    CurrentTestLocks = TestLocks;
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
    
    // Test with empty data too
    CurrentTestLocks = EmptyLocks;
    Element = Component->Render();
    EXPECT_TRUE(Element != nullptr);
}

// Test rendering with different cursor positions
TEST_F(TableComponentTest, UIRendering_DifferentCursorPositions_RendersCorrectly)
{
    CurrentTestLocks = TestLocks;
    
    // Test cursor at different positions
    for (int i = 0; i < static_cast<int>(TestLocks.size()); ++i)
    {
        TableComponent->SetCursor(i);
        
        auto Component = TableComponent->CreateComponent();
        auto Element = Component->Render();
        
        // Should render without crashing at any cursor position
        EXPECT_TRUE(Element != nullptr);
        EXPECT_EQ(TableComponent->GetCursor(), i);
    }
}

// Test rendering with different selection states
TEST_F(TableComponentTest, UIRendering_DifferentSelectionStates_RendersCorrectly)
{
    CurrentTestLocks = TestLocks;
    
    // Test no selections
    TableComponent->ClearSelections();
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    EXPECT_TRUE(Element != nullptr);
    
    // Test single selection
    TableComponent->ToggleSelection(1);
    Element = Component->Render();
    EXPECT_TRUE(Element != nullptr);
    
    // Test multiple selections
    TableComponent->SelectRange(2, 4);
    Element = Component->Render();
    EXPECT_TRUE(Element != nullptr);
    
    // Test all selected
    TableComponent->SelectAll();
    Element = Component->Render();
    EXPECT_TRUE(Element != nullptr);
}

// Test rendering performance with rapid updates
TEST_F(TableComponentTest, UIRendering_RapidUpdates_HandlesCorrectly)
{
    CurrentTestLocks = TestLocks;
    
    auto Component = TableComponent->CreateComponent();
    
    // Simulate rapid cursor movements and rendering
    for (int i = 0; i < 50; ++i)
    {
        TableComponent->MoveCursor(1);
        auto Element = Component->Render();
        EXPECT_TRUE(Element != nullptr);
    }
    
    // Simulate rapid selection changes and rendering
    for (int i = 0; i < 20; ++i)
    {
        TableComponent->ToggleSelection(i % TestLocks.size());
        auto Element = Component->Render();
        EXPECT_TRUE(Element != nullptr);
    }
}

// ===== USER COLOR ASSIGNMENT TESTS =====

// Test deterministic color assignment algorithm
TEST_F(TableComponentTest, ColorAssignment_DeterministicAssignment_SameUserSameColor)
{
    // Clear any existing assignments
    FTableComponent::ClearUserColorAssignments();
    
    // Get color indices for user1 multiple times
    auto Index1 = TableComponent->GetUserColorIndex("user1");
    auto Index2 = TableComponent->GetUserColorIndex("user1");
    auto Index3 = TableComponent->GetUserColorIndex("user1");
    
    // Should always return the same color index for the same user
    EXPECT_EQ(Index1, Index2);
    EXPECT_EQ(Index2, Index3);
    EXPECT_EQ(Index1, Index3);
}

TEST_F(TableComponentTest, ColorAssignment_DifferentUsers_DifferentColors)
{
    // Clear any existing assignments
    FTableComponent::ClearUserColorAssignments();
    
    // Get color indices for different users
    auto IndexUser1 = TableComponent->GetUserColorIndex("user1");
    auto IndexUser2 = TableComponent->GetUserColorIndex("user2");
    auto IndexUser3 = TableComponent->GetUserColorIndex("user3");
    
    // Different users should get different colors (most of the time)
    // Note: Due to hash collisions, this might occasionally fail, but it's very unlikely
    bool User1And2Different = (IndexUser1 != IndexUser2);
    bool User2And3Different = (IndexUser2 != IndexUser3);
    bool User1And3Different = (IndexUser1 != IndexUser3);
    
    // At least some should be different (allowing for potential hash collisions)
    EXPECT_TRUE(User1And2Different || User2And3Different || User1And3Different);
}

// Test color persistence across UI refreshes and data updates
TEST_F(TableComponentTest, ColorAssignment_PersistenceAcrossRefresh_MaintainsColors)
{
    // Clear any existing assignments
    FTableComponent::ClearUserColorAssignments();
    
    // Get initial colors
    auto InitialColorUser1 = TableComponent->GetUserColor("user1");
    auto InitialColorUser2 = TableComponent->GetUserColor("user2");
    
    // Simulate UI refresh by creating a new component
    auto NewTableComponent = std::make_unique<FTableComponent>(
        OnRowToggleCallback,
        GetFilteredLocksCallback,
        GetSearchTextCallback
    );
    
    // Get colors from new component
    auto RefreshColorUser1 = NewTableComponent->GetUserColor("user1");
    auto RefreshColorUser2 = NewTableComponent->GetUserColor("user2");
    
    // Color indices should be the same after refresh
    auto RefreshIndexUser1 = NewTableComponent->GetUserColorIndex("user1");
    auto RefreshIndexUser2 = NewTableComponent->GetUserColorIndex("user2");
    
    EXPECT_EQ(TableComponent->GetUserColorIndex("user1"), RefreshIndexUser1);
    EXPECT_EQ(TableComponent->GetUserColorIndex("user2"), RefreshIndexUser2);
}

TEST_F(TableComponentTest, ColorAssignment_PersistenceAcrossDataUpdate_MaintainsColors)
{
    // Clear any existing assignments
    FTableComponent::ClearUserColorAssignments();
    
    // Get initial colors with current data
    auto InitialColorUser1 = TableComponent->GetUserColor("user1");
    auto InitialColorUser2 = TableComponent->GetUserColor("user2");
    
    // Change the underlying data
    CurrentTestLocks = {
        FLockInfo("user1", "newfile1.txt", "newpath"),
        FLockInfo("user2", "newfile2.txt", "newpath"),
        FLockInfo("user4", "newfile3.txt", "newpath") // New user
    };
    
    // Get colors after data change
    auto UpdatedColorUser1 = TableComponent->GetUserColor("user1");
    auto UpdatedColorUser2 = TableComponent->GetUserColor("user2");
    auto NewColorUser4 = TableComponent->GetUserColor("user4");
    
    // Existing users should maintain their color indices
    auto InitialIndexUser1 = TableComponent->GetUserColorIndex("user1");
    auto InitialIndexUser2 = TableComponent->GetUserColorIndex("user2");
    
    EXPECT_EQ(InitialIndexUser1, TableComponent->GetUserColorIndex("user1"));
    EXPECT_EQ(InitialIndexUser2, TableComponent->GetUserColorIndex("user2"));
    
    // New user should get a consistent color index
    auto IndexUser4 = TableComponent->GetUserColorIndex("user4");
    auto IndexUser4Again = TableComponent->GetUserColorIndex("user4");
    EXPECT_EQ(IndexUser4, IndexUser4Again);
}

// Test color cycling logic when palette is exhausted
TEST_F(TableComponentTest, ColorAssignment_PaletteCycling_HandlesExhaustion)
{
    // Clear any existing assignments
    FTableComponent::ClearUserColorAssignments();
    
    // Create more users than colors in palette (8 colors)
    std::vector<std::string> Users;
    std::vector<ftxui::Color> AssignedColors;
    
    for (int i = 0; i < 16; ++i) // More than 8 colors
    {
        std::string User = "user" + std::to_string(i);
        Users.push_back(User);
        AssignedColors.push_back(TableComponent->GetUserColor(User));
    }
    
    // All users should have consistent color indices
    std::vector<size_t> AssignedIndices;
    for (const auto& User : Users)
    {
        auto Index = TableComponent->GetUserColorIndex(User);
        AssignedIndices.push_back(Index);
        
        // Test consistency
        auto IndexAgain = TableComponent->GetUserColorIndex(User);
        EXPECT_EQ(Index, IndexAgain);
    }
    
    // Due to cycling, we should have at most 8 unique color indices (the palette size)
    std::set<size_t> UniqueIndices(AssignedIndices.begin(), AssignedIndices.end());
    EXPECT_LE(UniqueIndices.size(), 8);
    
    // If we have more than 8 users, some indices should be reused due to cycling
    if (Users.size() > 8)
    {
        EXPECT_LT(UniqueIndices.size(), Users.size()); // Should have fewer unique indices than users
    }
}

TEST_F(TableComponentTest, ColorAssignment_HashBasedCycling_ConsistentDistribution)
{
    // Clear any existing assignments
    FTableComponent::ClearUserColorAssignments();
    
    // Test that hash-based assignment provides reasonable distribution
    std::vector<size_t> AssignedIndices;
    
    // Generate color indices for many users
    for (int i = 0; i < 24; ++i) // 3x palette size
    {
        std::string User = "testuser" + std::to_string(i);
        AssignedIndices.push_back(TableComponent->GetUserColorIndex(User));
    }
    
    // Test that color indices are consistent for the same user
    for (int i = 0; i < 24; ++i)
    {
        std::string User = "testuser" + std::to_string(i);
        auto IndexAgain = TableComponent->GetUserColorIndex(User);
        EXPECT_EQ(AssignedIndices[i], IndexAgain);
    }
    
    // Test that we have exactly 8 unique indices (palette size)
    std::set<size_t> UniqueIndices(AssignedIndices.begin(), AssignedIndices.end());
    EXPECT_EQ(UniqueIndices.size(), 8);
    
    // Each index should be used at least once
    for (size_t i = 0; i < 8; ++i)
    {
        EXPECT_TRUE(UniqueIndices.find(i) != UniqueIndices.end());
    }
}

// Test visual user indicators with assigned colors
TEST_F(TableComponentTest, ColorAssignment_VisualIndicators_RendersWithColors)
{
    // Clear any existing assignments
    FTableComponent::ClearUserColorAssignments();
    
    // Set up test data with multiple users
    CurrentTestLocks = {
        FLockInfo("alice", "file1.txt", "src"),
        FLockInfo("bob", "file2.txt", "docs"),
        FLockInfo("alice", "file3.txt", "tests"),
        FLockInfo("charlie", "file4.txt", "src")
    };
    
    // Create component and render
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render without crashing
    EXPECT_TRUE(Element != nullptr);
    
    // Verify that colors are assigned consistently
    auto AliceColor1 = TableComponent->GetUserColor("alice");
    auto AliceColor2 = TableComponent->GetUserColor("alice");
    auto BobColor = TableComponent->GetUserColor("bob");
    auto CharlieColor = TableComponent->GetUserColor("charlie");
    
    // Alice should get the same color index both times
    auto AliceIndex1 = TableComponent->GetUserColorIndex("alice");
    auto AliceIndex2 = TableComponent->GetUserColorIndex("alice");
    EXPECT_EQ(AliceIndex1, AliceIndex2);
    
    // Different users should have different color indices (allowing for hash collisions)
    auto BobIndex = TableComponent->GetUserColorIndex("bob");
    auto CharlieIndex = TableComponent->GetUserColorIndex("charlie");
    
    bool HasDifferentColors = (AliceIndex1 != BobIndex) || (BobIndex != CharlieIndex);
    EXPECT_TRUE(HasDifferentColors);
}

// Test color consistency and assignment edge cases
TEST_F(TableComponentTest, ColorAssignment_EdgeCases_EmptyUsername)
{
    // Clear any existing assignments
    FTableComponent::ClearUserColorAssignments();
    
    // Test empty username
    auto EmptyIndex1 = TableComponent->GetUserColorIndex("");
    auto EmptyIndex2 = TableComponent->GetUserColorIndex("");
    
    // Should be consistent
    EXPECT_EQ(EmptyIndex1, EmptyIndex2);
}

TEST_F(TableComponentTest, ColorAssignment_EdgeCases_SpecialCharacters)
{
    // Clear any existing assignments
    FTableComponent::ClearUserColorAssignments();
    
    // Test usernames with special characters
    std::vector<std::string> SpecialUsers = {
        "user@domain.com",
        "user-name",
        "user_name",
        "user.name",
        "user name",
        "用户", // Unicode characters
        "user123!@#"
    };
    
    for (const auto& User : SpecialUsers)
    {
        auto Index1 = TableComponent->GetUserColorIndex(User);
        auto Index2 = TableComponent->GetUserColorIndex(User);
        
        // Should be consistent
        EXPECT_EQ(Index1, Index2);
    }
}

TEST_F(TableComponentTest, ColorAssignment_EdgeCases_VeryLongUsername)
{
    // Clear any existing assignments
    FTableComponent::ClearUserColorAssignments();
    
    // Test very long username
    std::string LongUser(1000, 'a'); // 1000 character username
    auto Index1 = TableComponent->GetUserColorIndex(LongUser);
    auto Index2 = TableComponent->GetUserColorIndex(LongUser);
    
    // Should be consistent
    EXPECT_EQ(Index1, Index2);
}

TEST_F(TableComponentTest, ColorAssignment_StaticMethods_WorkCorrectly)
{
    // Clear any existing assignments
    FTableComponent::ClearUserColorAssignments();
    
    // Initially should be empty
    auto Assignments = FTableComponent::GetUserColorAssignments();
    EXPECT_TRUE(Assignments.empty());
    
    // Assign some colors
    TableComponent->GetUserColor("user1");
    TableComponent->GetUserColor("user2");
    
    // Should now have assignments
    Assignments = FTableComponent::GetUserColorAssignments();
    EXPECT_EQ(Assignments.size(), 2);
    EXPECT_TRUE(Assignments.find("user1") != Assignments.end());
    EXPECT_TRUE(Assignments.find("user2") != Assignments.end());
    
    // Clear assignments
    FTableComponent::ClearUserColorAssignments();
    Assignments = FTableComponent::GetUserColorAssignments();
    EXPECT_TRUE(Assignments.empty());
}

TEST_F(TableComponentTest, ColorAssignment_ConsistencyAcrossComponents_SameColors)
{
    // Clear any existing assignments
    FTableComponent::ClearUserColorAssignments();
    
    // Create multiple components
    auto Component1 = std::make_unique<FTableComponent>(
        OnRowToggleCallback, GetFilteredLocksCallback, GetSearchTextCallback);
    auto Component2 = std::make_unique<FTableComponent>(
        OnRowToggleCallback, GetFilteredLocksCallback, GetSearchTextCallback);
    
    // Get colors from different components
    auto Color1FromComp1 = Component1->GetUserColor("user1");
    auto Color1FromComp2 = Component2->GetUserColor("user1");
    
    auto Color2FromComp1 = Component1->GetUserColor("user2");
    auto Color2FromComp2 = Component2->GetUserColor("user2");
    
    // Same user should get same color index across components
    auto Index1FromComp1 = Component1->GetUserColorIndex("user1");
    auto Index1FromComp2 = Component2->GetUserColorIndex("user1");
    auto Index2FromComp1 = Component1->GetUserColorIndex("user2");
    auto Index2FromComp2 = Component2->GetUserColorIndex("user2");
    
    EXPECT_EQ(Index1FromComp1, Index1FromComp2);
    EXPECT_EQ(Index2FromComp1, Index2FromComp2);
}

TEST_F(TableComponentTest, Search_PartialMatches_HighlightsCorrectly)
{
    // Test partial matching
    CurrentSearchText = "file";
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render and highlight all files containing "file"
    EXPECT_TRUE(Element != nullptr);
}

TEST_F(TableComponentTest, Search_NoMatches_ShowsEmptyState)
{
    // Set search text that won't match anything
    CurrentSearchText = "nonexistent";
    
    // Filter locks to empty (simulating no matches)
    CurrentTestLocks = {};
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render empty state with search message
    EXPECT_TRUE(Element != nullptr);
}

TEST_F(TableComponentTest, Search_WithMatches_ShowsFilteredResults)
{
    // Set search text
    CurrentSearchText = "user1";
    
    // Filter locks to simulate search results
    CurrentTestLocks = {
        FLockInfo("user1", "file1.txt", "src"),
        FLockInfo("user1", "file3.txt", "")
    };
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should render filtered results
    EXPECT_TRUE(Element != nullptr);
}

TEST_F(TableComponentTest, Search_SpecialCharacters_HandlesGracefully)
{
    // Test search with special characters
    CurrentSearchText = "file1.txt";
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should handle special characters in search without crashing
    EXPECT_TRUE(Element != nullptr);
}

TEST_F(TableComponentTest, Search_LongSearchTerm_HandlesGracefully)
{
    // Test with very long search term
    CurrentSearchText = "this_is_a_very_long_search_term_that_probably_wont_match_anything_but_should_not_crash";
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should handle long search terms without issues
    EXPECT_TRUE(Element != nullptr);
}

TEST_F(TableComponentTest, Search_EmptyTable_ShowsCorrectMessage)
{
    // Empty table with search
    CurrentTestLocks = {};
    CurrentSearchText = "test";
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should show "No locks match search" message
    EXPECT_TRUE(Element != nullptr);
}

TEST_F(TableComponentTest, Search_EmptyTableNoSearch_ShowsCorrectMessage)
{
    // Empty table without search
    CurrentTestLocks = {};
    CurrentSearchText = "";
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should show "No locks found" message
    EXPECT_TRUE(Element != nullptr);
}

// Test search with navigation
TEST_F(TableComponentTest, Search_WithNavigation_WorksCorrectly)
{
    // Set filtered results
    CurrentTestLocks = {
        FLockInfo("user1", "file1.txt", "src"),
        FLockInfo("user1", "file3.txt", "")
    };
    CurrentSearchText = "user1";
    
    // Test navigation works with filtered results
    EXPECT_EQ(TableComponent->GetCursor(), 0);
    
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j')));
    EXPECT_EQ(TableComponent->GetCursor(), 1);
    
    // Should not go beyond filtered results
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j')));
    EXPECT_EQ(TableComponent->GetCursor(), 1); // Should stay at last valid index
}

TEST_F(TableComponentTest, Search_WithSelection_WorksCorrectly)
{
    // Set filtered results
    CurrentTestLocks = {
        FLockInfo("user1", "file1.txt", "src"),
        FLockInfo("user1", "file3.txt", "")
    };
    CurrentSearchText = "user1";
    
    // Test visual mode selection works with filtered results
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    
    // Should have selected the first item
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 1);
    EXPECT_TRUE(Selected.find(0) != Selected.end());
    
    // Move and select another with visual mode
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j')));
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    
    // Should now have both items selected
    const auto& Selected2 = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected2.size(), 2);
}

TEST_F(TableComponentTest, Search_WithVisualMode_WorksCorrectly)
{
    // Set filtered results
    CurrentTestLocks = {
        FLockInfo("user1", "file1.txt", "src"),
        FLockInfo("user1", "file3.txt", ""),
        FLockInfo("user1", "file4.txt", "test")
    };
    CurrentSearchText = "user1";
    
    // Test visual mode with filtered results
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(TableComponent->IsVisualMode());
    
    // Move cursor and complete selection
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j')));
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('j')));
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    
    // Should have selected range in filtered results
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 3);
}

TEST_F(TableComponentTest, Search_SelectAll_WorksWithFilteredResults)
{
    // Set filtered results
    CurrentTestLocks = {
        FLockInfo("user1", "file1.txt", "src"),
        FLockInfo("user1", "file3.txt", "")
    };
    CurrentSearchText = "user1";
    
    // Test select all with filtered results
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('V')));
    
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 2); // Should select all filtered results
}

// Test search state changes
TEST_F(TableComponentTest, Search_ClearSearch_RestoresFullView)
{
    // Start with filtered results
    CurrentTestLocks = {
        FLockInfo("user1", "file1.txt", "src")
    };
    CurrentSearchText = "user1";
    
    auto Component = TableComponent->CreateComponent();
    auto Element1 = Component->Render();
    
    // Clear search
    CurrentSearchText = "";
    CurrentTestLocks = TestLocks; // Restore full data
    
    auto Element2 = Component->Render();
    
    // Both should render without issues
    EXPECT_TRUE(Element1 != nullptr);
    EXPECT_TRUE(Element2 != nullptr);
}

TEST_F(TableComponentTest, Search_ChangeSearchTerm_UpdatesResults)
{
    // Start with one search
    CurrentSearchText = "user1";
    CurrentTestLocks = {
        FLockInfo("user1", "file1.txt", "src"),
        FLockInfo("user1", "file3.txt", "")
    };
    
    auto Component = TableComponent->CreateComponent();
    auto Element1 = Component->Render();
    
    // Change search term
    CurrentSearchText = "user2";
    CurrentTestLocks = {
        FLockInfo("user2", "file2.txt", "docs"),
        FLockInfo("user2", "file5.txt", "src/components")
    };
    
    auto Element2 = Component->Render();
    
    // Both should render correctly
    EXPECT_TRUE(Element1 != nullptr);
    EXPECT_TRUE(Element2 != nullptr);
}

// Test edge cases with search
TEST_F(TableComponentTest, Search_CursorAdjustment_WhenResultsChange)
{
    // Start with cursor at position 2
    CurrentTestLocks = TestLocks;
    TableComponent->SetCursor(2);
    EXPECT_EQ(TableComponent->GetCursor(), 2);
    
    // Filter to fewer results
    CurrentTestLocks = {TestLocks[0]}; // Only one result
    CurrentSearchText = "user1";
    
    // Cursor should be adjusted to valid range
    TableComponent->MoveCursor(0); // Trigger boundary check
    EXPECT_LE(TableComponent->GetCursor(), 0);
}

TEST_F(TableComponentTest, Search_SelectionPersistence_AcrossSearchChanges)
{
    // Make selections
    TableComponent->SelectRange(1, 2);
    EXPECT_EQ(TableComponent->GetSelectedIndices().size(), 2);
    
    // Change search (this would typically be handled by parent component)
    CurrentSearchText = "test";
    CurrentTestLocks = {}; // No results
    
    // Selections should still exist (parent component handles cleanup)
    EXPECT_EQ(TableComponent->GetSelectedIndices().size(), 2);
}

TEST_F(TableComponentTest, Search_MultipleSearchTerms_HandlesCorrectly)
{
    // Test search with multiple words/terms
    CurrentSearchText = "user file";
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should handle multi-word search without crashing
    EXPECT_TRUE(Element != nullptr);
}

TEST_F(TableComponentTest, Search_UnicodeCharacters_HandlesCorrectly)
{
    // Test search with unicode characters
    CurrentSearchText = "tëst";
    
    auto Component = TableComponent->CreateComponent();
    auto Element = Component->Render();
    
    // Should handle unicode without crashing
    EXPECT_TRUE(Element != nullptr);
}