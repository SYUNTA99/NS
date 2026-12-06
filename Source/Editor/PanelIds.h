#pragma once

namespace NS
{
    namespace Ed
    {
        //! 表示名を変えるパネルは表示名###ID の形式を使い、### 以降の識別子を固定する
        inline constexpr const char* PANEL_SCENE = "Scene";
        inline constexpr const char* PANEL_GAME = "Game";
        // 保存済みのドック配置を保つため、### 以降の識別子は従来の値を使う
        inline constexpr const char* PANEL_ACTOR_LIST = "アクター一覧###Hierarchy";
        inline constexpr const char* PANEL_INSPECTOR = "インスペクター###Inspector";
        inline constexpr const char* PANEL_CONSOLE = "Console";
        inline constexpr const char* PANEL_ASSETS = "Assets";
        inline constexpr const char* PANEL_ACTION_TIMELINE = "動作のタイムライン###ActionTimeline";
    }
}
