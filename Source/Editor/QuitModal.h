#pragma once

#include "NSlib/Core/NonCopyable.h"

namespace NS
{
    namespace Ed
    {
        class EditorController;

        class EditorMode;
        class ActionTimelinePanel;

        [[nodiscard]] bool HasUnsavedWork(const EditorController& editor, const ActionTimelinePanel& timeline) noexcept;

        [[nodiscard]] bool SaveAllForQuit(EditorController& editor, ActionTimelinePanel& timeline) noexcept;

        class QuitModal : public NonCopyable
        {
        public:
            bool RequestQuit(bool hasUnsavedWork) noexcept;

            void Render(EditorController& editor, ActionTimelinePanel& timeline) noexcept;

        private:
            bool m_open = false;
            bool m_confirmed = false;
            bool m_saveFailed = false; // 直前の保存が失敗したか
        };
    }
}
