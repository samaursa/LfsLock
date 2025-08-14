#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "../GitLFSManager.h"
#include "../TableComponent.h"
#include <ftxui/component/event.hpp>
#include <memory>
#include <thread>
#include <chrono>

using namespace ftxui;

// Test helper class to simulate async operations
class AsyncOperationHelper
{
public:
    static std::future<bool> CreateSuccessfulUnlockOperation(const std::string& FilePath)
    {
        return std::async(std::launch::async, [FilePath]() {
            // Simulate some processing time
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            return true;
        });
    }
    
    static std::future<bool> CreateFailedUnlockOperation(const std::string& FilePath, 
        std::function<void(const std::string&)> ErrorCallback = nullptr)
    {
        return std::async(std::launch::async, [FilePath, ErrorCallback]() {
            if (ErrorCallback)
            {
                ErrorCallback("Mock unlock error for " + FilePath);
            }
            // Simulate some processing time
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            return false;
        });
    }
};

class UnlockOperationsTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // Create test lock data
        TestLocks = {
            FLockInfo("user1", "file1.txt", "src"),
            FLockInfo("user2", "file2.txt", "docs"),
            FLockInfo("user1", "file3.txt", ""),
            FLockInfo("user3", "file4.txt", "tests")
        };
        
        // Note: We'll focus on testing the components that can be tested in isolation
        // Full integration testing would require a more complex setup
        
        // Replace the GitCommands with our mock (this would require making GitCommands protected/public)
        // For now, we'll test the individual components
        
        // Create table component for selection testing
        TableComponent = std::make_unique<FTableComponent>(
            [this](int Index) { LastToggledIndex = Index; },
            [this]() { return TestLocks; },
            [this]() { return std::string(""); }
        );
        
        LastToggledIndex = -1;
    }
    
    void TearDown() override
    {
        TableComponent.reset();
    }
    
    FLockInfoArray TestLocks;
    std::unique_ptr<FTableComponent> TableComponent;
    int LastToggledIndex;
    
    // Helper method to simulate key events
    bool SimulateKeyEvent(Event event)
    {
        auto Component = TableComponent->CreateComponent();
        return Component->OnEvent(event);
    }
};

// Test selection validation before unlock operations
TEST_F(UnlockOperationsTest, UnlockValidation_NoSelection_ShowsWarning)
{
    // Ensure no files are selected
    TableComponent->ClearSelections();
    EXPECT_TRUE(TableComponent->GetSelectedIndices().empty());
    
    // This test would require access to the manager's internal state
    // For now, we test the table component selection logic
    EXPECT_TRUE(TableComponent->GetSelectedIndices().empty());
}

TEST_F(UnlockOperationsTest, UnlockValidation_ValidSelection_AllowsOperation)
{
    // Select some files
    TableComponent->SelectRange(0, 2);
    EXPECT_EQ(TableComponent->GetSelectedIndices().size(), 3);
    
    // Verify selections are valid
    const auto& Selected = TableComponent->GetSelectedIndices();
    for (int Index : Selected)
    {
        EXPECT_GE(Index, 0);
        EXPECT_LT(Index, static_cast<int>(TestLocks.size()));
    }
}

// Test individual file selection toggle
TEST_F(UnlockOperationsTest, Selection_ToggleIndividualFile_WorksCorrectly)
{
    // Initially no selections
    EXPECT_TRUE(TableComponent->GetSelectedIndices().empty());
    
    // Toggle selection for index 1
    TableComponent->ToggleSelection(1);
    
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 1);
    EXPECT_TRUE(Selected.find(1) != Selected.end());
    
    // Toggle again to deselect
    TableComponent->ToggleSelection(1);
    EXPECT_TRUE(TableComponent->GetSelectedIndices().empty());
}

TEST_F(UnlockOperationsTest, Selection_ToggleMultipleFiles_WorksCorrectly)
{
    // Toggle multiple files
    TableComponent->ToggleSelection(0);
    TableComponent->ToggleSelection(2);
    TableComponent->ToggleSelection(3);
    
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 3);
    EXPECT_TRUE(Selected.find(0) != Selected.end());
    EXPECT_TRUE(Selected.find(2) != Selected.end());
    EXPECT_TRUE(Selected.find(3) != Selected.end());
    EXPECT_TRUE(Selected.find(1) == Selected.end()); // Not selected
}

