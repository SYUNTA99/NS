#include "Editor/MaterialParamFields.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "Tests/TestHeadlessImGui.h"

#include <gtest/gtest.h>

#include <imgui.h>

#include <functional>
#include <limits>

// マテリアルのシェーダーの値のフィールドへ打ち込んだ値が、.mat に書く値へどう入るかを縛る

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

        void Frame(const std::function<void()>& draw, bool focusFirst)
        {
            ImGui::NewFrame();
            ImGui::Begin("シェーダーの値");
            if (focusFirst)
            {
                ImGui::SetKeyboardFocusHere();
            }
            draw();
            ImGui::End();
            ImGui::EndFrame();
        }

        // 最初のフィールドに text を打ち込み、打ち込みが値へ効くまでフレームを回す
        void Type(const std::function<void()>& draw, const char* text)
        {
            Frame(draw, true);
            Frame(draw, false);
            ImGui::GetIO().AddInputCharactersUTF8(text);
            for (int frame = 0; frame < 3; ++frame)
            {
                Frame(draw, false);
            }
        }

    private:
        ImGuiContext* m_context = nullptr;
    };
}

// 符号なしのフィールドへ負の数を打つと、大きな数へ回り込まずに下限の 0 で止まる
TEST(EditorMaterialParamFields, NegativeTextInUnsignedFieldStopsAtZero)
{
    HeadlessImGui gui;
    NS::MaterialParamValue value;
    value.numbers = {7.0};
    gui.Type([&] { (void)NS::Ed::DragParamInteger(0, std::numeric_limits<NS::uint32>::max(), value); }, "-5");
    EXPECT_EQ(value.numbers[0], 0.0);
}

// 浮動小数のフィールドで 1 つの成分を打ち直すと、その成分は打った表記のまま入り、触っていない成分は元の値のまま残る
TEST(EditorMaterialParamFields, TypingOneComponentLeavesTheOthers)
{
    HeadlessImGui gui;
    NS::MaterialParamValue value;
    value.numbers = {0.5, 0.1};
    gui.Type([&] { (void)NS::Ed::DragParamFloats(value); }, "0.3");
    EXPECT_EQ(value.numbers[0], 0.3);
    EXPECT_EQ(value.numbers[1], 0.1);
}
