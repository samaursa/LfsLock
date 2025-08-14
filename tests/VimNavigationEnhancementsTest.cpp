#include <gtest/gtest.h>
#include "../TableComponent.h"
#include "../LockData.h"
#include <ftxui/component/event.hpp>

using namespace ftxui;

class VimNavigationEnhancementsTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // Create test data
        TestLocks = {
            FLockInfo{"user1", "file1.txt", "path1"},
            FLockInfo{"user2", "file2.txt", "path2"},
            FLockInfo{"user3", "file3.txt", "path3"},
            FLockInfo{"user4", "file4.txt", "path4"},
            FLockInfo{"user5", "file5.txt", "path5"},
            FLockInfo{"user6", "file6.txt", "path6"},
            FLockInfo{"user7", "file7.txt", "path7"},
            FLockInfo{"user8", "file8.txt", "path8"},
            FLockInfo{"user9", "file9.txt", "path9"},
            FLockInfo{"user10", "file10.txt", "path10"}
        };

        // Create table component
        TableComponent = std::make_unique<FTableComponent>(
            [this](int Index) { OnRowToggleCalled = true; LastToggledIndex = Index; },
            [this]() { return TestLocks; },
            [this]() { return SearchText; }
        );
    }

    std::unique_ptr<FTableComponent> TableComponent;
    FLockInfoArray TestLocks;
    std::string SearchText;
    bool OnRowToggleCalled = false;
    int LastToggledIndex = -1;
};

TEST_F(VimNavigationEnhancementsTest, PageUpNavigation_MovesUpByFiveRows)
{
    // Start at row 7
    TableComponent->SetCursor(7);
    EXPECT_EQ(TableComponent->GetCursor(), 7);

    // Create component and simulate PageUp event
    auto Component = TableComponent->CreateComponent();
    Event PageUpEvent = Event::PageUp;
    bool Handled = Component->OnEvent(PageUpEvent);

    EXPECT_TRUE(Handled);
    EXPECT_EQ(TableComponent->GetCursor(), 2); // 7 - 5 = 2
}

TEST_F(VimNavigationEnhancementsTest, PageDownNavigation_MovesDownByFiveRows)
{
    // Start at row 2
    TableComponent->SetCursor(2);
    EXPECT_EQ(TableComponent->GetCursor(), 2);

    // Create component and simulate PageDown event
    auto Component = TableComponent->CreateComponent();
    Event PageDownEvent = Event::PageDown;
    bool Handled = Component->OnEvent(PageDownEvent);

    EXPECT_TRUE(Handled);
    EXPECT_EQ(TableComponent->GetCursor(), 7); // 2 + 5 = 7
}

TEST_F(VimNavigationEnhancementsTest, PageUpAtTop_ClampsToZero)
{
    // Start at row 2
    TableComponent->SetCursor(2);
    EXPECT_EQ(TableComponent->GetCursor(), 2);

    // Create component and simulate PageUp event
    auto Component = TableComponent->CreateComponent();
    Event PageUpEvent = Event::PageUp;
    bool Handled = Component->OnEvent(PageUpEvent);

    EXPECT_TRUE(Handled);
    EXPECT_EQ(TableComponent->GetCursor(), 0); // 2 - 5 = -3, clamped to 0
}

TEST_F(VimNavigationEnhancementsTest, PageDownAtBottom_ClampsToMax)
{
    // Start at row 8 (near the end of 10 items)
    TableComponent->SetCursor(8);
    EXPECT_EQ(TableComponent->GetCursor(), 8);

    // Create component and simulate PageDown event
    auto Component = TableComponent->CreateComponent();
    Event PageDownEvent = Event::PageDown;
    bool Handled = Component->OnEvent(PageDownEvent);

    EXPECT_TRUE(Handled);
    EXPECT_EQ(TableComponent->GetCursor(), 9); // 8 + 5 = 13, clamped to 9 (max index)
}

TEST_F(VimNavigationEnhancementsTest, VimPageNavigation_BKey_MovesUpByTenRows)
{
    // Start at row 9 (last row)
    TableComponent->SetCursor(9);
    EXPECT_EQ(TableComponent->GetCursor(), 9);

    // Create component and simulate 'b' key (page up in vim)
    auto Component = TableComponent->CreateComponent();
    Event BKeyEvent = Event::Character('b');
    bool Handled = Component->OnEvent(BKeyEvent);

    EXPECT_TRUE(Handled);
    EXPECT_EQ(TableComponent->GetCursor(), 0); // 9 - 10 = -1, clamped to 0
}

TEST_F(VimNavigationEnhancementsTest, VimPageNavigation_FKey_MovesDownByTenRows)
{
    // Start at row 0
    TableComponent->SetCursor(0);
    EXPECT_EQ(TableComponent->GetCursor(), 0);

    // Create component and simulate 'f' key (page down in vim)
    auto Component = TableComponent->CreateComponent();
    Event FKeyEvent = Event::Character('f');
    bool Handled = Component->OnEvent(FKeyEvent);

    EXPECT_TRUE(Handled);
    EXPECT_EQ(TableComponent->GetCursor(), 9); // 0 + 10 = 10, clamped to 9 (max index)
}