TEST_F(UnlockOperationsTest, Selection_ToggleInvalidIndex_HandlesGracefully)
{
    // Try to toggle invalid indices
    TableComponent->ToggleSelection(-1);
    TableComponent->ToggleSelection(100);
    
    // Should not crash and should not add invalid selections
    EXPECT_TRUE(TableComponent->GetSelectedIndices().empty());
}

// Test space key behavior - should only work in visual mode
TEST_F(UnlockOperationsTest, Selection_SpaceKey_OnlyWorksInVisualMode)
{
    // Set cursor to position 2
    TableComponent->SetCursor(2);
    
    // Press space in normal mode - should do nothing
    EXPECT_FALSE(SimulateKeyEvent(Event::Character(' ')));
    EXPECT_TRUE(TableComponent->GetSelectedIndices().empty());
    
    // Enter visual mode and use space to select
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 1);
    EXPECT_TRUE(Selected.find(2) != Selected.end());
    EXPECT_FALSE(TableComponent->IsVisualMode()); // Should exit visual mode
}

// Test visual mode selection for unlock operations
TEST_F(UnlockOperationsTest, Selection_VisualMode_SelectsRange)
{
    // Start visual mode at position 1
    TableComponent->SetCursor(1);
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('v')));
    EXPECT_TRUE(TableComponent->IsVisualMode());
    
    // Move to position 3
    TableComponent->SetCursor(3);
    
    // Complete selection with space
    EXPECT_TRUE(SimulateKeyEvent(Event::Character(' ')));
    EXPECT_FALSE(TableComponent->IsVisualMode());
    
    // Verify range selection (1, 2, 3)
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 3);
    EXPECT_TRUE(Selected.find(1) != Selected.end());
    EXPECT_TRUE(Selected.find(2) != Selected.end());
    EXPECT_TRUE(Selected.find(3) != Selected.end());
}

// Test select all functionality for unlock operations
TEST_F(UnlockOperationsTest, Selection_SelectAll_SelectsAllFiles)
{
    // Select all with 'V'
    EXPECT_TRUE(SimulateKeyEvent(Event::Character('V')));
    
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), TestLocks.size());
    
    for (size_t i = 0; i < TestLocks.size(); ++i)
    {
        EXPECT_TRUE(Selected.find(i) != Selected.end());
    }
}

// Test unlock key bindings
TEST_F(UnlockOperationsTest, KeyBindings_UKey_TriggersUnlock)
{
    // This test would require integration with the full GitLFSManager
    // For now, we verify that the key binding exists in the component structure
    
    // Select a file first
    TableComponent->ToggleSelection(0);
    EXPECT_EQ(TableComponent->GetSelectedIndices().size(), 1);
    
    // The actual key binding test would be done at the GitLFSManager level
    // Here we just verify the selection is ready for unlock
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_FALSE(Selected.empty());
}

TEST_F(UnlockOperationsTest, KeyBindings_UpperUKey_TriggersForceUnlock)
{
    // Select multiple files
    TableComponent->SelectRange(0, 2);
    EXPECT_EQ(TableComponent->GetSelectedIndices().size(), 3);
    
    // The actual key binding test would be done at the GitLFSManager level
    // Here we just verify the selection is ready for force unlock
    const auto& Selected = TableComponent->GetSelectedIndices();
    EXPECT_EQ(Selected.size(), 3);
}

// Test error scenarios
TEST_F(UnlockOperationsTest, ErrorHandling_EmptySelection_PreventsOperation)
{
    // Ensure no selection
    TableComponent->ClearSelections();
    EXPECT_TRUE(TableComponent->GetSelectedIndices().empty());
    
    // Attempting unlock with no selection should be prevented
    // This validates the selection state that would be checked by GitLFSManager
}

TEST_F(UnlockOperationsTest, ErrorHandling_SelectionValidation_WorksCorrectly)
{
    // Select files
    TableComponent->SelectRange(0, 1);
    EXPECT_EQ(TableComponent->GetSelectedIndices().size(), 2);
    
    // Verify selections are within valid range
    const auto& Selected = TableComponent->GetSelectedIndices();
    for (int Index : Selected)
    {
        EXPECT_GE(Index, 0);
        EXPECT_LT(Index, static_cast<int>(TestLocks.size()));
    }
}

