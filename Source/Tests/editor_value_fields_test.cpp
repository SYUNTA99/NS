#include "NSlib/CoreObject/Action/ActorActionInfo.h"
#include "Editor/InspectorReflection.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Reflection/Curve.h"
#include "Tests/TestHeadlessImGui.h"

#include <gtest/gtest.h>

#include <imgui.h>

// サブオブジェクトでない値型のフィールドを、Inspector と同じウィジェットで描いて書き換えられる事を縛る

namespace
{
    class HeadlessImGui
    {
    public:
        HeadlessImGui()
        {
            m_context = CreateHeadlessImGui(ImVec2{800.0f, 600.0f});
        }

        ~HeadlessImGui() { ImGui::DestroyContext(m_context); }

        HeadlessImGui(const HeadlessImGui&) = delete;
        HeadlessImGui& operator=(const HeadlessImGui&) = delete;

        NS::Ed::ValueEditResult Frame(NS::ActionCameraInfo& flash, bool focusFirst)
        {
            ImGui::NewFrame();
            ImGui::Begin("値の欄");
            if (focusFirst)
            {
                ImGui::SetKeyboardFocusHere();
            }
            const NS::Ed::ValueEditResult result = NS::Ed::DrawReflectedValue(flash);
            ImGui::End();
            ImGui::EndFrame();
            return result;
        }

    private:
        ImGuiContext* m_context = nullptr;
    };
}

// 項目のフィールドへ打ち込むと、値が書き換わり、編集したフィールドが返る
TEST(EditorValueFields, TypingIntoAnEventFieldWritesTheValue)
{
    HeadlessImGui gui;
    NS::ActionCameraInfo flash;
    flash.trauma = 0.5f;

    // フォーカスの頼みは次のフレームの頭で効き、フィールドが打ち込みの状態になる
    (void)gui.Frame(flash, true);
    (void)gui.Frame(flash, false);
    ImGui::GetIO().AddInputCharactersUTF8("0.25");
    bool changed = false;
    const NS::FieldDesc* changedField = nullptr;
    for (int frame = 0; frame < 3; ++frame)
    {
        const NS::Ed::ValueEditResult result = gui.Frame(flash, false);
        if (result.changed)
        {
            changed = true;
            changedField = result.changedField;
        }
    }
    EXPECT_TRUE(changed);
    EXPECT_FLOAT_EQ(flash.trauma, 0.25f);
    ASSERT_NE(changedField, nullptr);
    EXPECT_STREQ(changedField->name, "トラウマ");
}

// 何も触らないフレームは値を変えず、変えたとも返さない
TEST(EditorValueFields, DrawingAloneLeavesTheValue)
{
    HeadlessImGui gui;
    NS::ActionCameraInfo flash;
    flash.trauma = 0.5f;
    const NS::Ed::ValueEditResult result = gui.Frame(flash, false);
    EXPECT_FALSE(result.changed);
    EXPECT_EQ(result.changedField, nullptr);
    EXPECT_FLOAT_EQ(flash.trauma, 0.5f);
}

TEST(EditorValueFields, CurveGraphCoversFrameCurves)
{
    NS::Curve unit;
    unit.count = 2;
    unit.keys[0] = NS::Curve::Key{0.0f, 0.0f};
    unit.keys[1] = NS::Curve::Key{1.0f, 1.0f};
    float low = -1.0f;
    float high = -1.0f;
    NS::Ed::CurveGraphXRange(unit, low, high);
    EXPECT_FLOAT_EQ(low, 0.0f);
    EXPECT_FLOAT_EQ(high, 1.0f);

    NS::Curve frames;
    frames.count = 3;
    frames.keys[0] = NS::Curve::Key{-3.0f, 1.0f};
    frames.keys[1] = NS::Curve::Key{0.0f, 0.7f};
    frames.keys[2] = NS::Curve::Key{12.0f, 1.0f};
    NS::Ed::CurveGraphXRange(frames, low, high);
    EXPECT_LE(low, -3.0f);
    EXPECT_GE(high, 12.0f);
}
