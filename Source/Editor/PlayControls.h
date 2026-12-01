#pragma once

#include "NSlib/Core/Types.h"
#include <optional>

//! プレイ制御ツールバーと中央タブの表示状態を決める純関数群

namespace NS
{
    namespace Ed
    {
        enum class CenterTab : uint8
        {
            Scene,
            Game
        };

        struct PlayModeSnapshot
        {
            bool playMode = false;
            bool paused = false;
        };

        struct PlayToolbarState
        {
            bool playActive = false;
            bool pauseDown = false;
            bool pauseEnabled = false;
            bool stepEnabled = false;
        };

        [[nodiscard]] PlayToolbarState MakePlayToolbarState(PlayModeSnapshot snapshot) noexcept;

        //! タブ自動フォーカスの切替検知に使う、前フレームと今フレームのモードの組
        struct ModeTransition
        {
            bool wasPlayMode = false;
            bool playMode = false;
        };

        [[nodiscard]] std::optional<CenterTab> TabFocusOnModeChange(ModeTransition transition) noexcept;

        struct InputOwnerQuery
        {
            bool playMode = false;
            bool uiWantsMouse = false;
            bool uiWantsKeyboard = false;
            bool textInput = false;
            bool itemActive = false;
            bool modalOpen = false;
            bool editSceneLatched = false;
            bool gameLatched = false;
            bool cursorReleased = false;
            bool sceneLatched = false;
            bool sceneLooking = false;
            std::optional<CenterTab> focusedPanel;
        };

        struct InputOwnership
        {
            bool uiMouse = false;
            bool uiKeyboard = false;
            bool leftButtonToGame = false;
            bool editShortcutsBlocked = false;
        };

        [[nodiscard]] InputOwnership ResolveInputOwnership(InputOwnerQuery query) noexcept;

        enum class PlayCursor : uint8
        {
            Captured,
            Released
        };

        struct PauseToggleQuery
        {
            bool paused = false;          // 切り替えた後に止まっているか
            bool gameViewInFront = false;
        };

        [[nodiscard]] PlayCursor CursorAfterPauseToggle(PauseToggleQuery query) noexcept;

        struct RecaptureQuery
        {
            bool playMode = false;
            bool paused = false;
            bool cursorReleased = false;
            bool gameViewClicked = false;
        };

        [[nodiscard]] bool ShouldRecaptureCursor(RecaptureQuery query) noexcept;
    }
}
