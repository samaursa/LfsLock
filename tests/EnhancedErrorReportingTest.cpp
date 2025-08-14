#include <gtest/gtest.h>
#include "../GitCommands.h"
#include <filesystem>

class EnhancedErrorReportingTest : public ::testing::Test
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

TEST_F(EnhancedErrorReportingTest, CreateDetailedErrorMessage_IncludesAllRelevantInfo)
{
    // Create a mock command result with error information
    FGitCommandResult MockResult;
    MockResult.bSuccess = false;
    MockResult.ErrorMessage = "permission denied";
    MockResult.Output = "Error: You don't have permission to unlock this file";
    MockResult.ExitCode = 1;
    MockResult.ExecutionTime = std::chrono::milliseconds(1500);

    std::string FilePath = "test/file.txt";
    std::string DetailedError = GitCommands->CreateDetailedErrorMessage("unlock", FilePath, MockResult);

    // Verify that the detailed error message contains expected information
    EXPECT_TRUE(DetailedError.find("Failed to unlock file 'test/file.txt'") != std::string::npos);
    EXPECT_TRUE(DetailedError.find("Exit code: 1") != std::string::npos);
    EXPECT_TRUE(DetailedError.find("Took 1500ms") != std::string::npos);
    EXPECT_TRUE(DetailedError.find("Error details: permission denied") != std::string::npos);
    EXPECT_TRUE(DetailedError.find("Command output: Error: You don't have permission") != std::string::npos);
    EXPECT_TRUE(DetailedError.find("Repository: " + TestRepoPath.string()) != std::string::npos);
}

TEST_F(EnhancedErrorReportingTest, AnalyzeUnlockError_PermissionDenied_RegularUnlock)
{
    FGitCommandResult MockResult;
    MockResult.ErrorMessage = "permission denied";
    MockResult.Output = "";

    std::string Guidance = GitCommands->AnalyzeUnlockError(MockResult, "test.txt", false);

    EXPECT_TRUE(Guidance.find("Permission denied") != std::string::npos);
    EXPECT_TRUE(Guidance.find("locked by another user") != std::string::npos);
    EXPECT_TRUE(Guidance.find("force unlock (U)") != std::string::npos);
}

TEST_F(EnhancedErrorReportingTest, AnalyzeUnlockError_PermissionDenied_ForceUnlock)
{
    FGitCommandResult MockResult;
    MockResult.ErrorMessage = "permission denied";
    MockResult.Output = "";

    std::string Guidance = GitCommands->AnalyzeUnlockError(MockResult, "test.txt", true);

    EXPECT_TRUE(Guidance.find("Permission denied even with force unlock") != std::string::npos);
    EXPECT_TRUE(Guidance.find("Insufficient repository permissions") != std::string::npos);
    EXPECT_TRUE(Guidance.find("Check your Git credentials") != std::string::npos);
}

TEST_F(EnhancedErrorReportingTest, AnalyzeUnlockError_NotLocked)
{
    FGitCommandResult MockResult;
    MockResult.ErrorMessage = "not locked";
    MockResult.Output = "";

    std::string Guidance = GitCommands->AnalyzeUnlockError(MockResult, "test.txt", false);

    EXPECT_TRUE(Guidance.find("not currently locked") != std::string::npos);
    EXPECT_TRUE(Guidance.find("Refresh the lock list (r)") != std::string::npos);
}

TEST_F(EnhancedErrorReportingTest, AnalyzeUnlockError_Timeout)
{
    FGitCommandResult MockResult;
    MockResult.ErrorMessage = "operation timed out";
    MockResult.Output = "";

    std::string Guidance = GitCommands->AnalyzeUnlockError(MockResult, "test.txt", false);

    EXPECT_TRUE(Guidance.find("Operation timed out") != std::string::npos);
    EXPECT_TRUE(Guidance.find("Slow network connection") != std::string::npos);
    EXPECT_TRUE(Guidance.find("Check network connection") != std::string::npos);
}

TEST_F(EnhancedErrorReportingTest, AnalyzeUnlockError_NetworkError)
{
    FGitCommandResult MockResult;
    MockResult.ErrorMessage = "network connection failed";
    MockResult.Output = "";

    std::string Guidance = GitCommands->AnalyzeUnlockError(MockResult, "test.txt", false);

    EXPECT_TRUE(Guidance.find("Network connectivity issue") != std::string::npos);
    EXPECT_TRUE(Guidance.find("No internet connection") != std::string::npos);
    EXPECT_TRUE(Guidance.find("Git LFS server unavailable") != std::string::npos);
}

TEST_F(EnhancedErrorReportingTest, AnalyzeUnlockError_AuthenticationFailed)
{
    FGitCommandResult MockResult;
    MockResult.ErrorMessage = "authentication failed";
    MockResult.Output = "";

    std::string Guidance = GitCommands->AnalyzeUnlockError(MockResult, "test.txt", false);

    EXPECT_TRUE(Guidance.find("Authentication failed") != std::string::npos);
    EXPECT_TRUE(Guidance.find("Expired or invalid Git credentials") != std::string::npos);
    EXPECT_TRUE(Guidance.find("Update your Git credentials") != std::string::npos);
}

TEST_F(EnhancedErrorReportingTest, AnalyzeUnlockError_UnknownError)
{
    FGitCommandResult MockResult;
    MockResult.ErrorMessage = "some unknown error occurred";
    MockResult.Output = "";

    std::string Guidance = GitCommands->AnalyzeUnlockError(MockResult, "test.txt", false);

    EXPECT_TRUE(Guidance.find("unrecognized error") != std::string::npos);
    EXPECT_TRUE(Guidance.find("Error details: some unknown error occurred") != std::string::npos);
    EXPECT_TRUE(Guidance.find("verify network connection") != std::string::npos);
}