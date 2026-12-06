#pragma once

// Dear ImGui の設定。premake5.lua の IMGUI_USER_CONFIG がこのファイルを指し、imgui.h が imconfig.h の前に読む
// imconfig.h は書き換えず、ImGui を更新する時は上書きする

// ImGui のアサートを NS_ASSERT に通し、ログへ書き出してからデバッガで止める
#include "NSlib/Core/Assert.h"
#define IM_ASSERT(_EXPR) NS_ASSERT(UI, (_EXPR), "{}", #_EXPR)