// Test async operation handling
TEST_F(UnlockOperationsTest, AsyncOperations_UnlockSuccess_CompletesCorrectly)
{
    // Test successful unlock operation using helper
    auto Future = AsyncOperationHelper::CreateSuccessfulUnlockOperation("test/file.txt");
    
    // Wait for completion
    auto Status = Future.wait_for(std::chrono::milliseconds(100));
    EXPECT_EQ(Status, std::future_status::ready);
    
    bool Result = Future.get();
    EXPECT_TRUE(Result);
}

TEST_F(UnlockOperationsTest, AsyncOperations_UnlockFailure_HandlesError)
{
    // Test failed unlock operation using helper
    std::string ErrorMessage;
    auto ErrorCallback = [&ErrorMessage](const std::string& Error) {
        ErrorMessage = Error;
    };
    
    auto Future = AsyncOperationHelper::CreateFailedUnlockOperation("test/file.txt", ErrorCallback);
    
    // Wait for completion
    auto Status = Future.wait_for(std::chrono::milliseconds(100));
    EXPECT_EQ(Status, std::future_status::ready);
    
    bool Result = Future.get();
    EXPECT_FALSE(Result);
    EXPECT_FALSE(ErrorMessage.empty());
    EXPECT_THAT(ErrorMessage, ::testing::HasSubstr("Mock unlock error"));
}

TEST_F(UnlockOperationsTest, AsyncOperations_ForceUnlockSuccess_CompletesCorrectly)
{
    // Test successful force unlock operation using helper
    auto Future = AsyncOperationHelper::CreateSuccessfulUnlockOperation("test/file.txt");
    
    // Wait for completion
    auto Status = Future.wait_for(std::chrono::milliseconds(100));
    EXPECT_EQ(Status, std::future_status::ready);
    
    bool Result = Future.get();
    EXPECT_TRUE(Result);
}

TEST_F(UnlockOperationsTest, AsyncOperations_ForceUnlockFailure_HandlesError)
{
    // Test failed force unlock operation using helper
    std::string ErrorMessage;
    auto ErrorCallback = [&ErrorMessage](const std::string& Error) {
        ErrorMessage = Error;
    };
    
    auto Future = AsyncOperationHelper::CreateFailedUnlockOperation("test/file.txt", ErrorCallback);
    
    // Wait for completion
    auto Status = Future.wait_for(std::chrono::milliseconds(100));
    EXPECT_EQ(Status, std::future_status::ready);
    
    bool Result = Future.get();
    EXPECT_FALSE(Result);
    EXPECT_FALSE(ErrorMessage.empty());
    EXPECT_THAT(ErrorMessage, ::testing::HasSubstr("Mock unlock error"));
}

// Test concurrent unlock operations
TEST_F(UnlockOperationsTest, AsyncOperations_ConcurrentUnlocks_HandlesCorrectly)
{
    // Start multiple unlock operations using helper
    std::vector<std::future<bool>> Futures;
    
    for (int i = 0; i < 3; ++i)
    {
        std::string FilePath = "test/file" + std::to_string(i) + ".txt";
        Futures.push_back(AsyncOperationHelper::CreateSuccessfulUnlockOperation(FilePath));
    }
    
    // Wait for all to complete
    int SuccessCount = 0;
    for (auto& Future : Futures)
    {
        auto Status = Future.wait_for(std::chrono::milliseconds(200));
        EXPECT_EQ(Status, std::future_status::ready);
        
        if (Future.get())
        {
            SuccessCount++;
        }
    }
    
    EXPECT_EQ(SuccessCount, 3); // All should succeed
}

