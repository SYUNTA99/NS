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
        class EditorController;

        class ActionTimelinePanel : public NonCopyable
        {
        public:
            void Render(EditorController& editor) noexcept;

            [[nodiscard]] const std::string& EditingActorFile() const noexcept { return m_actorFile; }
            [[nodiscard]] const ActorActionInfo* EditingAction() const noexcept;

            [[nodiscard]] bool SaveAll() noexcept;
            [[nodiscard]] bool HasUnsavedChanges() const noexcept { return !m_dirty->empty() || !m_propsDirty.empty(); }
            [[nodiscard]] const std::string& Status() const noexcept { return m_status; }

            void SetPreviewEnvironment(ActionPreviewEnvironment environment);
            //! 編集中のシーンの今のコピーから、帯に出しているアクションのプレビューを開き、帯の線のフレームで止める
            [[nodiscard]] bool OpenPreview(EditorController& editor,
                                           std::optional<std::size_t> immediateItem = std::nullopt);
            void ClosePreview() noexcept;
            void PlayPreviewFromStart();
            void PausePreview() noexcept;
            void StepPreviewFrame(bool backwards = false);
            void RewindPreview();
            void Tick(EditorController& editor, float deltaSeconds);
            [[nodiscard]] TimelinePreview* Preview() noexcept;

            [[nodiscard]] PreviewTarget CurrentPreviewTarget() const;

            [[nodiscard]] const std::vector<PreviewProp>& PreviewProps() const noexcept;
            void SetPreviewProps(std::vector<PreviewProp> props);
            void SetPreviewFilter(PreviewItemFilter filter);
            [[nodiscard]] const PreviewItemFilter& PreviewFilter() const noexcept { return m_previewFilter; }

        private:
            void FollowSelection(EditorController& editor);
            void RenderActionButtons(EditorController& editor) noexcept;
            void RenderActionChoice(EditorController& editor) noexcept;
            void RenderFileButtons(EditorController& editor) noexcept;
            void RenderAddItemMenu(EditorController& editor) noexcept;
            void RenderPreviewButtons(EditorController& editor);
            void RenderPreviewEntries();
            void RenderPreviewProps();
            void RenderFilterButtons(const PreviewItemRef& item);
            [[nodiscard]] bool SaveActorFiles();
            [[nodiscard]] bool WritePreviewFiles();
            [[nodiscard]] bool WritePreviewFile(const std::string& directory, const std::string& name);
            void ReadPreviewFile(const std::string& name);
            [[nodiscard]] TimelineFrameRange TargetRange(const std::vector<PreviewEntry>& additional) const noexcept;
            void SeekPreview(bool playingForward = false);
            void RestartPreview(EditorController& editor);
            void FollowBandSeek(EditorController& editor, bool moved);
            void RenderBands(EditorController& editor) noexcept;
            void RenderSelectedRow(EditorController& editor) noexcept;
            void RenderSelectedEvent(ActorActionEvent& event, bool& changed) noexcept;

            void RevertDirtyActions(EditorController& editor);
            void LoadWorking(std::string_view name, std::string_view action);
            void SelectEntryForKind(std::string_view preferred = {}) noexcept;
            void SyncWorking(EditorController& editor);
            void ApplyWorking(EditorController& editor);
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
