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
#include "NSlib/CoreObject/ClassObjs/HitSensor.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/ItemVariant.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/Gfx/D3DDevice.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <functional>
#include <limits>
#include <optional>
#include <span>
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
            // 下見で、アクションの最後のフレームの後ろに足すフレーム数。最後に始まった音とエフェクトが
            // 続く間を見るために、帯の終わりで下見を止めない
            constexpr int k_PreviewTailFrames = 60;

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

            std::string SensorLabel(const ActionSensorEvent& sensor)
            {
                if (sensor.valid)
                {
                    return sensor.sensor + " を入れる";
                }
                return sensor.sensor + " を外す";
            }

            // 直している .actor actorFile を元に持つ actor のセンサー。作った順
            // actor が nullptr か別の .actor を指す時は空。窓は選びを外しても前の .actor の動作を出し続けるので、
            // 別のクラスのセンサーの名前を入り切りに書かない
            std::span<HitSensor* const> SensorsOf(const SceneActor* actor, const std::string& actorFile)
            {
                if (actor == nullptr || actor->HitSensorsClassObj() == nullptr ||
                    ActorFileToWrite(actor, FieldDestination::ActorFile) != actorFile)
                {
                    return {};
                }
                return actor->HitSensorsClassObj()->Sensors();
            }

            // 下見で動作と束を再生する、actorFile を元に持つアクターの永続 id。選んでいる物を先に見る。居なければ 0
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

            // 帯の行の名前の頭に、切り替えの状態を付ける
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

            // 選んだ行の「これだけ」「切る」「全部に戻す」を描く。押した時だけ、変えた後の切り替えを返す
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

            // 表の 1 行を描く。outRemove は「消す」を押した時だけ真にする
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
        } // namespace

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
            // 下見の絞り込みは項目の名前で指す。別の .actor へ持ち越さない
            m_previewFilter = {};
            LoadProps(m_actorFile);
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

        void ActionTimelinePanel::LoadProps(const std::string& name)
        {
            const std::string& directory = m_previewEnvironment.propsDirectory;
            if (name.empty() || directory.empty() || m_props.contains(name))
            {
                return;
            }
            const std::string path = PreviewPropsPath(directory, name);
            if (!OS::FileSystem::Exists(path))
            {
                return;
            }
            std::string error;
            std::optional<std::vector<PreviewProp>> props = LoadPreviewProps(path, error);
            if (!props.has_value())
            {
                // 壊れたファイルを空の並びで上書きしないように、保存を断る印を残す
                m_propsUnreadable.insert(name);
                m_status = std::format("下見の仮の物を読めなかった: {}", error);
                return;
            }
            m_props[name] = std::move(*props);
        }

        const std::vector<PreviewProp>& ActionTimelinePanel::PreviewProps() const noexcept
        {
            static const std::vector<PreviewProp> s_none;
            const std::map<std::string, std::vector<PreviewProp>, std::less<>>::const_iterator found =
                m_props.find(m_actorFile);
            if (found == m_props.end())
            {
                return s_none;
            }
            return found->second;
        }

        bool ActionTimelinePanel::SaveProps()
        {
            const std::string& directory = m_previewEnvironment.propsDirectory;
            std::string failed;
            std::size_t written = 0;
            const std::set<std::string, std::less<>> names = m_propsDirty;
            for (const std::string& name : names)
            {
                if (!directory.empty() && !m_propsUnreadable.contains(name) &&
                    SavePreviewProps(PreviewPropsPath(directory, name), m_props[name]))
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
                m_status += std::format(" / 下見の仮の物を書けなかった:{}", failed);
                return false;
            }
            if (written > 0)
            {
                m_status += std::format(" / 下見の仮の物を {} 個書いた", written);
            }
            return true;
        }

        bool ActionTimelinePanel::SaveAll() noexcept
        {
            const bool actorFilesSaved = SaveActorFiles();
            const bool propsSaved = SaveProps();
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
                m_status = "下見を開けなかった (プレイ中か、シーンの作り方を受け取っていない)";
                return false;
            }
            PreviewTarget target = CurrentPreviewTarget();
            if (target.name.empty())
            {
                m_status = "下見を開けなかった (再生するアクションが無い)";
                return false;
            }
            m_previewTarget = target;
            m_previewItem = immediateItem;
            if (immediateItem)
            {
                target.additional.clear();
            }
            m_previewRange = TargetRange(target.additional);
            m_previewRange.last = std::min(m_previewRange.last, std::numeric_limits<int>::max() - k_PreviewTailFrames)
                                  + k_PreviewTailFrames;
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
                m_status = std::format("下見のシーンを作れなかった: {}", m_previewRun.Error());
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

        void ActionTimelinePanel::StepPreviewFrame()
        {
            PausePreview();
            if (m_playback.frame < m_previewRange.last)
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
            // 下見は開いた時の編集中のシーンの写しなので、プレイに入った後と別のレベルでは出さない
            if (!editor.IsSceneEditable() || editor.Editor().CurrentLevelName() != m_previewLevel)
            {
                ClosePreview();
                return;
            }
            // 帯で別のアクションを選んだら、選んだ物の下見にする
            if (!(CurrentPreviewTarget() == m_previewTarget))
            {
                (void)OpenPreview(editor);
                return;
            }
            // 開始直後の描画間隔には、下見のシーンを読み込んだ時間も含まれる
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
            // .actor を開いていない間は、仮の物を置く基準のアクターも保存先も無い
            if (m_actorFile.empty())
            {
                return;
            }
            std::vector<PreviewProp>& stored = m_props[m_actorFile];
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
            ImGui::SeparatorText("下見の仮の物");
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
            if (ImGui::Button("仮の物を足す"))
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
                                  "下見のシーンにだけ置くアクター。位置は、直している .actor の"
                                  "アクターの位置からのずれ。編集中のシーンには足されない。"
                                  "最初の仮の物は、出来事の演出に発生位置と向きを渡す");
            if (changed)
            {
                SetPreviewProps(std::move(props));
            }
        }

        void ActionTimelinePanel::RenderPreviewButtons(EditorController& editor)
        {
            ImGui::SeparatorText("下見");
            if (ImGui::Button("全部再生"))
            {
                m_previewFilter = {};
                m_playback = {};
                if (OpenPreview(editor))
                {
                    PlayPreviewFromStart();
                }
            }
            ImGui::SetItemTooltip("タイムライン上の動作・演出を頭から再生する");
            ImGui::SameLine();
            if (!m_previewRun.IsOpen())
            {
                if (!m_previewFilter.IsEmpty() && ImGui::Button("絞り込みを再生"))
                {
                    m_playback = {};
                    if (OpenPreview(editor))
                    {
                        PlayPreviewFromStart();
                    }
                }
                if (!m_previewFilter.IsEmpty())
                {
                    ImGui::SameLine();
                }
                if (ImGui::Button("下見を開く"))
                {
                    (void)OpenPreview(editor);
                }
                ImGui::SetItemTooltip("%s", "再生せずに、帯の線のフレームで止めて開く");
                return;
            }
            if (ImGui::Button("頭から再生"))
            {
                PlayPreviewFromStart();
            }
            ImGui::SameLine();
            if (m_playback.playing)
            {
                if (ImGui::Button("一時停止"))
                {
                    PausePreview();
                }
            }
            else if (ImGui::Button("続きを再生"))
            {
                m_playback.playing = true;
            }
            ImGui::SameLine();
            if (ImGui::Button("1 フレーム送り"))
            {
                StepPreviewFrame();
            }
            ImGui::SameLine();
            if (ImGui::Button("頭へ戻す"))
            {
                RewindPreview();
            }
            ImGui::SameLine();
            if (ImGui::Button("下見を閉じる"))
            {
                ClosePreview();
                return;
            }
            ImGui::SameLine();
            ImGui::Text("フレーム %d / %d", m_playback.frame, m_previewRange.last);
        }

        void ActionTimelinePanel::RenderPreviewImage() noexcept
        {
            TimelinePreview* preview = Preview();
            if (preview == nullptr || m_previewEnvironment.device == nullptr)
            {
                return;
            }
            ImGui::SeparatorText("下見映像");
            const float width = std::min(ImGui::GetContentRegionAvail().x, 480.0f);
            if (width < 8.0f)
            {
                return;
            }
            const ImVec2 size{width, width * (9.0f / 16.0f)};
            if (!ImGui::IsRectVisible(size))
            {
                ImGui::Dummy(size);
                return;
            }
            if (!m_previewImage)
            {
                m_previewImage = Gfx::D3DRenderTarget::Create({480, 270});
            }
            if (m_previewImage->IsValid() && preview->RenderView(SceneView{m_previewImage.get()}))
            {
                m_previewEnvironment.device->BindBackbuffer();
                ImGui::Image(static_cast<ImTextureID>(reinterpret_cast<uintptr>(m_previewImage->UiTextureHandle())), size);
            }
            else
            {
                ImGui::TextUnformatted("下見映像を表示できません");
            }
        }

        void ActionTimelinePanel::RenderPreviewEntries()
        {
            const ActorActionInfo* main = EditingAction();
            const auto additionalCount = std::ranges::count_if(m_previewEntries, [main](const PreviewEntry& entry) {
                return entry.name != main->name;
            });
            const std::string count = additionalCount == 0 ? "追加する項目を選ぶ" : std::format("{} 件を追加", additionalCount);
            ImGui::SetNextItemWidth(190.0f);
            if (ImGui::BeginCombo("タイムラインに追加", count.c_str()))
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
        }

        void ActionTimelinePanel::Render(EditorController& editor) noexcept
        {
            const bool playMode = editor.CurrentMode() == EditorController::Mode::Play;
            if (ImGui::Begin(k_PanelActionTimeline))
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
                        const bool showImage = Preview() != nullptr && m_previewEnvironment.device != nullptr;
                        if (showImage && ImGui::GetContentRegionAvail().x >= 650.0f &&
                            ImGui::BeginTable("##timeline-preview", 2, ImGuiTableFlags_SizingStretchProp))
                        {
                            ImGui::TableSetupColumn("タイムライン", ImGuiTableColumnFlags_WidthStretch, 2.0f);
                            ImGui::TableSetupColumn("下見映像", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                            ImGui::TableNextColumn();
                            RenderBands(editor);
                            RenderSelectedRow(editor);
                            ImGui::TableNextColumn();
                            RenderPreviewImage();
                            ImGui::EndTable();
                        }
                        else
                        {
                            RenderPreviewImage();
                            RenderBands(editor);
                            RenderSelectedRow(editor);
                        }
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
                    ImGui::TextColored(k_OverriddenFieldColor,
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
            RenderAddButtons(editor);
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
                // 動作だけをファイルの中身へ戻す。書けずに再試行を待つ欄の編集は文書に残す
                // 読めないファイルは ReadActorFileAt が ERROR を出している。戻す先が無いので未保存のまま残す
                const std::optional<nlohmann::json> saved =
                    ReadActorFileAt(OS::FileSystem::Combine(library.Directory(), name + ".actor"));
                const nlohmann::json* current = library.Find(name);
                // 外で変更されたファイルの動作だけを文書へ混ぜない。外の変更は起動し直して読む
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
                    if (ActorFileToWrite(actor, FieldDestination::ActorFile) == name)
                    {
                        actor->ReloadActions();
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
                ImGui::TextColored(k_OverriddenFieldColor, "保存していない変更がある");
            }
        }

        void ActionTimelinePanel::RenderAddButtons(EditorController& editor) noexcept
        {
            ImGui::BeginDisabled(EditingAction() == nullptr);
            const std::vector<ActionEventInfo>& types = ItemTypes();
            m_addType = std::clamp(m_addType, 0, static_cast<int>(types.size()) - 1);
            ImGui::SetNextItemWidth(160.0f);
            const std::string currentLabel{ItemLabel(types[static_cast<std::size_t>(m_addType)])};
            if (ImGui::BeginCombo("##add-type", currentLabel.c_str()))
            {
                for (std::size_t i = 0; i < types.size(); ++i)
                {
                    const std::string label{ItemLabel(types[i])};
                    if (ImGui::Selectable(label.c_str(), static_cast<int>(i) == m_addType))
                    {
                        m_addType = static_cast<int>(i);
                    }
                }
                ImGui::EndCombo();
            }
            const int clock = std::max(m_playback.frame, 0);
            ImGui::SameLine();
            if (ImGui::Button("再生の位置に足す"))
            {
                if (ActorActionInfo* working = WorkingAction())
                {
                    m_selectedRow = AddActionEvent(*working, types[static_cast<std::size_t>(m_addType)], clock);
                    // 切り替えは事象を並びの番号で指す。足すと番号がずれるので、全部を出すへ戻す
                    m_previewFilter = {};
                    ApplyWorking(editor);
                }
            }
            ImGui::SameLine();
            // 入り切りはセンサーを名前で指す。名前を持たない入り切りは .actor
            // に書けないので、選んだアクターの最初の物を入れる
            const std::span<HitSensor* const> sensors = SensorsOf(editor.SelectedActor(), m_actorFile);
            ImGui::BeginDisabled(sensors.empty());
            if (ImGui::Button("入り切りを足す"))
            {
                if (ActorActionInfo* working = WorkingAction())
                {
                    ActionSensorEvent sensor;
                    sensor.sensor = sensors.front()->Name();
                    sensor.start = clock;
                    working->sensors.push_back(sensor);
                    m_selectedRow = working->events.size() + working->sensors.size() - 1;
                    ApplyWorking(editor);
                }
            }
            ImGui::EndDisabled();
            ImGui::EndDisabled();
        }

        void ActionTimelinePanel::FollowBandSeek(bool moved)
        {
            if (moved && m_previewRun.IsOpen())
            {
                PausePreview();
                SeekPreview();
            }
        }

        void ActionTimelinePanel::RenderBands(EditorController& editor) noexcept
        {
            const ActorActionInfo* action = EditingAction();
            if (action == nullptr)
            {
                return;
            }
            ImGui::SeparatorText("タイムライン");
            RenderPreviewEntries();
            TimelineFrameRange range = TargetRange(m_previewEntries);
            const bool previewOpen = m_previewRun.IsOpen();
            if (previewOpen)
            {
                range.last = std::max(range.last, m_previewRange.last);
            }
            // 動作を替えて範囲が縮んでも、線を帯の中に置く
            const TimelineFrameRange seekRange = previewOpen ? m_previewRange : range;
            m_playback.Seek(m_playback.frame, seekRange);
            ImGui::SameLine();
            ImGui::Text("%d F", m_playback.frame);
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
                for (const ActionSensorEvent& sensor : entry.sensors)
                {
                    rows.push_back({.label = "    " + SensorLabel(sensor), .start = atOffset(sensor.start),
                                    .length = sensor.length, .behavior = behavior, .parent = header});
                }
                if (cue && entry.hitStopFrames > 0)
                {
                    rows.push_back({.label = "    ヒットストップ", .start = offset, .length = entry.hitStopFrames,
                                    .behavior = TimelineRowBehavior::Display, .parent = header});
                }
            };
            appendGroup(*action, 0, true);
            const std::size_t editableCount = action->events.size() + action->sensors.size();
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
                ++*selected; // 先頭は編集中の動作・演出の帯
            }
            m_rowControls.previewEnabled = editor.IsSceneEditable();
            FollowBandSeek(DrawTimelineRows(rows, range, m_playback, selected, true, 0.0f, {},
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
                else
                {
                    ActionSensorEvent& sensor = working->sensors[row - working->events.size()];
                    sensor.start = span.start;
                    sensor.length = span.length;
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

            void DrawBoolComboRow(
                const char* label, const char* id, bool& flag, const char* items, bool& changed) noexcept
            {
                FieldRow(label);
                int index = 0;
                if (flag)
                {
                    index = 1;
                }
                if (ImGui::Combo(id, &index, items))
                {
                    flag = index == 1;
                    changed = true;
                }
            }
        } // namespace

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

        void ActionTimelinePanel::RenderSelectedSensor(const SceneActor* selected,
                                                       ActionSensorEvent& sensor,
                                                       bool& changed) noexcept
        {
            ImGui::SeparatorText("センサーの入り切り");
            if (BeginFieldTable("##event-row"))
            {
                // 選べるのは選んだアクターが持つ名前だけ。打った名前の写しを持たない
                FieldRow("センサー");
                if (ImGui::BeginCombo("##sensor", sensor.sensor.c_str()))
                {
                    for (const HitSensor* choice : SensorsOf(selected, m_actorFile))
                    {
                        const std::string& name = choice->Name();
                        if (ImGui::Selectable(name.c_str(), name == sensor.sensor))
                        {
                            sensor.sensor = name;
                            changed = true;
                        }
                    }
                    ImGui::EndCombo();
                }
                DrawBoolComboRow("長さの間", "##valid", sensor.valid, "外す\0入れる\0", changed);
                DrawFrameSpanRows(sensor.start, sensor.length, changed);
                EndFieldTable();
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
                    // 切り替えは事象を並びの番号で指す。消すと番号がずれるので、全部を出すへ戻す
                    m_previewFilter = {};
                    changed = true;
                }
            }
            else if (row - action->events.size() < action->sensors.size())
            {
                const std::size_t sensorRow = row - action->events.size();
                RenderSelectedSensor(editor.SelectedActor(), action->sensors[sensorRow], changed);
                if (ImGui::Button("この入り切りを消す"))
                {
                    action->sensors.erase(action->sensors.begin() + static_cast<std::ptrdiff_t>(sensorRow));
                    m_selectedRow.reset();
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
    } // namespace Ed
} // namespace NS
