#include "Editor/ActionTimelinePanel.h"

#include "Editor/ActionTimelineEdit.h"
#include "Editor/EditorUi.h"
#include "Editor/InspectorReflection.h"
#include "Editor/MaterialParamFields.h"
#include "Editor/EditorController.h"
#include "Editor/PanelIds.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/ActorList.h"
#include "NSlib/CoreObject/Asset/Shader.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/ItemVariant.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/EntityActor.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <functional>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <imgui.h>

namespace NS
{
    namespace Ed
    {
        namespace
        {
            // プレビューで、アクションの最後のフレームの後ろに足すフレーム数
            constexpr int PREVIEW_TAIL_FRAMES = 60;

            // すべての登録を終えた後、画面で最初に種類を選ぶ時に作る
            const std::vector<ActionEventInfo>& ItemTypes()
            {
                static const std::vector<ActionEventInfo> s_types = [] {
                    std::vector<ActionEventInfo> types;
                    for (const ActionItemKind& kind : ActionItemRegistry::Get().Kinds())
                    {
                        types.push_back(kind.make());
                    }
                    return types;
                }();
                return s_types;
            }

            // プレビューで動作と演出を再生する、actorFile を元に持つアクターの永続 id
            uint32 LeadActorIdOf(EditorController& editor, const std::string& actorFile)
            {
                const SceneActor* selected = editor.SelectedActor();
                if (selected != nullptr && ActorFileToWrite(selected, FieldDestination::ActorFile) == actorFile)
                {
                    return selected->Id();
                }
                for (const SceneActor* actor : editor.Actors())
                {
                    if (ActorFileToWrite(actor, FieldDestination::ActorFile) == actorFile)
                    {
                        return actor->Id();
                    }
                }
                return 0;
            }

            std::string FilterMark(const PreviewItemFilter& filter, const PreviewItemRef& item)
            {
                if (filter.only.has_value() && *filter.only == item)
                {
                    return "[これだけ] ";
                }
                if (!filter.Shows(item))
                {
                    return "[切] ";
                }
                return {};
            }

            std::optional<PreviewItemFilter> DrawFilterButtons(const PreviewItemFilter& filter,
                                                               const PreviewItemRef& item)
            {
                std::optional<PreviewItemFilter> changed;
                if (ImGui::Button("これだけ出す"))
                {
                    PreviewItemFilter next;
                    next.only = item;
                    changed = std::move(next);
                }
                ImGui::SameLine();
                const std::vector<PreviewItemRef>::const_iterator found =
                    std::find(filter.off.begin(), filter.off.end(), item);
                if (found == filter.off.end())
                {
                    if (ImGui::Button("切る"))
                    {
                        PreviewItemFilter next = filter;
                        next.off.push_back(item);
                        changed = std::move(next);
                    }
                }
                else if (ImGui::Button("入れる"))
                {
                    PreviewItemFilter next = filter;
                    next.off.erase(next.off.begin() + (found - filter.off.begin()));
                    changed = std::move(next);
                }
                ImGui::SameLine();
                ImGui::BeginDisabled(filter.IsEmpty());
                if (ImGui::Button("全部に戻す"))
                {
                    changed = PreviewItemFilter{};
                }
                ImGui::EndDisabled();
                return changed;
            }

