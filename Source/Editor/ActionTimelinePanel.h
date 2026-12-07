#pragma once

#include "Editor/ActionPreviewRun.h"
#include "Editor/Timeline.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/CoreObject/Action/ActorActionInfo.h"

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    namespace Ed
    {
        class EditorCtrl;

        class ActionTimelinePanel : public NonCopyable
        {
        public:
            void Render(EditorCtrl& editor) noexcept;

            [[nodiscard]] const std::string& EditingActorFile() const noexcept { return m_actorFile; }
            [[nodiscard]] const ActorActionInfo* EditingAction() const noexcept;

            [[nodiscard]] bool SaveAll() noexcept;
            [[nodiscard]] bool HasUnsavedChanges() const noexcept { return !m_dirty->empty() || !m_propsDirty.empty(); }
            [[nodiscard]] const std::string& Status() const noexcept { return m_status; }

            void SetPreviewEnvironment(ActionPreviewEnvironment environment);
            //! 編集中のシーンの今のコピーから、帯に出しているアクションのプレビューを開き、帯の線のフレームで止める
            [[nodiscard]] bool OpenPreview(EditorCtrl& editor,
                                           std::optional<std::size_t> immediateItem = std::nullopt);
            void ClosePreview() noexcept;
            void PlayPreviewFromStart();
            void PausePreview() noexcept;
            void StepPreviewFrame(bool backwards = false);
            void RewindPreview();
            void Tick(EditorCtrl& editor, float deltaSeconds);
            [[nodiscard]] TimelinePreview* Preview() noexcept;

            [[nodiscard]] PreviewTarget CurrentPreviewTarget() const;

            [[nodiscard]] const std::vector<PreviewProp>& PreviewProps() const noexcept;
            void SetPreviewProps(std::vector<PreviewProp> props);
            void SetPreviewFilter(PreviewItemFilter filter);
            [[nodiscard]] const PreviewItemFilter& PreviewFilter() const noexcept { return m_previewFilter; }

        private:
            void FollowSelection(EditorCtrl& editor);
            void RenderActionButtons(EditorCtrl& editor) noexcept;
            void RenderActionChoice(EditorCtrl& editor) noexcept;
            void RenderFileButtons(EditorCtrl& editor) noexcept;
            void RenderAddItemMenu(EditorCtrl& editor) noexcept;
            void RenderPreviewButtons(EditorCtrl& editor);
            void RenderPreviewEntries();
            void RenderPreviewProps();
            void RenderFilterButtons(const PreviewItemRef& item);
            [[nodiscard]] bool SaveActorFiles();
            [[nodiscard]] bool WritePreviewFiles();
            [[nodiscard]] bool WritePreviewFile(const std::string& directory, const std::string& name);
            void ReadPreviewFile(const std::string& name);
            [[nodiscard]] TimelineFrameRange TargetRange(const std::vector<PreviewEntry>& additional) const noexcept;
            void SeekPreview(bool playingForward = false);
            void RestartPreview(EditorCtrl& editor);
            void FollowBandSeek(EditorCtrl& editor, bool moved);
            void RenderBands(EditorCtrl& editor) noexcept;
            void RenderSelectedRow(EditorCtrl& editor) noexcept;
            void RenderSelectedEvent(ActorActionEvent& event, bool& changed) noexcept;

            void RevertDirtyActions(EditorCtrl& editor);
            void LoadWorking(std::string_view name, std::string_view action);
            void SelectEntryForKind(std::string_view preferred = {}) noexcept;
            void SyncWorking(EditorCtrl& editor);
            void ApplyWorking(EditorCtrl& editor);
            [[nodiscard]] ActorActionInfo* WorkingAction() noexcept;

            std::string m_actorFile;
            std::vector<ActorActionInfo> m_actions;
            ActionKind m_kind = ActionKind::Action;
            std::size_t m_actionIndex = 0;
            std::shared_ptr<std::set<std::string, std::less<>>> m_dirty =
                std::make_shared<std::set<std::string, std::less<>>>();
            nlohmann::json m_actionSource;
            char m_newName[64] = {};
            std::string m_status;

            std::optional<std::size_t> m_selectedRow;
            TimelinePlayback m_playback;
            TimelineRowControls m_rowControls;

            ActionPreviewEnvironment m_previewEnvironment;
            ActionPreviewRun m_previewRun;
            bool m_previewJustStarted = false;
            std::vector<PreviewEntry> m_previewEntries;
            TimelineFrameRange m_previewRange;
            PreviewTarget m_previewTarget;
            std::optional<std::size_t> m_previewItem;
            std::string m_previewLevel;
            std::map<std::string, PreviewFile, std::less<>> m_previewFiles;
            std::set<std::string, std::less<>> m_propsDirty;
            std::set<std::string, std::less<>> m_propsUnreadable;
            PreviewItemFilter m_previewFilter;
        };
    }
}
