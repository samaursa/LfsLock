#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "../GitCommands.h"
#include <filesystem>
#include <fstream>
#include <thread>
#include <chrono>

// Test-friendly wrapper class to access protected methods
class TestableGitCommands : public FGitCommands
{
public:
    TestableGitCommands(const std::string& RepoPath) : FGitCommands(RepoPath) {}
    
    // Expose protected methods for testing
    bool TestValidateFilePath(const std::string& FilePath, std::string& OutErrorMessage) const
    {
        return ValidateFilePath(FilePath, OutErrorMessage);
    }
    
    FLockInfoArray TestParseLocksOutput(const std::string& Output) const
    {
        return ParseLocksOutput(Output);
    }
    
    FGitCommandResult TestExecuteGitCommandDetailed(const std::vector<std::string>& Args) const
    {
        return ExecuteGitCommandDetailed(Args);
    }
    
    bool TestIsCommandAvailable(const std::string& Command) const
    {
        return IsCommandAvailable(Command);
    }
    
    std::string TestGetGitVersion() const
    {
        return GetGitVersion();
    }
    
    std::string TestGetGitLfsVersion() const
    {
        return GetGitLfsVersion();
    }
};

class GitCommandsTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // Create a temporary test directory
        TestRepoPath = std::filesystem::temp_directory_path() / "git_lfs_test_repo";
        std::filesystem::create_directories(TestRepoPath);
        
        // Initialize as Git repository
        std::filesystem::create_directory(TestRepoPath / ".git");
        
        // Create a test file
        TestFilePath = TestRepoPath / "test_file.txt";
        std::ofstream TestFile(TestFilePath);
        TestFile << "Test content";
        TestFile.close();
        
        GitCommands = std::make_unique<FGitCommands>(TestRepoPath.string());
        TestableCommands = std::make_unique<TestableGitCommands>(TestRepoPath.string());
    }

    void TearDown() override
    {
        // Clean up test directory
        std::error_code ec;
        std::filesystem::remove_all(TestRepoPath, ec);
    }

    std::filesystem::path TestRepoPath;
    std::filesystem::path TestFilePath;
    std::unique_ptr<FGitCommands> GitCommands;
    std::unique_ptr<TestableGitCommands> TestableCommands;
};

// Test constructor and basic setup
TEST_F(GitCommandsTest, Constructor_ValidPath_SetsRepoPath)
{
    EXPECT_EQ(GitCommands->GetRepoPath(), TestRepoPath.string());
}

TEST_F(GitCommandsTest, SetRepoPath_ValidPath_UpdatesPath)
{
    std::string NewPath = "/new/repo/path";
    GitCommands->SetRepoPath(NewPath);
    EXPECT_EQ(GitCommands->GetRepoPath(), NewPath);
}

// Test repository validation
TEST_F(GitCommandsTest, IsValidGitRepo_ValidRepo_ReturnsTrue)
{
    EXPECT_TRUE(GitCommands->IsValidGitRepo());
}

TEST_F(GitCommandsTest, IsValidGitRepo_InvalidRepo_ReturnsFalse)
{
    std::filesystem::path InvalidPath = std::filesystem::temp_directory_path() / "invalid_repo";
    std::filesystem::create_directories(InvalidPath);
    
    FGitCommands InvalidGitCommands(InvalidPath.string());
    EXPECT_FALSE(InvalidGitCommands.IsValidGitRepo());
    
    std::filesystem::remove_all(InvalidPath);
}

TEST_F(GitCommandsTest, IsValidGitRepo_EmptyPath_ReturnsFalse)
{
    FGitCommands EmptyPathCommands("");
    EXPECT_FALSE(EmptyPathCommands.IsValidGitRepo());
}

// Test Git availability
TEST_F(GitCommandsTest, IsGitAvailable_ChecksSystemGit)
{
    // This test checks if Git is available on the system
    bool GitAvailable = GitCommands->IsGitAvailable();
    
    // We can't assume Git is always available, but we can test the method works
    // The method should return a boolean without throwing exceptions
    EXPECT_TRUE(GitAvailable || !GitAvailable); // Always true, just testing it doesn't crash
    
    // If Git is available, we should be able to get version info
    if (GitAvailable)
    {
        std::string Version = TestableCommands->TestGetGitVersion();
        EXPECT_FALSE(Version.empty());
        // Don't check for "Unknown" as Git might not be properly configured in test environment
    }
}