            bool DrawPropRow(PreviewProp& prop, const std::vector<std::string>& actorFiles, bool& outRemove)
            {
                bool changed = false;
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-1.0f);
                if (ImGui::BeginCombo("##actor", prop.actorFile.c_str()))
                {
                    for (const std::string& name : actorFiles)
                    {
                        if (ImGui::Selectable(name.c_str(), name == prop.actorFile))
                        {
                            prop.actorFile = name;
                            changed = true;
                        }
                    }
                    ImGui::EndCombo();
                }
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-1.0f);
                changed |= ImGui::DragFloat3("##offset", &prop.offset.x, 0.05f);
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-1.0f);
                changed |= ImGui::DragFloat3("##rotation", &prop.rotationDegrees.x, 1.0f);
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-1.0f);
                changed |= ImGui::DragFloat3("##scale", &prop.scale.x, 0.05f);
                ImGui::TableNextColumn();
                if (ImGui::SmallButton("消す"))
                {
                    outRemove = true;
                }
                return changed;
            }
        }

        const ActorActionInfo* ActionTimelinePanel::EditingAction() const noexcept
        {
            if (m_actionIndex >= m_actions.size())
            {
                return nullptr;
            }
            return &m_actions[m_actionIndex];
        }

        ActorActionInfo* ActionTimelinePanel::WorkingAction() noexcept
        {
            if (m_actionIndex >= m_actions.size())
            {
                return nullptr;
            }
            return &m_actions[m_actionIndex];
        }

        void ActionTimelinePanel::LoadWorking(std::string_view name, std::string_view action)
        {
            if (m_actorFile != name)
            {
                m_previewEntries.clear();
            }
            m_actorFile = std::string{name};
            m_actions.clear();
            m_actionSource = nullptr;
            m_rowControls = {};
            m_actionIndex = 0;
            m_selectedRow.reset();
            m_previewFilter = {};
            ReadPreviewFile(m_actorFile);
            const nlohmann::json* document = ActorFileLibrary::Get().Find(m_actorFile);
            if (document == nullptr)
            {
                return;
            }
            m_actions = ReadActorActions(m_actorFile, *document);
            std::erase_if(m_previewEntries, [this](const PreviewEntry& entry) {
                return std::ranges::find(m_actions, entry.name, &ActorActionInfo::name) == m_actions.end();
            });
            if (const nlohmann::json* actions = ActorFileActions(*document))
            {
                m_actionSource = *actions;
            }
            SelectEntryForKind(action);
        }

        void ActionTimelinePanel::SelectEntryForKind(std::string_view preferred) noexcept
        {
            m_actionIndex = m_actions.size();
            for (std::size_t i = 0; i < m_actions.size(); ++i)
            {
                if (m_actions[i].kind != m_kind)
                {
                    continue;
                }
                if (m_actions[i].name == preferred)
                {
                    m_actionIndex = i;
                    break;
                }
                if (m_actionIndex == m_actions.size())
                {
                    m_actionIndex = i;
                }
            }
        }

        PreviewTarget ActionTimelinePanel::CurrentPreviewTarget() const
        {
            const ActorActionInfo* action = EditingAction();
            if (action == nullptr)
            {
                return {};
            }
            PreviewTarget target{.name = action->name};
            for (const PreviewEntry& entry : m_previewEntries)
            {
                if (entry.name != action->name)
                {
                    target.additional.push_back(entry);
                }
            }
            return target;
        }

        TimelineFrameRange ActionTimelinePanel::TargetRange(const std::vector<PreviewEntry>& additional) const noexcept
        {
            const ActorActionInfo* action = EditingAction();
            TimelineFrameRange range = action == nullptr ? TimelineFrameRange{} : ActionFrameRange(*action);
            for (const PreviewEntry& entry : additional)
            {
                if (action != nullptr && entry.name == action->name)
                {
                    continue;
                }
                const auto found = std::ranges::find(m_actions, entry.name, &ActorActionInfo::name);
                if (found != m_actions.end())
                {
                    const int64 last = static_cast<int64>(entry.start) + ActionFrameRange(*found).last;
                    range.last = std::max(range.last, static_cast<int>(std::min<int64>(last, std::numeric_limits<int>::max())));
                }
            }
            return range;
        }

        void ActionTimelinePanel::FollowSelection(EditorController& editor)
        {
            const SceneActor* selected = editor.SelectedActor();
            if (selected == nullptr)
            {
                return;
            }
            // 動作は元の .actor だけが持つので、派生を指すアクターでも元の .actor を開く
            const std::string actorFile = ActorFileToWrite(selected, FieldDestination::ActorFile);
            if (actorFile == m_actorFile || ActorFileLibrary::Get().Find(actorFile) == nullptr)
            {
                return;
            }
            LoadWorking(actorFile, "");
        }

        void ActionTimelinePanel::ApplyWorking(EditorController& editor)
        {
            editor.WriteActorFileActions(m_actorFile, m_actions, m_dirty);
            const nlohmann::json* current = ActorFileLibrary::Get().Find(m_actorFile);
            const nlohmann::json* actions = current == nullptr ? nullptr : ActorFileActions(*current);
            m_actionSource = actions == nullptr ? nlohmann::json{} : *actions;
            RestartPreview(editor);
        }

        void ActionTimelinePanel::SyncWorking(EditorController& editor)
        {
            const nlohmann::json* current = ActorFileLibrary::Get().Find(m_actorFile);
            const nlohmann::json* actions = current == nullptr ? nullptr : ActorFileActions(*current);
            if (actions == nullptr ? m_actionSource.is_null() : m_actionSource == *actions)
            {
                return;
            }
            const PreviewTarget target = CurrentPreviewTarget();
            LoadWorking(m_actorFile, target.name);
            RestartPreview(editor);
        }

        void ActionTimelinePanel::ReadPreviewFile(const std::string& name)
        {
            const std::string& directory = m_previewEnvironment.propsDirectory;
            // 読めなかったファイルは、読み込み済みでも読み直す
            if (name.empty() || directory.empty() || (m_previewFiles.contains(name) && !m_propsUnreadable.contains(name)))
            {
                return;
            }
            const std::string path = PreviewFilePath(directory, name);
            if (!OS::FileSystem::Exists(path))
            {
                // 消したファイルは、仮の物も押し方も空として直せる
                m_propsUnreadable.erase(name);
                return;
            }
            std::string error;
            std::optional<PreviewFile> file = LoadPreviewFile(path, error);
            if (!file.has_value())
            {
                // 空に見える仮の物から直した並びでファイルの仮の物を消さないよう、読めるまで直させない
                m_propsUnreadable.insert(name);
                m_status = std::format("プレビューの設定 (仮のアクターと押し方) を読み込めませんでした ({})", error);
                return;
            }
            m_propsUnreadable.erase(name);
            m_previewFiles[name] = std::move(*file);
        }

        const std::vector<PreviewProp>& ActionTimelinePanel::PreviewProps() const noexcept
        {
            static const std::vector<PreviewProp> s_none;
            const std::map<std::string, PreviewFile, std::less<>>::const_iterator found =
                m_previewFiles.find(m_actorFile);
            if (found == m_previewFiles.end())
            {
                return s_none;
            }
            return found->second.props;
        }

        bool ActionTimelinePanel::WritePreviewFile(const std::string& directory, const std::string& name)
        {
            PreviewFile& cached = m_previewFiles[name];
            const std::string path = PreviewFilePath(directory, name);
            // パネルが直すのは仮の物だけなので、押し方は書く直前のファイルから取る。読んだ後に手で直した押し方を消さない
            if (OS::FileSystem::Exists(path))
            {
                std::string error;
                std::optional<PreviewFile> onDisk = LoadPreviewFile(path, error);
                if (!onDisk.has_value())
                {
                    // 読み込みで読めなかった時と同じく、読めるまで仮の物を直させない
                    m_propsUnreadable.insert(name);
                    m_status += std::format(" / プレビューの設定 (仮のアクターと押し方) を読み込めませんでした ({})", error);
                    return false;
                }
                m_propsUnreadable.erase(name);
                cached.inputs = std::move(onDisk->inputs);
            }
            else
            {
                // 消したファイルの押し方を、読んだ時の内容で書き戻さない
                cached.inputs.clear();
            }
            return SavePreviewFile(path, cached);
        }

        bool ActionTimelinePanel::WritePreviewFiles()
        {
            const std::string& directory = m_previewEnvironment.propsDirectory;
            std::string failed;
            std::size_t written = 0;
            const std::set<std::string, std::less<>> names = m_propsDirty;
            for (const std::string& name : names)
            {
                if (!directory.empty() && WritePreviewFile(directory, name))
                {
                    m_propsDirty.erase(name);
                    ++written;
                }
                else
                {
                    failed += std::format(" {}.preview.json", name);
                }
            }
            if (!failed.empty())
            {
                m_status += std::format(" / プレビューの設定 (仮のアクターと押し方) を保存できませんでした ({})", failed);
                return false;
            }
            if (written > 0)
            {
                m_status += std::format(" / プレビュー設定を {} 件保存しました", written);
            }
            return true;
        }

        bool ActionTimelinePanel::SaveAll() noexcept
        {
            const bool actorFilesSaved = SaveActorFiles();
            const bool propsSaved = WritePreviewFiles();
            return actorFilesSaved && propsSaved;
        }

        bool ActionTimelinePanel::SaveActorFiles()
        {
            ActorFileLibrary& library = ActorFileLibrary::Get();
            std::string changedOutside;
            std::string failed;
            for (const std::string& name : *m_dirty)
            {
                if (library.Save(name))
                {
                    continue;
                }
                if (library.HasFileChangedOutside(name))
                {
                    changedOutside += std::format(" {}.actor", name);
                }
                else
                {
                    failed += std::format(" {}.actor", name);
                }
            }
            if (!changedOutside.empty())
            {
                m_status = std::format("外で変更されたので書かなかった:{}", changedOutside);
                if (!failed.empty())
                {
                    m_status += std::format(" / 書けなかった:{}", failed);
                }
                return false;
            }
            if (!failed.empty())
            {
                m_status = std::format("書けなかった:{}", failed);
                return false;
            }
            m_status = std::format("{} へ変更した .actor を {} 個書いた", library.Directory(), m_dirty->size());
            m_dirty->clear();
            return true;
        }

        void ActionTimelinePanel::SetPreviewEnvironment(ActionPreviewEnvironment environment)
        {
            ClosePreview();
            m_previewEnvironment = std::move(environment);
        }

        bool ActionTimelinePanel::OpenPreview(EditorController& editor, std::optional<std::size_t> immediateItem)
        {
            ClosePreview();
            if (!editor.IsSceneEditable() || !m_previewEnvironment.makeScene || !m_previewEnvironment.captureScene)
            {
                m_status = "プレビューを開けません。編集モードとシーンの読み込み状態を確認してください";
                return false;
            }
            PreviewTarget target = CurrentPreviewTarget();
            if (target.name.empty())
            {
                m_status = "プレビューする動作または演出を選択してください";
                return false;
            }
            m_previewTarget = target;
            m_previewItem = immediateItem;
            if (immediateItem)
            {
                target.additional.clear();
            }
            m_previewRange = TargetRange(target.additional);
            m_previewRange.last = std::min(m_previewRange.last, std::numeric_limits<int>::max() - PREVIEW_TAIL_FRAMES)
                                  + PREVIEW_TAIL_FRAMES;
            ActionPreviewSource source;
            source.makeScene = m_previewEnvironment.makeScene;
            source.sceneJson = m_previewEnvironment.captureScene();
            source.device = m_previewEnvironment.device;
            source.audio = m_previewEnvironment.audio;
            source.range = m_previewRange;
            source.leadActorId = LeadActorIdOf(editor, m_actorFile);
            source.target = std::move(target);
            source.immediateItem = immediateItem;
            if (!immediateItem.has_value())
            {
                source.filter = m_previewFilter;
            }
            source.props = PreviewProps();
            const std::map<std::string, PreviewFile, std::less<>>::const_iterator file = m_previewFiles.find(m_actorFile);
            if (file != m_previewFiles.end())
            {
                source.inputs = file->second.inputs;
            }
            m_previewRun.Open(std::move(source));
            m_previewLevel = editor.Editor().CurrentLevelName();
            m_playback.Seek(immediateItem.has_value() ? m_previewRange.first : m_playback.frame, m_previewRange);
            SeekPreview();
            return m_previewRun.IsOpen();
        }

        void ActionTimelinePanel::ClosePreview() noexcept
        {
            m_previewRun.Close();
            m_previewItem.reset();
            PausePreview();
        }

        void ActionTimelinePanel::RestartPreview(EditorController& editor)
        {
            if (m_previewRun.IsOpen())
            {
                // 開けなかった理由は OpenPreview が m_status に書く
                const int frame = m_playback.frame;
                if (OpenPreview(editor, m_previewItem))
                {
                    m_playback.Seek(frame, m_previewRange);
                    SeekPreview();
                }
            }
        }

        void ActionTimelinePanel::SeekPreview(bool playingForward)
        {
            if (m_previewRun.IsOpen() && m_previewRun.Seek(m_playback.frame, playingForward) == nullptr)
            {
                m_status = std::format("プレビューを開始できませんでした ({})", m_previewRun.Error());
                ClosePreview();
            }
        }

        void ActionTimelinePanel::PlayPreviewFromStart()
        {
            if (!m_previewRun.IsOpen())
            {
                return;
            }
            m_playback = {};
            m_playback.Seek(m_previewRange.first, m_previewRange);
            m_playback.playing = true;
            m_previewJustStarted = true;
            SeekPreview();
        }

        void ActionTimelinePanel::PausePreview() noexcept
        {
            m_playback.playing = false;
            m_playback.partial = 0.0f;
            m_previewJustStarted = false;
        }

        void ActionTimelinePanel::StepPreviewFrame(bool backwards)
        {
            PausePreview();
            if (backwards && m_playback.frame > m_previewRange.first)
            {
                m_playback.Seek(m_playback.frame - 1, m_previewRange);
            }
            else if (!backwards && m_playback.frame < m_previewRange.last)
            {
                m_playback.Seek(m_playback.frame + 1, m_previewRange);
            }
            SeekPreview();
        }

        void ActionTimelinePanel::RewindPreview()
        {
            PausePreview();
            m_playback.Seek(m_previewRange.first, m_previewRange);
            SeekPreview();
        }

        void ActionTimelinePanel::Tick(EditorController& editor, float deltaSeconds)
        {
            SyncWorking(editor);
            if (!m_previewRun.IsOpen())
            {
                return;
            }
            // プレビューは開いた時の編集中のシーンのコピーなので、プレイに入った後と別のレベルでは出さない
            if (!editor.IsSceneEditable() || editor.Editor().CurrentLevelName() != m_previewLevel)
            {
                ClosePreview();
                return;
            }
            // 帯で別のアクションを選んだら、選んだ物のプレビューにする
            if (!(CurrentPreviewTarget() == m_previewTarget))
            {
                (void)OpenPreview(editor);
                return;
            }
            // 開始直後の描画間隔には、プレビュー用シーンを読み込んだ時間も含まれる
            if (!std::exchange(m_previewJustStarted, false) && m_playback.Advance(deltaSeconds, m_previewRange))
            {
                SeekPreview(true);
            }
        }

        TimelinePreview* ActionTimelinePanel::Preview() noexcept
        {
            if (!m_previewRun.IsOpen() || !m_previewRun.Frame().has_value())
            {
                return nullptr;
            }
            return &m_previewRun.Preview();
        }

        void ActionTimelinePanel::SetPreviewFilter(PreviewItemFilter filter)
        {
            m_previewFilter = std::move(filter);
            if (m_previewRun.IsOpen())
            {
                m_previewRun.SetFilter(m_previewFilter);
                SeekPreview();
            }
        }

        void ActionTimelinePanel::SetPreviewProps(std::vector<PreviewProp> props)
        {
            // .actor を開いていない間は、プレビュー用の対象を置く基準のアクターも保存先も無い
            if (m_actorFile.empty())
            {
                return;
            }
            // 読めなかったファイルは読み直すだけにする。渡された並びは空に見えた仮の物から作った物なので使わない
            if (m_propsUnreadable.contains(m_actorFile))
            {
                ReadPreviewFile(m_actorFile);
                if (!m_propsUnreadable.contains(m_actorFile))
                {
                    m_status = "プレビューの設定を読み直しました。仮のアクターをもう一度直してください";
                }
                return;
            }
            // 押し方はそのまま残し、保存の時にファイルへ書き戻す
            std::vector<PreviewProp>& stored = m_previewFiles[m_actorFile].props;
            stored = std::move(props);
            m_propsDirty.insert(m_actorFile);
            if (m_previewRun.IsOpen())
            {
                m_previewRun.SetProps(stored);
                SeekPreview();
            }
        }

        void ActionTimelinePanel::RenderFilterButtons(const PreviewItemRef& item)
        {
            if (std::optional<PreviewItemFilter> next = DrawFilterButtons(m_previewFilter, item))
            {
                SetPreviewFilter(std::move(*next));
            }
        }

        void ActionTimelinePanel::RenderPreviewProps()
        {
            if (!ImGui::CollapsingHeader("プレビュー用アクター"))
            {
                return;
            }
            std::vector<PreviewProp> props = PreviewProps();
            const std::vector<std::string> actorFiles = ActorFileLibrary::Get().Names();
            bool changed = false;
            std::optional<std::size_t> removed;
            if (!props.empty() &&
                ImGui::BeginTable("##preview-props", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingStretchProp))
            {
                ImGui::TableSetupColumn(".actor");
                ImGui::TableSetupColumn("位置のずれ");
                ImGui::TableSetupColumn("向き (度)");
                ImGui::TableSetupColumn("大きさ");
                ImGui::TableSetupColumn("");
                ImGui::TableHeadersRow();
                for (std::size_t i = 0; i < props.size(); ++i)
                {
                    ImGui::PushID(static_cast<int>(i));
                    bool remove = false;
                    changed |= DrawPropRow(props[i], actorFiles, remove);
                    if (remove)
                    {
                        removed = i;
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            if (removed.has_value())
            {
                props.erase(props.begin() + static_cast<std::ptrdiff_t>(*removed));
                changed = true;
            }
            ImGui::BeginDisabled(actorFiles.empty());
            if (ImGui::Button("プレビュー用アクターを追加"))
            {
                PreviewProp added;
                added.actorFile = actorFiles.front();
                // 基準のアクターと重ならないように、初めは奥へ 3 m ずらして置く
                added.offset = Vector3{0.0f, 0.0f, 3.0f};
                props.push_back(std::move(added));
                changed = true;
            }
            ImGui::EndDisabled();
            ImGui::SetItemTooltip("%s",
                                  "プレビュー専用のアクターです。位置は編集中のアクターからの相対位置です。"
                                  "一覧の先頭にあるアクターが、演出の発生位置と向きの基準になります。");
            if (changed)
            {
                SetPreviewProps(std::move(props));
            }
        }

        void ActionTimelinePanel::RenderPreviewButtons(EditorController& editor)
        {
            const bool wholeTimeline = m_previewItem.has_value();
            const char* playLabel = m_playback.playing ? "一時停止###preview-play" :
                (wholeTimeline ? "全体を再生###preview-play" : "再生###preview-play");
            const float playWidth = ImGui::CalcTextSize("全体を再生").x + ImGui::GetStyle().FramePadding.x * 2.0f;
            if (ImGui::Button(playLabel, {playWidth, 0.0f}))
            {
                if (m_playback.playing)
                {
                    PausePreview();
                }
                else
                {
                    if (wholeTimeline)
                    {
                        m_previewFilter = {};
                        m_playback = {};
                        ClosePreview();
                    }
                    if (m_previewRun.IsOpen() || OpenPreview(editor))
                    {
                        if (m_playback.frame >= m_previewRange.last)
                        {
                            PlayPreviewFromStart();
                        }
                        else
                        {
                            m_playback.playing = true;
                            m_previewJustStarted = true;
                        }
                    }
                }
            }
            ImGui::SetItemTooltip(wholeTimeline ? "単体プレビューを終了し、全体を先頭から再生します" :
                                  "再生ヘッドの位置から再生、または一時停止します");
            ImGui::SameLine();
            if (ImGui::Button("先頭"))
            {
                if (m_previewRun.IsOpen())
                {
                    RewindPreview();
                }
                else
                {
                    m_playback.Seek(0, TargetRange(m_previewEntries));
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("-1F") && (m_previewRun.IsOpen() || OpenPreview(editor)))
            {
                StepPreviewFrame(true);
            }
            ImGui::SetItemTooltip("1フレーム戻る");
            ImGui::SameLine();
            if (ImGui::Button("+1F") && (m_previewRun.IsOpen() || OpenPreview(editor)))
            {
                StepPreviewFrame();
            }
            ImGui::SetItemTooltip("1フレーム進む");
            ImGui::SameLine();
            ImGui::BeginDisabled(!m_previewRun.IsOpen());
            if (ImGui::Button("閉じる"))
            {
                ClosePreview();
            }
            ImGui::SetItemTooltip("プレビューを閉じる");
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::Text("%dF", m_playback.frame);
        }

        void ActionTimelinePanel::RenderPreviewEntries()
        {
            const ActorActionInfo* main = EditingAction();
            const auto additionalCount = std::ranges::count_if(m_previewEntries, [main](const PreviewEntry& entry) {
                return entry.name != main->name;
            });
            const std::string count = additionalCount == 0 ? "動作・演出を重ねる" :
                std::format("{} 件を重ねて再生", additionalCount);
            ImGui::SetNextItemWidth(190.0f);
            if (ImGui::BeginCombo("##preview-entries", count.c_str()))
            {
                for (const ActorActionInfo& action : m_actions)
                {
                    if (&action == main)
                    {
                        continue;
                    }
                    const auto found = std::ranges::find(m_previewEntries, action.name, &PreviewEntry::name);
                    const std::string label = (action.kind == ActionKind::Cue ? "演出  " : "動作  ") + action.name;
                    if (ImGui::Selectable(label.c_str(), found != m_previewEntries.end(),
                                          ImGuiSelectableFlags_NoAutoClosePopups))
                    {
                        if (found == m_previewEntries.end())
                        {
                            m_previewEntries.push_back({.name = action.name});
                        }
                        else
                        {
                            m_previewEntries.erase(found);
                        }
                        m_rowControls.dragging.reset();
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetItemTooltip("プレビューで一緒に再生する動作や演出を選びます");
        }

        void ActionTimelinePanel::Render(EditorController& editor) noexcept
        {
            const bool playMode = editor.CurrentMode() == EditorController::Mode::Play;
            if (ImGui::Begin(PANEL_ACTION_TIMELINE))
            {
                if (playMode)
                {
                    ImGui::TextUnformatted("動作と演出は編集モードで調整できます");
                }
                else
                {
                    FollowSelection(editor);
                    RenderActionButtons(editor);
                    if (EditingAction() != nullptr)
                    {
                        RenderPreviewButtons(editor);
                        RenderBands(editor);
                        RenderSelectedRow(editor);
                        RenderPreviewProps();
                    }
                }
            }
            ImGui::End();
        }

        void ActionTimelinePanel::RenderActionButtons(EditorController& editor) noexcept
        {
            ImGui::SeparatorText("動作と演出");
            if (const SceneActor* selected = editor.SelectedActor())
            {
                if (ActorFileLibrary::Get().Find(selected->ActorFileName()) == nullptr)
                {
                    ImGui::TextColored(OVERRIDDEN_FIELD_COLOR,
                                       "選んだアクターには .actor が無いので、%s の一覧を出している",
                                       m_actorFile.c_str());
                }
            }
            if (m_actorFile.empty())
            {
                ImGui::TextUnformatted("シーンでアクターを選ぶと、その .actor の動作と演出が出る");
                return;
            }
            ImGui::Text(".actor: %s", m_actorFile.c_str());
            RenderActionChoice(editor);
            ImGui::SameLine();
            RenderFileButtons(editor);
            if (!m_status.empty())
            {
                ImGui::TextUnformatted(m_status.c_str());
            }
        }

        void ActionTimelinePanel::RenderActionChoice(EditorController& editor) noexcept
        {
            ActionKind chosen = m_kind;
            if (ImGui::RadioButton("動作", m_kind == ActionKind::Action))
            {
                chosen = ActionKind::Action;
            }
            ImGui::SameLine();
            if (ImGui::RadioButton("演出", m_kind == ActionKind::Cue))
            {
                chosen = ActionKind::Cue;
            }
            if (chosen != m_kind)
            {
                m_kind = chosen;
                SelectEntryForKind();
                m_selectedRow.reset();
                m_rowControls = {};
                m_playback = {};
                ClosePreview();
            }

            const bool editingCue = m_kind == ActionKind::Cue;
            std::string actionLabel = editingCue ? "(演出が無い)" : "(動作が無い)";
            if (const ActorActionInfo* action = EditingAction())
            {
                actionLabel = action->name;
            }
            ImGui::SetNextItemWidth(200.0f);
            if (ImGui::BeginCombo("##entry", actionLabel.c_str()))
            {
                for (std::size_t i = 0; i < m_actions.size(); ++i)
                {
                    if (m_actions[i].kind == m_kind && ImGui::Selectable(m_actions[i].name.c_str(), i == m_actionIndex))
                    {
                        m_actionIndex = i;
                        m_selectedRow.reset();
                        m_rowControls = {};
                    }
                }
                ImGui::EndCombo();
            }
            if (ActorActionInfo* working = WorkingAction(); working != nullptr && editingCue)
            {
                ImGui::SameLine();
                ImGui::SetNextItemWidth(65.0f);
                int hitStopFrames = working->hitStopFrames;
                if (ImGui::DragInt("ヒットストップ", &hitStopFrames, 0.2f, 0, 600))
                {
                    working->hitStopFrames = std::max(hitStopFrames, 0);
                    ApplyWorking(editor);
                }
            }
            else if (working != nullptr)
            {
                ImGui::SameLine();
                ImGui::SetNextItemWidth(80.0f);
                int length = working->length;
                if (ImGui::DragInt("長さ", &length, 0.2f, 0, 600))
                {
                    working->length = std::max(length, 0);
                    ApplyWorking(editor);
                }
                ImGui::SetItemTooltip("%s",
                                      "状態の中で進める Step の回数。この回数だけ OnStep が進んだ次の OnStep で "
                                      "IsStateEnd が真になる。0 は長さを決めていない");
            }
            ImGui::SetNextItemWidth(160.0f);
            ImGui::InputTextWithHint("##new-name", editingCue ? "新しい演出の名前" : "新しい動作の名前",
                                     m_newName, sizeof(m_newName));
            ImGui::SameLine();
            if (ImGui::Button(editingCue ? "演出を足す" : "動作を足す"))
            {
                const std::string newName{m_newName};
                const bool taken =
                    std::any_of(m_actions.begin(), m_actions.end(), [&newName](const ActorActionInfo& other) {
                        return other.name == newName;
                    });
                if (newName.empty() || taken)
                {
                    m_status =
                        std::format("足せない名前: \"{}\"。空の名前と、同じ .actor にある名前は使えない", newName);
                }
                else
                {
                    ActorActionInfo added;
                    added.name = newName;
                    added.kind = m_kind;
                    m_actions.push_back(std::move(added));
                    m_actionIndex = m_actions.size() - 1;
                    m_selectedRow.reset();
                    m_newName[0] = '\0';
                    ClosePreview();
                    ApplyWorking(editor);
                }
            }
        }

        void ActionTimelinePanel::RevertDirtyActions(EditorController& editor)
        {
            ActorFileLibrary& library = ActorFileLibrary::Get();
            std::string failed;
            const std::set<std::string, std::less<>> names = *m_dirty;
            for (const std::string& name : names)
            {
                const std::optional<nlohmann::json> saved =
                    ReadActorFileAt(OS::FileSystem::Combine(library.Directory(), name + ".actor"));
                const nlohmann::json* current = library.Find(name);
                // 外で変更されたファイルの動作だけを文書へ混ぜない
                if (!saved.has_value() || current == nullptr || library.HasFileChangedOutside(name))
                {
                    failed += std::format(" {}.actor", name);
                    continue;
                }
                nlohmann::json document = *current;
                nlohmann::json actions = nlohmann::json::array();
                if (const nlohmann::json* savedActions = ActorFileActions(*saved))
                {
                    actions = *savedActions;
                }
                SetActorFileActions(document, std::move(actions));
                if (!library.Set(name, std::move(document)))
                {
                    failed += std::format(" {}.actor", name);
                    continue;
                }
                m_dirty->erase(name);
                for (SceneActor* actor : editor.Actors())
                {
                    // m_dirty は動作を書く先の名前なので、派生を指すアクターも書く先の名前で比べる
                    EntityActor* entity = Cast<EntityActor>(actor);
                    if (entity != nullptr && ActorFileToWrite(actor, FieldDestination::ActorFile) == name)
                    {
                        entity->ReloadActions();
                    }
                }
            }
            std::string actionName;
            if (const ActorActionInfo* action = EditingAction())
            {
                actionName = action->name;
            }
            LoadWorking(m_actorFile, actionName);
            RestartPreview(editor);
            if (failed.empty())
            {
                m_status = "動作を最後に保存した中身へ戻した";
            }
            else
            {
                m_status = std::format("戻せなかった:{}", failed);
            }
        }

        void ActionTimelinePanel::RenderFileButtons(EditorController& editor) noexcept
        {
            if (ImGui::Button("保存"))
            {
                (void)SaveAll();
            }
            ImGui::SameLine();
            if (ImGui::Button("元に戻す"))
            {
                RevertDirtyActions(editor);
            }
            if (HasUnsavedChanges())
            {
                ImGui::SameLine();
                ImGui::TextColored(OVERRIDDEN_FIELD_COLOR, "保存していない変更がある");
            }
        }

        void ActionTimelinePanel::RenderAddItemMenu(EditorController& editor) noexcept
        {
            if (ImGui::Button("項目を追加"))
            {
                ImGui::OpenPopup("##add-item");
            }
            ImGui::SetItemTooltip("タイムラインの再生ヘッド位置に項目を追加します");
            if (!ImGui::BeginPopup("##add-item"))
            {
                return;
            }
            ActorActionInfo& working = *WorkingAction();
            const int clock = std::max(m_playback.frame, 0);
            for (const ActionEventInfo& item : ItemTypes())
            {
                const std::string label = std::format("{}###{}", ItemLabel(item), item.TypeName());
                if (ImGui::Selectable(label.c_str()))
                {
                    m_selectedRow = AddActionEvent(working, item, clock);
                    m_previewFilter = {};
                    ApplyWorking(editor);
                }
            }
            ImGui::EndPopup();
        }

        void ActionTimelinePanel::FollowBandSeek(EditorController& editor, bool moved)
        {
            if (!moved)
            {
                return;
            }
            if (m_previewRun.IsOpen())
            {
                PausePreview();
                SeekPreview();
            }
            else if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
            {
                (void)OpenPreview(editor);
            }
        }

        void ActionTimelinePanel::RenderBands(EditorController& editor) noexcept
        {
            const ActorActionInfo* action = EditingAction();
            if (action == nullptr)
            {
                return;
            }
            RenderAddItemMenu(editor);
            ImGui::SameLine();
            RenderPreviewEntries();
            TimelineFrameRange range = TargetRange(m_previewEntries);
            const bool previewOpen = m_previewRun.IsOpen();
            if (previewOpen)
            {
                range.last = std::max(range.last, m_previewRange.last);
            }
            const TimelineFrameRange seekRange = previewOpen ? m_previewRange : range;
            m_playback.Seek(m_playback.frame, seekRange);
            std::vector<TimelineRow> rows;
            struct PreviewGroup
            {
                std::size_t row;
                PreviewEntry* entry;
            };
            std::vector<PreviewGroup> groups;
            const auto appendGroup = [&](const ActorActionInfo& entry, int offset, bool editing) {
                const std::size_t header = rows.size();
                const bool cue = entry.kind == ActionKind::Cue;
                const auto behavior = editing ? TimelineRowBehavior::EditSpan : TimelineRowBehavior::Display;
                const auto atOffset = [offset](int frame) {
                    return static_cast<int>(std::min<int64>(static_cast<int64>(frame) + offset,
                                                            std::numeric_limits<int>::max()));
                };
                rows.push_back({
                    .label = (cue ? "演出  " : "動作  ") + entry.name,
                    .start = offset,
                    .length = static_cast<int>(std::min<int64>(static_cast<int64>(ActionFrameRange(entry).last) + 1,
                                                               std::numeric_limits<int>::max())),
                    .color = cue ? IM_COL32(166, 115, 197, 255) : IM_COL32(89, 151, 199, 255),
                    .behavior = editing ? TimelineRowBehavior::Display : TimelineRowBehavior::MoveOnly,
                });
                for (std::size_t i = 0; i < entry.events.size(); ++i)
                {
                    const ActorActionEvent& event = entry.events[i];
                    const PreviewItemRef item{.name = entry.name, .index = i};
                    TimelineRow row{
                        .label = "    " + FilterMark(m_previewFilter, item) + std::string{ItemLabel(event.item)},
                        .start = atOffset(event.start),
                        .length = event.length,
                        .canPreview = editing,
                        .behavior = behavior,
                        .parent = header,
                    };
                    switch (event.item.TypeName().front())
                    {
                    case 'A': row.color = IM_COL32(75, 133, 194, 255); break;
                    case 'C': row.color = IM_COL32(124, 94, 192, 255); break;
                    case 'E': row.color = IM_COL32(56, 149, 113, 255); break;
                    case 'P': row.color = IM_COL32(165, 104, 73, 255); break;
                    case 'S': row.color = IM_COL32(177, 92, 139, 255); break;
                    default: break;
                    }
                    rows.push_back(std::move(row));
                }
                if (cue && entry.hitStopFrames > 0)
                {
                    rows.push_back({.label = "    ヒットストップ", .start = offset, .length = entry.hitStopFrames,
                                    .behavior = TimelineRowBehavior::Display, .parent = header});
                }
            };
            appendGroup(*action, 0, true);
            const std::size_t editableCount = action->events.size();
            for (PreviewEntry& entry : m_previewEntries)
            {
                const auto found = std::ranges::find(m_actions, entry.name, &ActorActionInfo::name);
                if (found != m_actions.end() && &*found != action)
                {
                    groups.push_back({rows.size(), &entry});
                    appendGroup(*found, entry.start, false);
                }
            }

            std::optional<std::size_t> selected = m_selectedRow;
            if (selected)
            {
                ++*selected;
            }
            m_rowControls.previewEnabled = editor.IsSceneEditable();
            FollowBandSeek(editor, DrawTimelineRows(rows, range, m_playback, selected, true, 0.0f, {},
                                                   seekRange, &m_rowControls));
            if (selected && *selected > 0 && *selected <= editableCount)
            {
                m_selectedRow = *selected - 1;
            }
            if (m_rowControls.preview)
            {
                (void)OpenPreview(editor, *m_rowControls.preview - 1);
                return;
            }
            ActorActionInfo* working = WorkingAction();
            if (m_rowControls.add)
            {
                const auto& source = working->events[*m_rowControls.add - 1];
                if (const ActionItemKind* kind = ActionItemRegistry::Get().Find(source.item.TypeName()))
                {
                    m_selectedRow = AddActionEvent(*working, kind->make(), m_playback.frame);
                    ApplyWorking(editor);
                }
            }
            if (m_rowControls.committed)
            {
                const TimelineRowChange span = *m_rowControls.committed;
                if (const auto group = std::ranges::find(groups, span.row, &PreviewGroup::row); group != groups.end())
                {
                    group->entry->start = span.start;
                    RestartPreview(editor);
                    return;
                }
                const std::size_t row = span.row - 1;
                if (row < working->events.size())
                {
                    working->events[row].start = span.start;
                    working->events[row].length = span.length;
                }
                ApplyWorking(editor);
            }
        }

        namespace
        {
            void DrawFrameSpanRows(int& outStart, int& outLength, bool& changed) noexcept
            {
                FieldRow("始まり");
                int start = outStart;
                if (ImGui::DragInt("##start", &start, 0.2f, 0, 600))
                {
                    outStart = std::max(start, 0);
                    changed = true;
                }
                FieldRow("長さ");
                int length = outLength;
                if (ImGui::DragInt("##length", &length, 0.2f, 0, 600))
                {
                    outLength = std::max(length, 0);
                    changed = true;
                }
            }
        }

        namespace
        {
            struct ScreenCurveEdit
            {
                Curve curve;
                NS_REFLECT_BEGIN(ScreenCurveEdit, void)
                NS_FIELD(curve, "カーブ")
                NS_REFLECT_END_VALUE()
            };

            bool DrawShaderParamValue(const Gfx::ShaderParam& param, MaterialParamValue& value)
            {
                switch (param.type)
                {
                case Gfx::ShaderParamType::Bool:
                    return DrawParamBool(value);
                case Gfx::ShaderParamType::Int:
                    return DragParamInteger(std::numeric_limits<int32>::min(), std::numeric_limits<int32>::max(), value);
                case Gfx::ShaderParamType::Uint:
                    return DragParamInteger(0, std::numeric_limits<uint32>::max(), value);
                default:
                    return DragParamFloats(value);
                }
            }

            void DrawScreenParamFields(ActionScreenShaderInfo& screen, bool& changed)
            {
                const Shader* shader = screen.LoadShader();
                if (shader == nullptr || shader->D3D()->IsUsingFallback())
                {
                    return;
                }
                for (const Gfx::ShaderParam& param : shader->D3D()->MaterialParams().params)
                {
                    if (!param.used || param.type == Gfx::ShaderParamType::Unsupported)
                    {
                        continue;
                    }
                    ImGui::PushID(param.name.c_str());
                    ImGui::SeparatorText(param.name.c_str());
                    const auto found = screen.params.find(param.name);
                    MaterialParamValue value = found != screen.params.end() && FitsParam(param, found->second)
                                                   ? found->second
                                                   : InitialParamValue(param);
                    if (DrawShaderParamValue(param, value))
                    {
                        screen.params[param.name] = value;
                        changed = true;
                    }
                    if (param.type >= Gfx::ShaderParamType::Float && param.type <= Gfx::ShaderParamType::Float4)
                    {
                        for (std::size_t i = 0; i < value.numbers.size(); ++i)
                        {
                            ImGui::PushID(static_cast<int>(i));
                            const auto curves = screen.curves.find(param.name);
                            ScreenCurveEdit edit{curves == screen.curves.end() ? Curve{} : curves->second[i]};
                            if (DrawReflectedValue(edit).changed)
                            {
                                screen.curves[param.name][i] = edit.curve;
                                changed = true;
                            }
                            ImGui::PopID();
                        }
                    }
                    ImGui::PopID();
                }
            }
        }

        void ActionTimelinePanel::RenderSelectedEvent(ActorActionEvent& event, bool& changed) noexcept
        {
            const std::string title{ItemLabel(event.item)};
            ImGui::SeparatorText(title.c_str());
            if (BeginFieldTable("##event-row"))
            {
                DrawFrameSpanRows(event.start, event.length, changed);
                EndFieldTable();
            }
            if (const ReflectionInfo* info = ItemReflection(event.item))
            {
                const ValueEditResult fields = DrawReflectedValue(ItemFields(event.item), *info);
                changed |= fields.changed;
            }
            if (ActionScreenShaderInfo* screen = event.item.As<ActionScreenShaderInfo>())
            {
                DrawScreenParamFields(*screen, changed);
            }
        }

        void ActionTimelinePanel::RenderSelectedRow(EditorController& editor) noexcept
        {
            ActorActionInfo* action = WorkingAction();
            if (action == nullptr || !m_selectedRow.has_value())
            {
                return;
            }
            const std::size_t row = *m_selectedRow;
            bool changed = false;
            if (row < action->events.size())
            {
                RenderSelectedEvent(action->events[row], changed);
                RenderFilterButtons(PreviewItemRef{.name = action->name, .index = row});
                if (ImGui::Button("この事象を消す"))
                {
                    (void)RemoveActionEvent(*action, row);
                    m_selectedRow.reset();
                    m_previewFilter = {};
                    changed = true;
                }
            }
            else
            {
                m_selectedRow.reset();
            }
            if (changed)
            {
                ApplyWorking(editor);
            }
        }
    }
}