TEST_F(VimNavigationEnhancementsTest, NavigationResetsGSequence)
{
    // Start at position 7
    TableComponent->SetCursor(7);
    
    // Start waiting for second 'g'
    auto Component = TableComponent->CreateComponent();
    Event FirstG = Event::Character('g');
    Component->OnEvent(FirstG);

    // Now use PageUp - this should reset the g sequence and move cursor
    Event PageUpEvent = Event::PageUp;
    bool Handled = Component->OnEvent(PageUpEvent);
    EXPECT_TRUE(Handled);
    EXPECT_EQ(TableComponent->GetCursor(), 2); // 7 - 5 = 2

    // Now press 'g' again - it should start a new sequence, not complete the old one
    Event SecondG = Event::Character('g');
    bool SecondGHandled = Component->OnEvent(SecondG);
    EXPECT_TRUE(SecondGHandled);

    // The cursor should still be at 2 (not moved to 0 which would happen if gg was completed)
    EXPECT_EQ(TableComponent->GetCursor(), 2);
}

TEST_F(VimNavigationEnhancementsTest, MixedNavigationMethods_WorkTogether)
{
    // Test combining different navigation methods
    auto Component = TableComponent->CreateComponent();
    
    // Start at 0, move down with 'j'
    TableComponent->SetCursor(0);
    Event JKey = Event::Character('j');
    Component->OnEvent(JKey);
    EXPECT_EQ(TableComponent->GetCursor(), 1);

    // Use PageDown to jump ahead
    Event PageDownEvent = Event::PageDown;
    Component->OnEvent(PageDownEvent);
    EXPECT_EQ(TableComponent->GetCursor(), 6); // 1 + 5 = 6

    // Use 'k' to move back up one
    Event KKey = Event::Character('k');
    Component->OnEvent(KKey);
    EXPECT_EQ(TableComponent->GetCursor(), 5);

    // Use 'G' to go to the end
    Event GKey = Event::Character('G');
    Component->OnEvent(GKey);
    EXPECT_EQ(TableComponent->GetCursor(), 9);

    // Use 'b' to page up
    Event BKey = Event::Character('b');
    Component->OnEvent(BKey);
    EXPECT_EQ(TableComponent->GetCursor(), 0); // 9 - 10 = -1, clamped to 0
}

TEST_F(VimNavigationEnhancementsTest, NavigationWithEmptyTable_HandlesGracefully)
{
    // Create empty test data
    FLockInfoArray EmptyLocks;
    
    auto EmptyTableComponent = std::make_unique<FTableComponent>(
        [this](int Index) { OnRowToggleCalled = true; LastToggledIndex = Index; },
        [&EmptyLocks]() { return EmptyLocks; },
        [this]() { return SearchText; }
    );

    auto Component = EmptyTableComponent->CreateComponent();

    // Test all navigation methods with empty table
    Event PageUpEvent = Event::PageUp;
    Event PageDownEvent = Event::PageDown;
    Event BKey = Event::Character('b');
    Event FKey = Event::Character('f');

    // None of these should crash (they return false for empty table, which is correct)
    Component->OnEvent(PageUpEvent);
    Component->OnEvent(PageDownEvent);
    Component->OnEvent(BKey);
    Component->OnEvent(FKey);

    // Cursor should remain at 0
    EXPECT_EQ(EmptyTableComponent->GetCursor(), 0);
}

TEST_F(VimNavigationEnhancementsTest, NavigationWithSingleItem_HandlesGracefully)
{
    // Create single item test data
    FLockInfoArray SingleLock = {
        FLockInfo{"user1", "file1.txt", "path1"}
    };
    
    auto SingleTableComponent = std::make_unique<FTableComponent>(
        [this](int Index) { OnRowToggleCalled = true; LastToggledIndex = Index; },
        [&SingleLock]() { return SingleLock; },
        [this]() { return SearchText; }
    );

    auto Component = SingleTableComponent->CreateComponent();

    // Test all navigation methods with single item
    Event PageUpEvent = Event::PageUp;
    Event PageDownEvent = Event::PageDown;
    Event BKey = Event::Character('b');
    Event FKey = Event::Character('f');

    // All should be handled but cursor should stay at 0
    EXPECT_TRUE(Component->OnEvent(PageUpEvent));
    EXPECT_EQ(SingleTableComponent->GetCursor(), 0);

    EXPECT_TRUE(Component->OnEvent(PageDownEvent));
    EXPECT_EQ(SingleTableComponent->GetCursor(), 0);

    EXPECT_TRUE(Component->OnEvent(BKey));
    EXPECT_EQ(SingleTableComponent->GetCursor(), 0);

    EXPECT_TRUE(Component->OnEvent(FKey));
    EXPECT_EQ(SingleTableComponent->GetCursor(), 0);
}