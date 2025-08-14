#include <gtest/gtest.h>
#include "../GitCommands.h"
#include <filesystem>

class ForceUnlockSuccessDetectionTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // Create a temporary directory for testing
        TestRepoPath = std::filesystem::temp_directory_path() / "test_git_repo";
        std::filesystem::create_directories(TestRepoPath);
        
        GitCommands = std::make_unique<FGitCommands>(TestRepoPath.string());
    }

    void TearDown() override
    {
        // Clean up test directory
        if (std::filesystem::exists(TestRepoPath))
        {
            std::filesystem::remove_all(TestRepoPath);
        }
    }

    std::filesystem::path TestRepoPath;
    std::unique_ptr<FGitCommands> GitCommands;
};

TEST_F(ForceUnlockSuccessDetectionTest, DetectSuccessWithUnlockedMessage)
{
    // Create a mock command result that failed with exit code but has success message
    FGitCommandResult MockResult;
    MockResult.bSuccess = false;  // Initially marked as failed
    MockResult.ErrorMessage = "";
    MockResult.Output = "Warning: file was unlocked successfully";
    MockResult.ExitCode = 1;

    // Test the success detection logic by calling the method directly
    // Since the methods are now public, we can test them
    std::string DetailedError = GitCommands->CreateDetailedErrorMessage("test", "test.txt", MockResult);
    
    // The detailed error should be created since bSuccess is false
    EXPECT_FALSE(DetailedError.empty());
    EXPECT_TRUE(DetailedError.find("Failed to test file") != std::string::npos);
}

TEST_F(ForceUnlockSuccessDetectionTest, DetectSuccessWithRemovedMessage)
{
    // Test with "removed" message
    FGitCommandResult MockResult;
    MockResult.bSuccess = false;
    MockResult.Output = "Lock removed for file.txt";
    MockResult.ExitCode = 1;

    std::string DetailedError = GitCommands->CreateDetailedErrorMessage("test", "test.txt", MockResult);
    EXPECT_FALSE(DetailedError.empty());
}

TEST_F(ForceUnlockSuccessDetectionTest, DetectSuccessWithWarningOnly)
{
    // Test with warning but no error
    FGitCommandResult MockResult;
    MockResult.bSuccess = false;
    MockResult.Output = "Warning: lock may be stale but operation completed";
    MockResult.ExitCode = 1;

    std::string DetailedError = GitCommands->CreateDetailedErrorMessage("test", "test.txt", MockResult);
    EXPECT_FALSE(DetailedError.empty());
}

TEST_F(ForceUnlockSuccessDetectionTest, NoFalsePositiveWithError)
{
    // Test that we don't detect success when there's an actual error
    FGitCommandResult MockResult;
    MockResult.bSuccess = false;
    MockResult.Output = "Error: permission denied, could not unlock file";
    MockResult.ExitCode = 1;

    std::string DetailedError = GitCommands->CreateDetailedErrorMessage("test", "test.txt", MockResult);
    EXPECT_FALSE(DetailedError.empty());
    EXPECT_TRUE(DetailedError.find("Failed to test file") != std::string::npos);
}

TEST_F(ForceUnlockSuccessDetectionTest, AnalyzeUnlockErrorHandlesUnknownError)
{
    // Test that unknown errors are handled gracefully
    FGitCommandResult MockResult;
    MockResult.ErrorMessage = "some completely unknown error message";
    MockResult.Output = "";

    std::string Guidance = GitCommands->AnalyzeUnlockError(MockResult, "test.txt", true);
    
    EXPECT_TRUE(Guidance.find("unrecognized error") != std::string::npos);
    EXPECT_TRUE(Guidance.find("some completely unknown error message") != std::string::npos);
}

TEST_F(ForceUnlockSuccessDetectionTest, HandleGitLfsForceUnlockResult_DetectsSuccess)
{
    // Test the actual success detection method
    FGitCommandResult MockResult;
    MockResult.bSuccess = false;  // Initially marked as failed
    MockResult.Output = "Warning: file was unlocked successfully";
    MockResult.ExitCode = 1;

    // Call the helper method
    GitCommands->HandleGitLfsForceUnlockResult(MockResult);
    
    // Should now be marked as successful
    EXPECT_TRUE(MockResult.bSuccess);
}

TEST_F(ForceUnlockSuccessDetectionTest, HandleGitLfsForceUnlockResult_DoesNotOverrideRealErrors)
{
    // Test that real errors are not overridden
    FGitCommandResult MockResult;
    MockResult.bSuccess = false;
    MockResult.Output = "Error: permission denied, authentication failed";
    MockResult.ExitCode = 1;

    // Call the helper method
    GitCommands->HandleGitLfsForceUnlockResult(MockResult);
    
    // Should remain as failed
    EXPECT_FALSE(MockResult.bSuccess);
}

TEST_F(ForceUnlockSuccessDetectionTest, HandleGitLfsForceUnlockResult_DoesNotChangeAlreadySuccessful)
{
    // Test that already successful results are not changed
    FGitCommandResult MockResult;
    MockResult.bSuccess = true;
    MockResult.Output = "File unlocked successfully";
    MockResult.ExitCode = 0;

    // Call the helper method
    GitCommands->HandleGitLfsForceUnlockResult(MockResult);
    
    // Should remain successful
    EXPECT_TRUE(MockResult.bSuccess);
}