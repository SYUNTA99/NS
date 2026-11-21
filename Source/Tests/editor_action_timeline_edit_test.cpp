#include "Editor/ActionTimelineEdit.h"
#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/Reflection/ItemVariant.h"

#include <gtest/gtest.h>

// 動作のタイムラインの窓の、画面に依らない決まり (事象の足し引き・帯の範囲) を縛る

namespace
{
    // 0 フレーム目から 12 フレームの止め、13 フレーム目の白
    NS::ActorActionInfo MakeTwoEvents()
    {
        NS::ActorActionInfo action;
        action.name = "Test";
        action.events = {{NS::ActionPadInfo{}, 0, 12}, {NS::ActionScreenShaderInfo{}, 13, 1}};
        return action;
    }
} // namespace

// 事象は再生の位置を始まりにして並びの最後へ足す。動作のフレームは状態に入った歩が 0 なので、負は 0 にする
TEST(EditorActionTimelineEdit, AddsAtThePlayheadAndStartsNoEarlierThanTheEntry)
{
    NS::ActorActionInfo action = MakeTwoEvents();
    const std::size_t screen = NS::Ed::AddActionEvent(action, *NS::MakeItem<NS::ActionEventInfo>("ScreenShader"), 5);
    ASSERT_EQ(screen, 2u);
    EXPECT_EQ(action.events[2].start, 5);
    EXPECT_EQ(action.events[2].length, 1);
    EXPECT_EQ(NS::ItemTypeName(action.events[2].item), "ScreenShader");

    const std::size_t early = NS::Ed::AddActionEvent(action, *NS::MakeItem<NS::ActionEventInfo>("Sound"), -3);
    EXPECT_EQ(action.events[early].start, 0);
}

// 行を消すと後ろの行が詰まる。範囲の外は何もしない
TEST(EditorActionTimelineEdit, RemovesARow)
{
    NS::ActorActionInfo action = MakeTwoEvents();
    EXPECT_FALSE(NS::Ed::RemoveActionEvent(action, 5));
    ASSERT_TRUE(NS::Ed::RemoveActionEvent(action, 0));
    ASSERT_EQ(action.events.size(), 1u);
    EXPECT_EQ(NS::ItemTypeName(action.events[0].item), "ScreenShader");
}

// 帯の範囲は、事象の始まりと終わりを全部含む
TEST(EditorActionTimelineEdit, FrameRangeCoversEvents)
{
    const NS::ActorActionInfo action = MakeTwoEvents();
    const NS::Ed::TimelineFrameRange range = NS::Ed::ActionFrameRange(action);
    EXPECT_EQ(range.first, 0);
    EXPECT_EQ(range.last, 13);
}

// 動作の長さを決めた動作は、事象の並びより長ければ長さの終わりまでを含む
TEST(EditorActionTimelineEdit, FrameRangeCoversTheActionLength)
{
    NS::ActorActionInfo dash;
    dash.name = "AirDash";
    dash.length = 29;
    NS::Ed::TimelineFrameRange range = NS::Ed::ActionFrameRange(dash);
    EXPECT_EQ(range.first, 0);
    EXPECT_EQ(range.last, 28);

    NS::ActorActionInfo shorter = MakeTwoEvents();
    shorter.length = 5;
    range = NS::Ed::ActionFrameRange(shorter);
    EXPECT_EQ(range.first, 0);
    EXPECT_EQ(range.last, 13);
}

TEST(EditorActionTimelineEdit, FrameRangeCoversSensorAndHitStopSpans)
{
    NS::ActorActionInfo action;
    action.sensors = {{.sensor = "Body", .valid = false, .start = 4, .length = 7}};
    EXPECT_EQ(NS::Ed::ActionFrameRange(action).last, 10);

    NS::ActorActionInfo cue;
    cue.kind = NS::ActionKind::Cue;
    cue.hitStopFrames = 6;
    EXPECT_EQ(NS::Ed::ActionFrameRange(cue).last, 5);
}