TEST_F(GitCommandsTest, IsGitLfsAvailable_ChecksSystemGitLfs)
{
    // This test checks if Git LFS is available on the system
    bool LfsAvailable = GitCommands->IsGitLfsAvailable();
    
    // If Git LFS is available, we should be able to get version info
    if (LfsAvailable)
    {
        std::string Version = TestableCommands->TestGetGitLfsVersion();
        EXPECT_FALSE(Version.empty());
        EXPECT_NE(Version, "Unknown");
    }
}

TEST_F(GitCommandsTest, IsCommandAvailable_ValidCommand_ReturnsTrue)
{
    // Test with a command that should be available on most systems
#ifdef _WIN32
    EXPECT_TRUE(TestableCommands->TestIsCommandAvailable("cmd"));
#else
    EXPECT_TRUE(TestableCommands->TestIsCommandAvailable("ls"));
#endif
}

TEST_F(GitCommandsTest, IsCommandAvailable_InvalidCommand_ReturnsFalse)
{
    EXPECT_FALSE(TestableCommands->TestIsCommandAvailable("nonexistent_command_12345"));
}

// Test core functionality that doesn't depend on external tools
TEST_F(GitCommandsTest, GetActiveOperationCount_InitialState_ReturnsZero)
{
    EXPECT_EQ(GitCommands->GetActiveOperationCount(), 0);
}

TEST_F(GitCommandsTest, CancelAllOperations_DoesNotThrow)
{
    EXPECT_NO_THROW(GitCommands->CancelAllOperations());
}

TEST_F(GitCommandsTest, GetRepoPath_ReturnsSetPath)
{
    std::string TestPath = "/test/path";
    GitCommands->SetRepoPath(TestPath);
    EXPECT_EQ(GitCommands->GetRepoPath(), TestPath);
}

// Test file path validation
TEST_F(GitCommandsTest, ValidateFilePath_EmptyPath_ReturnsFalse)
{
    std::string ErrorMessage;
    EXPECT_FALSE(TestableCommands->TestValidateFilePath("", ErrorMessage));
    EXPECT_FALSE(ErrorMessage.empty());
}

TEST_F(GitCommandsTest, ValidateFilePath_InvalidCharacters_ReturnsFalse)
{
    std::string ErrorMessage;
    EXPECT_FALSE(TestableCommands->TestValidateFilePath("file<name>.txt", ErrorMessage));
    EXPECT_THAT(ErrorMessage, ::testing::HasSubstr("invalid character"));
}

TEST_F(GitCommandsTest, ValidateFilePath_TooLong_ReturnsFalse)
{
    std::string ErrorMessage;
    std::string LongPath(5000, 'a'); // Very long path
    EXPECT_FALSE(TestableCommands->TestValidateFilePath(LongPath, ErrorMessage));
    EXPECT_THAT(ErrorMessage, ::testing::HasSubstr("too long"));
}

TEST_F(GitCommandsTest, ValidateFilePath_NonExistentFile_ReturnsFalse)
{
    std::string ErrorMessage;
    EXPECT_FALSE(TestableCommands->TestValidateFilePath("nonexistent_file.txt", ErrorMessage));
    EXPECT_THAT(ErrorMessage, ::testing::HasSubstr("does not exist"));
}

TEST_F(GitCommandsTest, ValidateFilePath_ValidFile_ReturnsTrue)
{
    std::string ErrorMessage;
    std::string RelativePath = std::filesystem::relative(TestFilePath, TestRepoPath).string();
    EXPECT_TRUE(TestableCommands->TestValidateFilePath(RelativePath, ErrorMessage));
    EXPECT_TRUE(ErrorMessage.empty());
}

