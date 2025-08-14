# Design Document

## Overview

The Git LFS Lock Manager is a console-based application built using C++ and the FTXUI library for terminal user interface rendering. The application follows a component-based architecture with clear separation of concerns between UI components, Git command execution, and data management. The design emphasizes vim-style keyboard navigation, real-time updates, and efficient async operations for Git LFS commands.

## Architecture

### High-Level Architecture

```mermaid
graph TB
    A[Main Application] --> B[GitLFSManager]
    B --> C[UI Components]
    B --> D[GitCommands]
    B --> E[Data Models]
    
    C --> F[HeaderComponent]
    C --> G[SidebarComponent] 
    C --> H[TableComponent]
    C --> I[FooterComponent]
    
    D --> J[Async Operations]
    D --> K[Command Execution]
    
    E --> L[LockInfo]
    E --> M[User Data]
```

### Component Responsibilities

- **GitLFSManager**: Main orchestrator managing UI state, async operations, and component coordination
- **UI Components**: Specialized components for different UI sections with focused responsibilities
- **GitCommands**: Abstraction layer for all Git LFS operations with async support
- **Data Models**: Structured data representation for locks and user information

## Components and Interfaces

### Core Components

#### GitLFSManager
The central application controller that:
- Manages application lifecycle and main event loop
- Coordinates between UI components and Git operations
- Handles async operation management and state updates
- Provides global keyboard shortcuts and event handling

**Key Methods:**
```cpp
class FGitLFSManager {
    Component CreateComponent();
    void Run();
    void OnRefresh();
    void OnUnlockSelected();
    void OnForceUnlockSelected();
    void RefreshLocks();
    void UnlockFiles(bool bForce);
    void CheckAsyncOperations();
    FLockInfoArray GetFilteredLocks();
};
```

#### TableComponent
Handles the main data display and vim-style navigation:
- Renders lock data in a structured table format
- Implements cursor navigation (j/k, gg/G)
- Manages selection states (single, visual, range)
- Provides user-specific color coding
- Handles table-specific keyboard events

**Key Methods:**
```cpp
class FTableComponent {
    Component CreateComponent();
    void MoveCursor(int Delta);
    void SetCursor(int Index);
    void ToggleSelection();
    void SelectRange(int Start, int End);
    void SelectAll();
    void SetVisualMode(bool bEnabled);
    Color GetUserColor(const std::string& User);
};
```

#### SidebarComponent
Provides search functionality and action controls:
- Search input field with real-time filtering
- User filter checkboxes with color indicators
- Action buttons for unlock operations
- Status display for current operations

**Key Methods:**
```cpp
class FSidebarComponent {
    Component CreateComponent();
    void UpdateUsers(const FLockInfoArray& Locks);
    std::set<std::string> GetSelectedUsers();
    void SetButtonsEnabled(bool bEnabled);
};
```

#### GitCommands
Abstracts Git LFS command execution:
- Synchronous and asynchronous command execution
- Error handling and output parsing
- Repository validation and path management
- Command result caching and optimization

**Key Methods:**
```cpp
class FGitCommands {
    FLockInfoArray ListLocks();
    bool UnlockFile(const std::string& FilePath, std::string& OutErrorMessage);
    bool ForceUnlockFile(const std::string& FilePath, std::string& OutErrorMessage);
    std::future<FLockInfoArray> ListLocksAsync();
    std::future<bool> UnlockFileAsync(const std::string& FilePath);
    std::future<bool> ForceUnlockFileAsync(const std::string& FilePath);
    bool IsValidGitRepo();
};
```

### Data Models

#### LockInfo Structure
```cpp
struct FLockInfo {
    std::string User;        // Lock owner username
    std::string FileName;    // Base filename
    std::string FilePath;    // Directory path
    
    std::string GetFullPath() const;
    std::string GetDisplayPath() const;
};
```

#### User Information
```cpp
struct FUserInfo {
    std::string Name;        // Username
    int Count;              // Number of locked files
    bool bSelected;         // Filter selection state
    ftxui::Color Color;     // Assigned display color
};
```

## Data Models

### Lock Data Flow

