#include "Editor/ActionPreviewRun.h"
#include "Editor/EditorActors.h"

#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/ActorList.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/EntityActor.h"

#include <format>
#include <utility>

namespace NS
{
    namespace Ed
    {
        void ActionPreviewRun::Open(ActionPreviewSource source)
        {
            Close();
            m_source = std::move(source);
            m_open = true;
            Rebuild();
        }

        void ActionPreviewRun::Close() noexcept
        {
            m_preview.Clear();
            m_motion = {};
            m_source = {};
            m_error.clear();
            m_open = false;
        }

        void ActionPreviewRun::Rebuild()
        {
            if (m_open)
            {
                m_preview.Reset([this] { return MakeScene(); }, m_source.range);
            }
        }

        void ActionPreviewRun::SetProps(std::vector<PreviewProp> props)
        {
            m_source.props = std::move(props);
            Rebuild();
        }

        void ActionPreviewRun::SetFilter(PreviewItemFilter filter)
        {
            m_source.filter = std::move(filter);
            Rebuild();
        }

        void ActionPreviewRun::ApplyFilter(Scene& scene)
        {
            EntityActor* lead = Cast<EntityActor>(scene.Actors().FindByActorId(m_source.leadActorId));
            if (lead == nullptr || m_source.immediateItem || m_source.filter.IsEmpty())
            {
                return;
            }
            if (ActorAction* actions = lead->ActorActionSubObj())
            {
                actions->SetActions(FilterActions(actions->Actions(), m_source.filter));
            }
        }

        std::string ActionPreviewRun::TargetError(Scene& scene) const
        {
            const PreviewTarget& target = m_source.target;
            if (target.name.empty())
            {
                return {};
            }
            const SceneActor* lead = scene.Actors().FindByActorId(m_source.leadActorId);
            if (lead == nullptr)
            {
                return "再生するアクターがシーンに居ない。直している .actor のアクターをシーンに置く";
            }
            const ActorAction* actions = nullptr;
            if (const EntityActor* entity = Cast<EntityActor>(lead))
            {
                actions = entity->ActorActionSubObj();
            }
            if (actions == nullptr || actions->FindEntry(target.name) == nullptr)
            {
                return std::format("アクターに {} が無い", target.name);
            }
            for (const PreviewEntry& entry : target.additional)
            {
                if (actions->FindEntry(entry.name) == nullptr)
                {
                    return std::format("アクターに {} が無い", entry.name);
                }
            }
            return {};
        }

        std::unique_ptr<Scene> ActionPreviewRun::MakeScene()
        {
            m_error.clear();
            m_motion = {};
            if (!m_source.makeScene)
            {
                m_error = "シーンの作り方を受け取っていない";
                return nullptr;
            }
            std::unique_ptr<Scene> scene = m_source.makeScene();
            if (!scene)
            {
                m_error = "シーンを作れなかった";
                return nullptr;
            }
            scene->GetSceneRenderer()->SetDevice(m_source.device);
            scene->ResetFromJson(m_source.sceneJson);
            if (!PlaceProps(*scene))
            {
                return nullptr;
            }
            m_error = TargetError(*scene);
            if (!m_error.empty())
            {
                return nullptr;
            }
            ApplyFilter(*scene);
            if (!m_source.target.name.empty())
            {
                // TargetError が動作を持つアクターだと確かめてから作る
                EntityActor* lead = Cast<EntityActor>(scene->Actors().FindByActorId(m_source.leadActorId));
                NS_ASSERT(App, lead != nullptr, "ActionPreviewRun: 再生するアクターが動作を持たない");
                if (!m_source.immediateItem && m_source.makeActionMotion != nullptr &&
                    lead->ActorActionSubObj()->FindAction(m_source.target.name) != nullptr)
                {
                    m_motion = m_source.makeActionMotion(*lead, m_source.target.name);
                }
                if (!m_motion.step || !m_motion.gameplayStartsAction)
                {
                    lead->SuspendAutomaticActions();
                }
            }
            // 音の装置を渡す前に始めるので、シーンの派生が始める曲は音を出さない
            scene->StartPlay();
            scene->SetSimulationEnabled(true);
            if (m_motion.ready)
            {
                // 出現直後は接地をまだ判定していない
                constexpr int MAX_SETUP_STEPS = 60;
                for (int i = 0; ; ++i)
                {
                    const SceneActor* lead = scene->Actors().FindByActorId(m_source.leadActorId);
                    if (lead != nullptr && m_motion.ready(*lead))
                    {
                        break;
                    }
                    if (lead == nullptr || i == MAX_SETUP_STEPS)
                    {
                        m_error = "動作をプレビューするには、対象アクターを地面の近くに置いてください";
                        return nullptr;
                    }
                    scene->OnUpdate();
                }
            }
            scene->SetAudioDevice(m_source.audio);
            return scene;
        }