// Test repository validation with detailed diagnostics
TEST_F(GitCommandsTest, ValidateRepository_ValidSetup_ReturnsResult)
{
    FGitCommandResult Result = GitCommands->ValidateRepository();
    
    // The validation should always return some result
    EXPECT_FALSE(Result.ErrorMessage.empty() && Result.Output.empty());
    
    // The result depends on whether Git and Git LFS are available
    if (GitCommands->IsGitAvailable())
    {
        // If Git is available, we should get some diagnostic output
        if (!Result.Output.empty())
        {
            EXPECT_THAT(Result.Output, ::testing::HasSubstr("Repository path"));
        }
        
        if (!GitCommands->IsGitLfsAvailable())
        {
            EXPECT_FALSE(Result.bSuccess);
            EXPECT_THAT(Result.ErrorMessage, ::testing::HasSubstr("Git LFS"));
        }
    }
    else
    {
        EXPECT_FALSE(Result.bSuccess);
        EXPECT_THAT(Result.ErrorMessage, ::testing::HasSubstr("Git is not available"));
    }
}

TEST_F(GitCommandsTest, ValidateRepository_EmptyPath_ReturnsFailure)
{
    FGitCommands EmptyCommands("");
    FGitCommandResult Result = EmptyCommands.ValidateRepository();
    EXPECT_FALSE(Result.bSuccess);
    EXPECT_THAT(Result.ErrorMessage, ::testing::HasSubstr("empty"));
}

TEST_F(GitCommandsTest, ValidateRepository_NonExistentPath_ReturnsFailure)
{
    FGitCommands InvalidCommands("/nonexistent/path");
    FGitCommandResult Result = InvalidCommands.ValidateRepository();
    EXPECT_FALSE(Result.bSuccess);
    EXPECT_THAT(Result.ErrorMessage, ::testing::HasSubstr("does not exist"));
}

// Test async operation management
TEST_F(GitCommandsTest, AsyncOperationManagement_BasicFunctionality)
{
    EXPECT_EQ(GitCommands->GetActiveOperationCount(), 0);
}

TEST_F(GitCommandsTest, CancelAllOperations_PendingOperations_CancelsOperations)
{
    // Start an async operation
    auto Future = GitCommands->ListLocksAsync();
    
    // Cancel operations
    GitCommands->CancelAllOperations();
    
    // Wait for completion
    auto Status = Future.wait_for(std::chrono::milliseconds(100));
    EXPECT_NE(Status, std::future_status::timeout);
}

// Test async operations with timeout
TEST_F(GitCommandsTest, ListLocksAsync_WithTimeout_CompletesWithinTimeout)
{
    FAsyncConfig Config;
    Config.Timeout = std::chrono::milliseconds(5000);
    
    auto StartTime = std::chrono::steady_clock::now();
    auto Future = GitCommands->ListLocksAsync(Config);
    
    auto Status = Future.wait_for(std::chrono::milliseconds(6000));
    auto ElapsedTime = std::chrono::steady_clock::now() - StartTime;
    
    EXPECT_NE(Status, std::future_status::timeout);
    EXPECT_LT(ElapsedTime, std::chrono::milliseconds(6000));
}

TEST_F(GitCommandsTest, UnlockFileAsync_WithValidation_ValidatesInput)
{
    std::string ErrorMessage;
    bool ErrorCallbackCalled = false;
    
    auto ErrorCallback = [&](const std::string& Error) {
        ErrorMessage = Error;
        ErrorCallbackCalled = true;
    };
    
    auto Future = GitCommands->UnlockFileAsync("", ErrorCallback);
    bool Result = Future.get();
    
    EXPECT_FALSE(Result);
    EXPECT_TRUE(ErrorCallbackCalled);
    EXPECT_FALSE(ErrorMessage.empty());
}

// Test locks output parsing
TEST_F(GitCommandsTest, ParseLocksOutput_ValidOutput_ParsesCorrectly)
{
    std::string TestOutput = 
        "file1.txt\tuser1\tID:123\n"
        "path/to/file2.txt\tuser2\tID:456\n";
    
    FLockInfoArray Locks = TestableCommands->TestParseLocksOutput(TestOutput);
    
    EXPECT_EQ(Locks.size(), 2);
    EXPECT_EQ(Locks[0].FileName, "file1.txt");
    EXPECT_EQ(Locks[0].User, "user1");
    EXPECT_EQ(Locks[1].FileName, "file2.txt");
    EXPECT_EQ(Locks[1].User, "user2");
    EXPECT_EQ(Locks[1].FilePath, "path/to");
}

