#pragma once

#include <imgui.h>

enum class HeadlessImGuiInput
{
    Trickle,
    Instant,
};

//! 画面の無いテスト用の ImGui を作り、フォントの画像まで組む
inline ImGuiContext* CreateHeadlessImGui(const ImVec2& displaySize,
                                         HeadlessImGuiInput input = HeadlessImGuiInput::Trickle)
{
    ImGuiContext* context = ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = displaySize;
    io.DeltaTime = 1.0f / 60.0f;
    if (input == HeadlessImGuiInput::Instant)
    {
        io.ConfigInputTrickleEventQueue = false;
    }
    unsigned char* pixels = nullptr;
    int width = 0;
    int height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    return context;
}