```mermaid
sequenceDiagram
    participant UI as UI Components
    participant Manager as GitLFSManager
    participant Git as GitCommands
    participant LFS as Git LFS
    
    UI->>Manager: Request refresh
    Manager->>Git: ListLocksAsync()
    Git->>LFS: git lfs locks
    LFS-->>Git: Raw output
    Git-->>Manager: FLockInfoArray
    Manager->>UI: Update display
```

### Selection State Management

The application maintains multiple selection states:
- **Cursor Position**: Current row index for navigation
- **Selected Indices**: Set of selected row indices for operations
- **Visual Mode**: Range selection mode with start/end positions
- **Search Filter**: Text-based filtering of displayed rows

### Color Assignment Algorithm

Users are assigned colors using a deterministic algorithm:
1. Maintain a static color palette of 8 distinct colors
2. Use a hash map to store user-to-color assignments
3. Assign colors sequentially from the palette
4. Cycle through colors when palette is exhausted
5. Maintain consistency across UI refreshes

## Error Handling

### Git Command Errors

**Repository Validation:**
- Check for `.git` directory existence
- Validate Git LFS installation and configuration
- Handle repository path resolution errors

**Command Execution Errors:**
- Network connectivity issues for remote operations
- Permission errors for unlock operations
- Invalid file path or lock ID errors
- Git LFS service unavailability

**Error Display Strategy:**
- Immediate error messages in the log section
- Non-blocking error notifications
- Contextual error information with suggested actions
- Graceful degradation for partial failures

### UI Error Handling

**Input Validation:**
- Search text sanitization
- File path validation before operations
- Selection boundary checking

**State Recovery:**
- Maintain previous state on operation failures
- Clear invalid selections after data refresh
- Reset UI state on critical errors

### Async Operation Management

**Future Management:**
- Track all pending async operations
- Handle operation cancellation on application exit
- Prevent duplicate operations on the same resources
- Timeout handling for long-running operations

## Testing Strategy

### Unit Testing Framework

**Component Testing:**
- Mock Git command execution for UI component tests
- Test keyboard event handling in isolation
- Validate data filtering and search functionality
- Test color assignment consistency

**Integration Testing:**
- End-to-end workflow testing with mock Git repositories
- Async operation coordination testing
- Error handling and recovery testing
- Performance testing with large lock datasets

### Test Data Management

**Mock Data Generation:**
- Generate realistic lock data for various scenarios
- Create test cases for edge conditions (empty repos, network failures)
- Simulate different user configurations and lock states

**Test Repository Setup:**
- Automated test repository creation with Git LFS
- Predefined lock scenarios for consistent testing
- Cleanup procedures for test isolation

### Performance Testing

**Scalability Testing:**
- Test with repositories containing hundreds of locked files
- Measure UI responsiveness with large datasets
- Validate memory usage patterns during long-running sessions

**Async Operation Testing:**
- Concurrent operation handling
- Resource contention scenarios
- Network latency simulation

### Accessibility and Usability Testing

**Keyboard Navigation:**
- Comprehensive vim-style shortcut testing
- Tab navigation between UI sections
- Escape key behavior validation

**Visual Feedback:**
- Color contrast validation for user assignments
- Selection state visibility testing
- Loading state indication testing

## Implementation Considerations

### FTXUI Integration

**Component Composition:**
- Use FTXUI's component system for modular UI construction
- Implement custom event handlers for vim-style navigation
- Leverage FTXUI's rendering pipeline for efficient updates

**Layout Management:**
- Responsive layout design for different terminal sizes
- Fixed-width sidebar with flexible table area
- Proper separator and border usage for visual clarity

### Async Programming Patterns

**Future-Based Operations:**
- Use `std::future` for non-blocking Git operations
- Implement proper future lifecycle management
- Handle operation cancellation and cleanup

**State Synchronization:**
- Coordinate UI updates with async operation completion
- Maintain thread-safe access to shared data structures
- Implement proper synchronization for concurrent operations

### Memory Management

**Resource Optimization:**
- Efficient string handling for large file paths
- Bounded log message storage to prevent memory leaks
- Smart pointer usage for component lifecycle management

**Data Structure Efficiency:**
- Use appropriate containers for different access patterns
- Optimize search and filtering operations
- Minimize memory allocations during UI updates