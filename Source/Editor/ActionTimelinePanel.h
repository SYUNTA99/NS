#pragma once

#include "Editor/ActionPreviewRun.h"
#include "Editor/Timeline.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/CoreObject/Action/ActorActionInfo.h"
#include "NSlib/Gfx/D3DRenderTarget.h"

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

            //! 未保存の変更がある .actor と仮の物をすべて保存する。書けた物だけを未保存の記録から外し、
            //! すべて書けた時だけ true を返す
            [[nodiscard]] bool SaveAll() noexcept;
            [[nodiscard]] bool HasUnsavedChanges() const noexcept { return !m_dirty->empty() || !m_propsDirty.empty(); }
            //! 最後の操作の結果としてパネルに出す文
            [[nodiscard]] const std::string& Status() const noexcept { return m_status; }

            //! 下見のシーンの作り方と装置を受け取る。受け取るまで下見は開けない
            void SetPreviewEnvironment(ActionPreviewEnvironment environment);
            //! 編集中のシーンの今の写しから、帯に出しているアクションの下見を開き、帯の線のフレームで止める
            //! 前の下見は閉じる。再生するのは、開いている .actor を元に持つシーンのアクター (選んでいる物が先)
            //! @return 開けた場合 true。プレイ中・作り方を受け取っていない・再生するアクションが無い・
            //!         シーンを作れない時は false で、理由を Status に書く
            [[nodiscard]] bool OpenPreview(EditorController& editor,
                                           std::optional<std::size_t> immediateItem = std::nullopt);
            void ClosePreview() noexcept;
            //! 帯の線を最初のフレームへ戻して再生を始める。開いていなければ何もしない
            void PlayPreviewFromStart();
            void PausePreview() noexcept;
            //! 再生を止めて 1 フレーム進める
            void StepPreviewFrame();
            //! 再生を止めて最初のフレームへ戻す
            void RewindPreview();
            //! 再生中の下見を、経過した秒の分だけ進める。プレイに入った時と、別のレベルを開いた時は下見を閉じる
            //! 帯に出すアクションが開いた時から替わっていれば、替わった物で開き直す
            void Tick(EditorController& editor, float deltaSeconds);
            //! Game ビューへ描く下見。開いていなければ nullptr
            [[nodiscard]] TimelinePreview* Preview() noexcept;

            //! 帯に出している、再生するアクション。選択が無ければ名前が空
            [[nodiscard]] PreviewTarget CurrentPreviewTarget() const;

            //! 開いている .actor の仮の物。保存先は .actor ごとのファイル
            [[nodiscard]] const std::vector<PreviewProp>& PreviewProps() const noexcept;
            //! 開いている .actor の仮の物を置き換える
            //! 下見が開いていれば、閉じずに頭から作り直して今のフレームまで進める
            void SetPreviewProps(std::vector<PreviewProp> props);
            //! 下見の主役のアクターに出す項目の切り替えを置き換える。保存せず、.actor を選び直すと全部を出すへ戻る
            //! 開いている下見の扱いは SetPreviewProps と同じ
            void SetPreviewFilter(PreviewItemFilter filter);
            [[nodiscard]] const PreviewItemFilter& PreviewFilter() const noexcept { return m_previewFilter; }

        private:
            void FollowSelection(EditorController& editor);
            void RenderActionButtons(EditorController& editor) noexcept;
            void RenderActionChoice(EditorController& editor) noexcept;
            void RenderFileButtons(EditorController& editor) noexcept;
            void RenderAddButtons(EditorController& editor) noexcept;
            void RenderPreviewButtons(EditorController& editor);
            void RenderPreviewImage() noexcept;
            void RenderPreviewEntries();
            void RenderPreviewProps();
            // 選んだ行の「これだけ出す」「切る」「全部に戻す」を描き、押されたら切り替えを置き換える
            void RenderFilterButtons(const PreviewItemRef& item);
            [[nodiscard]] bool SaveActorFiles();
            // 未保存の仮の物を書く。書けなかった物は未保存のまま残し、m_status に足す
            [[nodiscard]] bool SaveProps();
            // name の .actor の仮の物を、まだ読んでいなければファイルから読む
            void LoadProps(const std::string& name);
            // 帯に出しているアクションが占めるフレームの範囲
            [[nodiscard]] TimelineFrameRange TargetRange(const std::vector<PreviewEntry>& additional) const noexcept;
            // 帯の線のフレームまで下見を進める。進められなければ下見を閉じる
            void SeekPreview(bool playingForward = false);
            // 下見が開いていれば、今の .actor と編集中のシーンから開き直す
            void RestartPreview(EditorController& editor);
            // 帯を描いた後、目盛りで線を動かしていれば再生を止めて下見をそのフレームへ進める
            void FollowBandSeek(bool moved);
            void RenderBands(EditorController& editor) noexcept;
            void RenderSelectedRow(EditorController& editor) noexcept;
            void RenderSelectedEvent(ActorActionEvent& event, bool& changed) noexcept;
            void RenderSelectedSensor(const SceneActor* selected, ActionSensorEvent& sensor, bool& changed) noexcept;

            //! 未保存の .actor ごとに、動作だけをファイルの中身へ戻す。ファイルが読めない .actor は未保存のまま残す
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

            std::optional<std::size_t> m_selectedRow; // 事象の後ろにセンサーの入り切りを続けた通し行番号
            int m_addType = 0;
            // 帯の線。目盛りで動かし、事象と入り切りを足す始まりにする。下見が開いている間は下見のフレーム
            TimelinePlayback m_playback;
            TimelineRowControls m_rowControls;

            ActionPreviewEnvironment m_previewEnvironment;
            ActionPreviewRun m_previewRun;
            std::unique_ptr<Gfx::D3DRenderTarget> m_previewImage;
            bool m_previewJustStarted = false;
            std::vector<PreviewEntry> m_previewEntries; // 同じ .actor から下見に加える動作・演出。保存しない
            TimelineFrameRange m_previewRange; // 開いている下見で進められる範囲
            PreviewTarget m_previewTarget;     // 下見を開いた時に再生すると決めたアクション
            std::optional<std::size_t> m_previewItem;
            std::string m_previewLevel;        // 下見を開いた時のレベルの名前。変わったら閉じる
            // .actor の名前ごとの仮の物。.actor を選び直しても未保存の分を残す
            std::map<std::string, std::vector<PreviewProp>, std::less<>> m_props;
            std::set<std::string, std::less<>> m_propsDirty;      // 仮の物が未保存の .actor の名前
            std::set<std::string, std::less<>> m_propsUnreadable; // ファイルが壊れていて読めなかった .actor の名前
            PreviewItemFilter m_previewFilter;                    // 下見に出す項目の切り替え。保存しない
        };
    } // namespace Ed
} // namespace NS