        bool ActionPreviewRun::PlaceProps(Scene& scene)
        {
            m_firstPropId = NO_ACTOR_ID;
            if (m_source.props.empty())
            {
                return true;
            }
            const SceneActor* lead = scene.Actors().FindByActorId(m_source.leadActorId);
            if (lead == nullptr)
            {
                m_error = "仮の物を置く基準のアクターがシーンに居ない。直している .actor のアクターをシーンに置く";
                return false;
            }
            const Vector3 leadPosition = lead->Transform().Position();
            m_firstPropId = scene.Actors().NextActorId();
            for (const PreviewProp& prop : m_source.props)
            {
                if (prop.actorFile.empty())
                {
                    m_error = "仮の物の .actor の名前が空";
                    return false;
                }
                nlohmann::json placement = MakeActorJson();
                SetActorJsonId(placement, scene.Actors().AllocateActorId());
                SetActorJsonFile(placement, prop.actorFile);
                SetActorJsonPosition(placement, leadPosition + prop.offset);
                SetActorJsonRotation(placement, EulerDegreesToQuaternion(prop.rotationDegrees));
                SetActorJsonScale(placement, prop.scale);
                (void)scene.SpawnFromJson(placement);
            }
            return true;
        }

        void ActionPreviewRun::RunTargetFrame(int step, Scene& scene)
        {
            EntityActor* lead = Cast<EntityActor>(scene.Actors().FindByActorId(m_source.leadActorId));
            if (lead == nullptr)
            {
                return;
            }
            if (m_motion.step)
            {
                m_motion.step(*lead, step - m_source.range.first);
            }
            else
            {
                // ヒットストップは Update の終わりに 1 減るので、毎フレーム頼むと状態機械と体は止まり、アニメーションと項目が進む
                lead->HoldStateAndBody(1);
            }
            if (m_source.immediateItem.has_value())
            {
                return;
            }
            const PreviewTarget& target = m_source.target;
            if (target.name.empty())
            {
                return;
            }
        const ActorAction* actions = lead->ActorActionSubObj();
        if (actions == nullptr)
        {
            return;
        }
            const auto run = [&](std::string_view name, int start)
            {
                if (step < start)
                {
                    return;
                }
            const ActorActionInfo* cue = actions->FindCue(name);
            if (cue != nullptr && step == start)
                {
                lead->RequestHitStop(cue->hitStopFrames);
                }
            (void)lead->RunActionEventsAt(name, step - start, cue != nullptr ? PlayParams(scene, *lead) : ActionPlayParams{});
            };
            if (!m_motion.step || !m_motion.gameplayStartsAction)
            {
                run(target.name, 0);
            }
            for (const PreviewEntry& entry : target.additional)
            {
                run(entry.name, entry.start);
            }
        }

        ActionPlayParams ActionPreviewRun::PlayParams(Scene& scene, const SceneActor& lead) const
        {
            ActionPlayParams params;
            if (!m_source.props.empty())
            {
                if (const SceneActor* prop = scene.Actors().FindByActorId(m_firstPropId))
                {
                    params.origin = prop->Transform().Position();
                    const Vector3 toward = *params.origin - lead.Transform().Position();
                    const float length = toward.Length();
                    if (HasPositiveMagnitude(length))
                    {
                        params.direction = toward / length;
                    }
                }
            }
            return params;
        }

        Scene* ActionPreviewRun::Seek(int frame, bool playingForward)
        {
            if (!m_open)
            {
                return nullptr;
            }
            const std::optional<int> current = m_preview.Frame();
            bool audible = frame == m_source.range.first;
            if (current.has_value())
            {
                audible = frame == *current || (frame > *current && (playingForward || frame == *current + 1));
            }
            TimelineStepFns fns;
            fns.before = [this, audible](int step) {
                Scene& scene = *m_preview.Scene();
                if (!audible)
                {
                    // 作り直した直後のシーンは装置を持つので、進める前に毎回外す
                    scene.SetAudioDevice(nullptr);
                }
                RunTargetFrame(step, scene);
            };
            fns.after = [this](int step, Scene& scene) {
                if (step == m_source.range.first && m_source.immediateItem.has_value())
                {
                    if (EntityActor* lead = Cast<EntityActor>(scene.Actors().FindByActorId(m_source.leadActorId)))
                    {
                        const ActorAction* actions = lead->ActorActionSubObj();
                        const bool isCue = actions != nullptr && actions->FindCue(m_source.target.name) != nullptr;
                        const ActionPlayParams params = isCue ? PlayParams(scene, *lead) : ActionPlayParams{};
                        (void)lead->RunActionItemAt(m_source.target.name, *m_source.immediateItem, params);
                    }
                }
            };
            Scene* scene = m_preview.Seek(frame, fns);
            if (scene != nullptr && !audible)
            {
                scene->SetAudioDevice(m_source.audio);
            }
            return scene;
        }
    }
}
