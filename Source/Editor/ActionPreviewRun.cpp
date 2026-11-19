#include "Editor/ActionPreviewRun.h"

#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/ActorList.h"
#include "NSlib/CoreObject/ClassObjs/HitReaction.h"
#include "NSlib/CoreObject/ClassObjs/HitSensor.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"

#include <format>
#include <span>
#include <utility>

namespace NS
{
    namespace Ed
    {
        namespace
        {
            // actor の最初に作ったセンサー。actor が nullptr かセンサーを持たなければ nullptr
            const HitSensor* FirstSensorOf(const SceneActor* actor)
            {
                if (actor == nullptr || actor->HitSensorsClassObj() == nullptr)
                {
                    return nullptr;
                }
                const std::span<HitSensor* const> sensors = actor->HitSensorsClassObj()->Sensors();
                if (sensors.empty())
                {
                    return nullptr;
                }
                return sensors.front();
            }
        } // namespace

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
            SceneActor* lead = scene.Actors().FindByActorId(m_source.leadActorId);
            if (lead == nullptr || m_source.filter.IsEmpty())
            {
                return;
            }
            if (ActorAction* actions = lead->ActorActionClassObj())
            {
                actions->SetActions(FilterActions(actions->Actions(), m_source.filter));
            }
            if (HitReaction* reaction = lead->HitReactionClassObj())
            {
                reaction->SetSets(FilterSets(reaction->Sets(), m_source.filter));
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
            if (!target.isSet)
            {
                if (lead->ActorActionClassObj() == nullptr ||
                    lead->ActorActionClassObj()->FindAction(target.name) == nullptr)
                {
                    return std::format("アクターに動作 {} が無い", target.name);
                }
                return {};
            }
            if (lead->HitReactionClassObj() == nullptr || lead->HitReactionClassObj()->FindSet(target.name) == nullptr)
            {
                return std::format("アクターに束 {} が無い", target.name);
            }
            if (FirstSensorOf(lead) == nullptr)
            {
                return "アクターがセンサーを持たないので、束を始められない";
            }
            return {};
        }

        std::unique_ptr<Scene> ActionPreviewRun::MakeScene()
        {
            m_error.clear();
            if (!m_source.makeScene)
            {
                m_error = "シーンの作り方を受け取っていない";
                return nullptr;
            }
            // 仮の物は写しのコピーに足す。持っている写しは次に作り直す時もそのまま使う
            nlohmann::json sceneJson = m_source.sceneJson;
            if (!AddPropsToScene(sceneJson, m_source.leadActorId, m_source.props, m_error))
            {
                return nullptr;
            }
            std::unique_ptr<Scene> scene = m_source.makeScene();
            if (!scene)
            {
                m_error = "シーンを作れなかった";
                return nullptr;
            }
            scene->GetSceneRenderer()->SetDevice(m_source.device);
            scene->ResetFromJson(std::move(sceneJson));
            m_error = TargetError(*scene);
            if (!m_error.empty())
            {
                return nullptr;
            }
            ApplyFilter(*scene);
            // 音の装置を渡す前に始めるので、シーンの派生が始める曲は音を出さない。効果音は後から鳴る
            scene->StartPlay();
            scene->SetAudioDevice(m_source.audio);
            scene->SetSimulationEnabled(true);
            return scene;
        }

        void ActionPreviewRun::RunTargetFrame(int step, Scene& scene)
        {
            SceneActor* lead = scene.Actors().FindByActorId(m_source.leadActorId);
            if (lead == nullptr)
            {
                return;
            }
            // 止めは Update の終わりに 1 減るので、進める前に毎回頼むと止まったままになる
            lead->RequestHitStop(1);
            const PreviewTarget& target = m_source.target;
            if (target.name.empty())
            {
                return;
            }
            if (!target.isSet)
            {
                // 動作があるかは MakeScene が確かめた
                (void)lead->RunActionEventsAt(target.name, step);
                return;
            }
            if (step != m_source.range.first)
            {
                return;
            }
            const HitSensor* self = FirstSensorOf(lead);
            const HitSensor* other = nullptr;
            if (!m_source.props.empty())
            {
                // AddPropsToScene は、足す前の空いている id を最初の仮の物に付ける
                other = FirstSensorOf(scene.Actors().FindByActorId(NextFreeActorId(m_source.sceneJson)));
            }
            if (other == nullptr)
            {
                other = self;
            }
            // 束とセンサーがあるかは MakeScene が確かめた
            (void)lead->StartHitReaction(target.name, lead->TransformObj().Position(), self, other);
        }

        Scene* ActionPreviewRun::Seek(int frame)
        {
            if (!m_open)
            {
                return nullptr;
            }
            const std::optional<int> current = m_preview.Frame();
            bool single = frame == m_source.range.first;
            if (current.has_value())
            {
                single = frame == *current + 1 || frame == *current;
            }
            TimelineStepFns fns;
            fns.before = [this, single](int step) {
                Scene& scene = *m_preview.Scene();
                if (!single)
                {
                    // 作り直した直後のシーンは装置を持つので、進める前に毎回外す
                    scene.SetAudioDevice(nullptr);
                }
                RunTargetFrame(step, scene);
            };
            Scene* scene = m_preview.Seek(frame, fns);
            if (scene != nullptr && !single)
            {
                scene->SetAudioDevice(m_source.audio);
            }
            return scene;
        }
    } // namespace Ed
} // namespace NS