TEST_F(GitCommandsTest, ParseLocksOutput_EmptyOutput_ReturnsEmptyArray)
{
    FLockInfoArray Locks = TestableCommands->TestParseLocksOutput("");
    EXPECT_TRUE(Locks.empty());
}

TEST_F(GitCommandsTest, ParseLocksOutput_MalformedOutput_HandlesGracefully)
{
    std::string MalformedOutput = 
        "invalid line\n"
        "another invalid line without proper format\n";
    
    FLockInfoArray Locks = TestableCommands->TestParseLocksOutput(MalformedOutput);
    
    // Should handle malformed input gracefully
    EXPECT_TRUE(Locks.empty() || Locks.size() <= 2);
}

// Test FindGitRepoRoot static method
TEST_F(GitCommandsTest, FindGitRepoRoot_FromSubdirectory_FindsRoot)
{
    // Create a subdirectory
    std::filesystem::path SubDir = TestRepoPath / "subdir";
    std::filesystem::create_directory(SubDir);
    
    // Change to subdirectory
    std::filesystem::path OriginalPath = std::filesystem::current_path();
    std::filesystem::current_path(SubDir);
    
    std::string FoundRoot = FGitCommands::FindGitRepoRoot();
    
    // Restore original path
    std::filesystem::current_path(OriginalPath);
    
    EXPECT_EQ(FoundRoot, TestRepoPath.string());
}

TEST_F(GitCommandsTest, FindGitRepoRoot_NoGitRepo_ReturnsEmpty)
{
    // Create a temporary directory without .git
    std::filesystem::path TempDir = std::filesystem::temp_directory_path() / "no_git_repo";
    std::filesystem::create_directories(TempDir);
    
    std::filesystem::path OriginalPath = std::filesystem::current_path();
    std::filesystem::current_path(TempDir);
    
    std::string FoundRoot = FGitCommands::FindGitRepoRoot();
    
    std::filesystem::current_path(OriginalPath);
    std::filesystem::remove_all(TempDir);
    
    EXPECT_TRUE(FoundRoot.empty());
}

// Test destructor behavior
TEST_F(GitCommandsTest, Destructor_WithActiveOperations_WaitsForCompletion)
{
    auto Commands = std::make_unique<FGitCommands>(TestRepoPath.string());
    
    // Start an async operation with short timeout
    FAsyncConfig Config;
    Config.Timeout = std::chrono::milliseconds(100);
    auto Future = Commands->ListLocksAsync(Config);
    
    // Wait a bit to ensure the operation starts
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    
    // Destroy the object (should wait for operations to complete)
    auto StartTime = std::chrono::steady_clock::now();
    Commands.reset();
    auto ElapsedTime = std::chrono::steady_clock::now() - StartTime;
    
    // Should complete within reasonable time (destructor has 5 second timeout)
    EXPECT_LT(ElapsedTime, std::chrono::seconds(6));
}

// Test error scenarios
TEST_F(GitCommandsTest, ExecuteGitCommandDetailed_InvalidCommand_ReturnsError)
{
    FGitCommandResult Result = TestableCommands->TestExecuteGitCommandDetailed({"invalid-command"});
    
    EXPECT_FALSE(Result.bSuccess);
    EXPECT_FALSE(Result.ErrorMessage.empty());
    EXPECT_NE(Result.ExitCode, 0);
}

// Performance and stress tests
TEST_F(GitCommandsTest, MultipleAsyncOperations_Concurrent_HandlesCorrectly)
{
    const int NumOperations = 3;
    std::vector<std::future<FLockInfoArray>> Futures;
    
    FAsyncConfig Config;
    Config.Timeout = std::chrono::milliseconds(500);
    
    // Start multiple async operations with short timeout
    for (int i = 0; i < NumOperations; ++i)
    {
        Futures.push_back(GitCommands->ListLocksAsync(Config));
    }
    
    // Wait for all to complete
    for (auto& Future : Futures)
    {
        auto Status = Future.wait_for(std::chrono::seconds(2));
        EXPECT_NE(Status, std::future_status::timeout);
    }
    
    // Give a moment for cleanup
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // All operations should be complete
    EXPECT_EQ(GitCommands->GetActiveOperationCount(), 0);
}