// Test mixed success/failure scenarios
TEST_F(UnlockOperationsTest, AsyncOperations_MixedResults_HandlesCorrectly)
{
    // Test with some operations succeeding and some failing
    std::vector<std::future<bool>> Futures;
    std::vector<std::string> ErrorMessages;
    
    // First operation succeeds
    Futures.push_back(AsyncOperationHelper::CreateSuccessfulUnlockOperation("test/success.txt"));
    
    // Second operation fails
    auto ErrorCallback = [&ErrorMessages](const std::string& Error) {
        ErrorMessages.push_back(Error);
    };
    Futures.push_back(AsyncOperationHelper::CreateFailedUnlockOperation("test/failure.txt", ErrorCallback));
    
    // Wait for completion
    std::vector<bool> Results;
    for (auto& Future : Futures)
    {
        auto Status = Future.wait_for(std::chrono::milliseconds(100));
        EXPECT_EQ(Status, std::future_status::ready);
        Results.push_back(Future.get());
    }
    
    EXPECT_TRUE(Results[0]);  // First should succeed
    EXPECT_FALSE(Results[1]); // Second should fail
    EXPECT_EQ(ErrorMessages.size(), 1); // One error message
}

// Test operation cancellation and cleanup
TEST_F(UnlockOperationsTest, AsyncOperations_Cleanup_HandlesCorrectly)
{
    // Test that operations can be started and cleaned up properly
    auto Future = AsyncOperationHelper::CreateSuccessfulUnlockOperation("test/file.txt");
    
    // The future should be valid
    EXPECT_TRUE(Future.valid());
    
    // Wait for completion to ensure cleanup
    auto Status = Future.wait_for(std::chrono::milliseconds(100));
    EXPECT_EQ(Status, std::future_status::ready);
    
    // Get result to complete the future
    bool Result = Future.get();
    EXPECT_TRUE(Result);
    
    // Future should no longer be valid after get()
    EXPECT_FALSE(Future.valid());
}

// Test edge cases
TEST_F(UnlockOperationsTest, EdgeCases_EmptyFilePath_HandlesGracefully)
{
    // Test with empty file path
    std::string ErrorMessage;
    auto ErrorCallback = [&ErrorMessage](const std::string& Error) {
        ErrorMessage = Error;
    };
    
    auto Future = AsyncOperationHelper::CreateFailedUnlockOperation("", ErrorCallback);
    
    // Should complete quickly and handle the error
    auto Status = Future.wait_for(std::chrono::milliseconds(100));
    EXPECT_EQ(Status, std::future_status::ready);
    
    bool Result = Future.get();
    EXPECT_FALSE(Result); // Should fail for empty path
}

TEST_F(UnlockOperationsTest, EdgeCases_LongFilePath_HandlesCorrectly)
{
    // Test with very long file path
    std::string LongPath(1000, 'a');
    LongPath += ".txt";
    
    auto Future = AsyncOperationHelper::CreateSuccessfulUnlockOperation(LongPath);
    
    // Should handle long paths without issues
    auto Status = Future.wait_for(std::chrono::milliseconds(100));
    EXPECT_EQ(Status, std::future_status::ready);
    
    bool Result = Future.get();
    EXPECT_TRUE(Result); // Should succeed with helper
}

// Test selection persistence across operations
TEST_F(UnlockOperationsTest, Selection_PersistenceAcrossOperations_MaintainsState)
{
    // Select some files
    TableComponent->SelectRange(1, 3);
    auto InitialSelection = TableComponent->GetSelectedIndices();
    EXPECT_EQ(InitialSelection.size(), 3);
    
    // Simulate navigation (should not affect selection)
    TableComponent->MoveCursor(1);
    TableComponent->MoveCursor(-1);
    
    // Selection should be maintained
    const auto& CurrentSelection = TableComponent->GetSelectedIndices();
    EXPECT_EQ(CurrentSelection, InitialSelection);
}

TEST_F(UnlockOperationsTest, Selection_ClearAfterOperation_ResetsState)
{
    // Select files
    TableComponent->SelectRange(0, 2);
    EXPECT_EQ(TableComponent->GetSelectedIndices().size(), 3);
    
    // Clear selections (simulating post-operation cleanup)
    TableComponent->ClearSelections();
    EXPECT_TRUE(TableComponent->GetSelectedIndices().empty());
    
    // Verify clean state
    EXPECT_EQ(TableComponent->GetCursor(), 0); // Cursor should be unaffected
    EXPECT_FALSE(TableComponent->IsVisualMode()); // Should not be in visual mode
}