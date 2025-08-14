cmake_minimum_required(VERSION 3.20)
project(GitLFSManager CXX)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Include FetchContent module
include(FetchContent)

# Fetch FTXUI
FetchContent_Declare(ftxui
  GIT_REPOSITORY https://github.com/ArthurSonzogni/ftxui
  GIT_TAG v5.0.0
)

FetchContent_GetProperties(ftxui)
if(NOT ftxui_POPULATED)
  FetchContent_Populate(ftxui)
  add_subdirectory(${ftxui_SOURCE_DIR} ${ftxui_BINARY_DIR} EXCLUDE_FROM_ALL)
endif()

# Source files
set(SOURCES
    main.cpp
    GitLFSManager.cpp
    GitCommands.cpp
    TableComponent.cpp
    HeaderComponent.cpp
    FooterComponent.cpp
    LoggingSystem.cpp
)

# Header files
set(HEADERS
    GitLFSManager.h
    GitCommands.h
    LockData.h
    TableComponent.h
    HeaderComponent.h
    FooterComponent.h
    LoggingSystem.h
)

# Create executable
add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})

# Link FTXUI libraries
target_link_libraries(${PROJECT_NAME}
    PRIVATE
    ftxui::screen
    ftxui::dom
    ftxui::component
)

# Set compiler flags
if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Enable debug symbols in debug builds
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    if(MSVC)
        target_compile_options(${PROJECT_NAME} PRIVATE /Zi)
    else()
        target_compile_options(${PROJECT_NAME} PRIVATE -g)
    endif()
endif()

# Testing configuration
option(BUILD_TESTS "Build unit tests" ON)

if(BUILD_TESTS)
    # Fetch GoogleTest
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG release-1.12.1
    )
    
    # For Windows: Prevent overriding the parent project's compiler/linker settings
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
    
    # Enable testing
    enable_testing()
    
    # Test source files (excluding main.cpp)
    set(TEST_SOURCES
        GitCommands.cpp
        TableComponent.cpp
        GitLFSManager.cpp
        HeaderComponent.cpp
        FooterComponent.cpp
        LoggingSystem.cpp
        # Add other source files as needed, but exclude main.cpp
    )
    
    # Test executable
    add_executable(GitLFSManagerTests
        tests/GitCommandsTest.cpp
        tests/TableComponentTest.cpp
        tests/UnlockOperationsTest.cpp
        tests/GlobalShortcutsTest.cpp
        tests/VimNavigationEnhancementsTest.cpp
        tests/CursorBasedUnlockTest.cpp
        tests/LoggingSystemTest.cpp
        tests/EnhancedErrorReportingTest.cpp
        tests/ForceUnlockSuccessDetectionTest.cpp
        ${TEST_SOURCES}
    )
    
    # Link test libraries
    target_link_libraries(GitLFSManagerTests
        PRIVATE
        gtest_main
        gmock_main
        ftxui::screen
        ftxui::dom
        ftxui::component
    )
    
    # Add test to CTest
    include(GoogleTest)
    gtest_discover_tests(GitLFSManagerTests)
    
    # Set compiler flags for tests
    if(MSVC)
        target_compile_options(GitLFSManagerTests PRIVATE /W4)
    else()
        target_compile_options(GitLFSManagerTests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

# Installation
install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION bin
)
