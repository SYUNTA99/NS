#include "NSlib/CoreObject/EntityActor.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/Asset/AnimClip.h"
#include "NSlib/CoreObject/Asset/Effect.h"
#include "NSlib/CoreObject/ClassObjs/Animation.h"
#include "NSlib/CoreObject/ClassObjs/Body.h"
#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"
#include "NSlib/CoreObject/ClassObjs/EffectObj.h"
#include "NSlib/CoreObject/ClassObjs/HitSensor.h"
#include "NSlib/CoreObject/ClassObjs/Model.h"
#include "NSlib/CoreObject/ClassObjs/SoundObj.h"
#include "NSlib/CoreObject/Reflection/ReflectedClassObjs.h"
#include "NSlib/CoreObject/Scene/Scene.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <variant>

namespace NS
{
    NS_REFLECT_BEGIN_IMPL(EntityActor, SceneActor)
    // 保存のキーは改名の前の名前のまま。変えると、今ある .actor とシーンのファイルの部品の行が読めなくなる
    NS_CLASSOBJ(m_actorAction, "ActionTimeline")
    NS_CLASSOBJ(m_body, "Movement")
    NS_CLASSOBJ(m_charaCtrl, "CharaCtrl")
    NS_CLASSOBJ(m_stateMachine, "StateMachine")
    NS_REFLECT_END_IMPL()

    EntityActor::EntityActor() noexcept = default;

    EntityActor::~EntityActor() noexcept = default;
    IStateMachine* EntityActor::GetStateMachine() noexcept
    {
        if (m_stateMachine == nullptr)
        {
            return nullptr;
        }
        return m_stateMachine->Machine();
    }

    const IStateMachine* EntityActor::GetStateMachine() const noexcept
    {
        if (m_stateMachine == nullptr)
        {
            return nullptr;
        }
        return m_stateMachine->Machine();
    }

    void EntityActor::ReloadActions()
    {
        if (!m_actorAction)
        {
            return;
        }
        m_actorAction->ReloadActions(ActorFileName());
        RunActionOutputs();
    }

    namespace
    {
        // action のフレーム 0 に、clip を流すアニメーションの項目がある場合 true。clip が nullptr なら false
        bool PlaysClipAtFirstFrame(const ActorActionInfo& action, const Anim::AnimClip* clip) noexcept
        {
            if (clip == nullptr)
            {
                return false;
            }
            for (const ActorActionEvent& event : action.events)
            {
                const ActionAnimInfo* anim = event.item.As<ActionAnimInfo>();
                if (event.start == 0 && anim != nullptr && anim->clip != nullptr && anim->clip->Clip() == clip)
                {
                    return true;
                }
            }
            return false;
        }

        class AnimSpeedRun final : public ActionItemRun
        {
        public:
            AnimSpeedRun(Animation& animation, Curve speed) : m_animation(animation), m_speed(speed) {}
            void Sample(int frame) override { m_animation.SetActionSpeed(m_speed.Evaluate(static_cast<float>(frame))); }
            [[nodiscard]] const void* Channel() const noexcept override { return &m_animation; }
            void Stop() noexcept override { m_animation.SetActionSpeed(1.0f); }

        private:
            Animation& m_animation;
            Curve m_speed;
        };

        class SoundItemRun final : public ActionItemRun
        {
        public:
            SoundItemRun(SoundObj* part, uint32 sound, Curve curve, float volume)
                : m_part(part), m_sound(sound), m_curve(curve), m_volume(volume)
            {
            }
            void Sample(int frame) override
            {
                if (m_curve.count != 0)
                {
                    m_part->SetVolume(m_sound, m_volume * m_curve.Evaluate(static_cast<float>(frame)));
                }
            }
            void Stop() noexcept override { m_part->Stop(m_sound); }
            void Finish() noexcept override {}

        private:
            SoundObj* m_part;
            uint32 m_sound;
            Curve m_curve;
            float m_volume;
        };

        class EffectItemRun final : public ActionItemRun
        {
        public:
            EffectItemRun(const SceneActor* actor, uint32 id, ActionEffectInfo info, ActionPlayParams params)
                : m_actor(actor), m_id(id), m_info(std::move(info)), m_params(std::move(params)),
                  m_startPosition(m_params.origin.value_or(actor->TransformObj().Position()))
            {
            }
            void Sample(int elapsedFrame) override
            {
                Vector3 position = m_startPosition;
                Quaternion rotation = Quaternion::Identity;
                if (m_info.follow)
                {
                    position = m_actor->TransformObj().Position();
                    rotation = m_actor->TransformObj().Rotation();
                }
                if (m_params.normal && HasPositiveMagnitude(*m_params.normal))
                {
                    rotation = TurnNormalTo(NormalizedOr(*m_params.normal, Vector3{}));
                }
                else if (m_params.direction && HasPositiveMagnitude(*m_params.direction))
                {
                    rotation = TurnUpTo(NormalizedOr(*m_params.direction, Vector3{}));
                }
                const float scale = m_info.scaleCurve.count == 0
                                        ? m_params.scale
                                        : m_params.scale * m_info.scaleCurve.Evaluate(static_cast<float>(elapsedFrame));
                m_actor->GetEffect()->SetTransform(m_id, position + Vector3::Transform(m_info.offset, rotation),
                                                   rotation, UniformScale(scale));
                if (elapsedFrame == 0 && m_info.writeDynamicInput)
                {
                    m_actor->GetEffect()->SetDynamicInput(m_id, 0, m_info.dynamicInput * m_params.scale);
                }
            }
            void Stop() noexcept override { m_actor->GetEffect()->Stop(m_id); }
            void Finish() noexcept override
            {
                if (m_info.stopRootAtEnd || m_info.follow)
                {
                    m_actor->GetEffect()->StopRoot(m_id);
                }
            }

        private:
            const SceneActor* m_actor;
            uint32 m_id;
            ActionEffectInfo m_info;
            ActionPlayParams m_params;
            Vector3 m_startPosition;
        };

        class PadItemRun final : public ActionItemRun
        {
        public:
            PadItemRun(PadRumbleDirector* director, uint32 id) : m_director(director), m_id(id) {}
            void Sample(int) override {}
            void Stop() noexcept override { m_director->Stop(m_id); }

        private:
            PadRumbleDirector* m_director;
            uint32 m_id;
        };

        class ActionCameraModifier final : public CameraModifier
        {
        public:
            ActionCameraModifier(const SceneActor& actor, const void* tag) : m_tag(tag) { SetRequester(&actor); }
            [[nodiscard]] const void* Kind() const noexcept override { return m_tag; }
            [[nodiscard]] int Order() const noexcept override { return k_CameraShakeOrder; }
            [[nodiscard]] bool IsFinished() const noexcept override { return false; }

            void Modify(CameraPose& pose, const CameraAxes& axes) const noexcept override
            {
                const Vector3 forward = NormalizedOr(pose.target - pose.position, Vector3{});
                const Vector3 offset = axes.right * position.x + axes.up * position.y + forward * position.z;
                pose.position += offset;
                pose.target += offset;
                if (HasPositiveMagnitude(angles))
                {
                    ApplyCameraAngles(pose, axes, angles);
                }
                if (fov != 0.0f)
                {
                    pose.fovY.value = std::clamp(pose.fovY.value + DegreesToRadians(fov),
                                                DegreesToRadians(1.0f), DegreesToRadians(179.0f));
                }
            }

            Vector3 position{};
            Vector3 angles{};
            float fov = 0.0f;

        private:
            const void* m_tag;
        };

        class CameraItemRun final : public ActionItemRun
        {
        public:
            CameraItemRun(CameraManager& camera, const SceneActor& actor, const ActionCameraInfo& info,
                          const ActionPlayParams& params)
                : m_camera(camera), m_actor(actor), m_info(info), m_params(params)
            {
                (void)m_camera.AddModifier(std::make_unique<ActionCameraModifier>(actor, this), &actor);
            }

            void Sample(int frame) override
            {
                ActionCameraModifier* modifier = m_camera.FindModifierOf<ActionCameraModifier>(&m_actor, this);
                if (modifier == nullptr)
                {
                    return;
                }
                const auto evaluate = [&](const Curve& curve) {
                    const float value = curve.count == 0 ? 0.0f : curve.Evaluate(static_cast<float>(frame)) * m_params.scale;
                    return std::isfinite(value) ? value : 0.0f;
                };
                modifier->fov = evaluate(m_info.fovOffset);
                modifier->position = {evaluate(m_info.positionRight), evaluate(m_info.positionUp),
                                      evaluate(m_info.positionForward)};
                modifier->angles = {evaluate(m_info.rotationYaw), evaluate(m_info.rotationPitch),
                                    evaluate(m_info.rotationRoll)};
                const float amplitude = evaluate(m_info.shakeAmplitude) * m_camera.ShakeScale();
                const float time = !std::isfinite(m_info.frequency) ? 0.0f
                    : static_cast<float>(frame) * OS::FrameTimer::FixedDelta() * std::clamp(m_info.frequency, 0.0f, 120.0f);
                modifier->angles += amplitude * Vector3{ValueNoise1D(time, m_params.seed),
                                                       ValueNoise1D(time, m_params.seed + 1u),
                                                       ValueNoise1D(time, m_params.seed + 2u)};
            }

            void Stop() noexcept override { m_camera.RemoveModifiersOf(&m_actor, this); }

        private:
            CameraManager& m_camera;
            const SceneActor& m_actor;
            const ActionCameraInfo m_info;
            const ActionPlayParams m_params;
        };

        // 動作の項目 1 つを、持ち主の部品と場面の管理クラスへ頼む
        struct ActionItemRunner
        {
            EntityActor& actor;
            int length = 0; // 項目の長さ (フレーム数)
            ActionPlayParams params;
            std::string_view name;
            bool independent = false;
            bool sampleAfterBody = false;

            template <class Info> [[nodiscard]] bool TryRun(const ActionItem& item) const
            {
                const Info* info = item.As<Info>();
                if (info == nullptr)
                {
                    return false;
                }
                (*this)(*info);
                return true;
            }

            void operator()(const ActionItem& item) const
            {
                if (TryRun<ActionAnimInfo>(item) || TryRun<ActionSoundInfo>(item) || TryRun<ActionEffectInfo>(item) ||
                    TryRun<ActionPadInfo>(item) || TryRun<ActionCameraInfo>(item))
                {
                    return;
                }
                actor.ActorActionClassObj()->AddRun(
                    name, length, item.Start(ActionItemStart{.actor = &actor, .params = params, .length = length}),
                    sampleAfterBody);
            }

            void operator()(const ActionAnimInfo& anim) const
            {
                Animation* animation = actor.AnimationClassObj();
                if (animation == nullptr || anim.clip == nullptr || anim.clip->Clip() == nullptr)
                {
                    return;
                }
                animation->SetLooping(anim.looping);
                animation->Play(anim.clip->Clip(), anim.blendSeconds);
                // 空のカーブを持つ次のクリップも、前の項目の速度カーブを引き継がない
                if (anim.speed.count != 0)
                {
                    actor.ActorActionClassObj()->AddRun(name, length, std::make_unique<AnimSpeedRun>(*animation, anim.speed));
                }
                else
                {
                    actor.ActorActionClassObj()->StopChannel(animation);
                }
            }

            void operator()(const ActionSoundInfo& sound) const
            {
                const float volume = sound.volume * params.scale;
                const float initial = sound.volumeCurve.count == 0 ? volume : volume * sound.volumeCurve.Evaluate(0.0f);
                SoundObj* part = actor.GetSound();
                if (part == nullptr)
                {
                    return;
                }
                uint32 id = 0;
                if (sound.positional)
                {
                    id = part->PlayAt(sound.sound, params.origin.value_or(actor.TransformObj().Position()), initial, false);
                }
                else
                {
                    id = part->Play(sound.sound, initial, false);
                }
                if (id != 0)
                {
                    if (sound.pitch != 0.0f)
                    {
                        part->SetPitch(id, sound.pitch);
                    }
                    actor.ActorActionClassObj()->AddRun(name, length,
                        std::make_unique<SoundItemRun>(part, id, sound.volumeCurve, volume));
                }
            }

            void operator()(const ActionEffectInfo& effect) const
            {
                EffectObj* part = actor.GetEffect();
                if (part == nullptr)
                {
                    return;
                }
                const uint32 id = part->Play(effect.effect, params.origin.value_or(actor.TransformObj().Position()));
                if (id != 0)
                {
                    actor.ActorActionClassObj()->AddRun(name, length,
                        std::make_unique<EffectItemRun>(&actor, id, effect, params));
                }
            }

            void operator()(const ActionPadInfo& pad) const
            {
                Scene* scene = actor.OwningScene();
                if (scene == nullptr)
                {
                    return;
                }
                const PadRumbleDesc vibration{.left = pad.left, .right = pad.right, .frames = length};
                if (independent)
                {
                    PadRumbleDirector& director = scene->PadRumble();
                    if (!pad.layered && length > 0)
                    {
                        director.Stop(&actor);
                    }
                    const uint32 id = director.Add(&actor, PadRumbleDesc{.left = pad.left.Scaled(params.scale),
                                                                        .right = pad.right.Scaled(params.scale),
                                                                        .frames = length});
                    if (id != 0)
                    {
                        actor.ActorActionClassObj()->AddRun(name, length, std::make_unique<PadItemRun>(&director, id));
                    }
                    return;
                }
                if (pad.layered)
                {
                    scene->PadRumble().Blend(&actor, vibration);
                    return;
                }
                scene->PadRumble().Start(&actor, vibration);
            }

            void operator()(const ActionCameraInfo& camera) const
            {
                NS_ASSERT(Scene, actor.OwningScene() != nullptr, "動作のカメラの項目: シーンに居ないアクターで始めた");
                CameraManager* manager = actor.OwningScene()->GetCameraManager();
                if (camera.HasCurves())
                {
                    actor.ActorActionClassObj()->AddRun(name, length,
                        std::make_unique<CameraItemRun>(*manager, actor, camera, params));
                }
                if (camera.yawDegrees == 0.0f && camera.pitchDegrees == 0.0f && camera.rollDegrees == 0.0f &&
                    camera.kickDegrees == 0.0f && camera.HasCurves())
                {
                    return;
                }
                CameraTraumaDesc desc;
                desc.trauma = camera.trauma * params.scale;
                desc.shape = {camera.yawDegrees, camera.pitchDegrees, camera.rollDegrees,
                              camera.frequency, camera.decayPerSecond, camera.exponent};
                desc.seed = params.seed;
                desc.kick.degrees = camera.kickDegrees;
                desc.kick.peakFrames = camera.kickPeakFrames;
                if (params.direction)
                {
                    const Vector3 forward = manager->ForwardHorizontal();
                    const Vector3 right{forward.z, 0.0f, -forward.x};
                    desc.kick.direction = {-Dot(*params.direction, right), -params.direction->y};
                }
                if (!manager->AddTrauma(desc, &actor))
                {
                    NS_LOG_WARN(Scene, "動作のカメラの揺れのトラウマ {} が壊れていて、揺らさなかった", camera.trauma);
                }
            }

        };
    } // namespace

    void EntityActor::RequestHitStop(int frames) noexcept { m_hitStopFrames = std::max(m_hitStopFrames, frames); }

    void EntityActor::OverrideHitStop(int frames) noexcept
    {
        NS_ASSERT(Scene, frames >= 0, "OverrideHitStop: 止めの長さ {} が負", frames);
        m_hitStopFrames = std::max(frames, 0);
    }

    bool EntityActor::StartAction(std::string_view name)
    {
        if (m_automaticActionsSuspended)
        {
            return false;
        }
        if (!m_actorAction)
        {
            NS_LOG_WARN(Scene, "{} は ActorAction を持たないので、動作 {} を始めなかった", ClassName(), name);
            return false;
        }
        if (!m_actorAction->Start(name))
        {
            NS_LOG_WARN(Scene, ".actor {} に動作 {} が無いので、始めなかった", ActorFileName(), name);
            return false;
        }
        // 次の Update まで待つと、フレーム 0 のクリップの切り替えが 1 フレーム遅れる
        AdvanceAction();
        // フレーム 0 の項目がクリップを替えるので、当てた後のクリップに結ぶ。自分のフレーム 0 にそのクリップの
        // 項目が無い動作は、ほかの動作が流したクリップに結ばず、固定フレームで進める
        ActionClock clock = CurrentActionClock();
        if (!PlaysClipAtFirstFrame(*m_actorAction->CurrentAction(), clock.clip))
        {
            clock.clip = nullptr;
        }
        m_actorAction->BindClip(clock);
        m_startedActionThisStep = true;
        return true;
    }

    bool EntityActor::StartStateAction(std::string_view name)
    {
        if (m_automaticActionsSuspended)
        {
            return false;
        }
        const IStateMachine* machine = GetStateMachine();
        if (!m_actorAction || machine == nullptr)
        {
            NS_LOG_WARN(
                Scene, "{} は ActorAction か状態機械を持たないので、動作 {} を始めなかった", ClassName(), name);
            return false;
        }
        if (!m_actorAction->StartWithState(name, *machine))
        {
            NS_LOG_WARN(Scene, ".actor {} に動作 {} が無いので、始めなかった", ActorFileName(), name);
            return false;
        }
        return true;
    }

    void EntityActor::StopAction()
    {
        if (!m_actorAction)
        {
            return;
        }
        m_actorAction->Stop();
        RunActionOutputs();
    }

    bool EntityActor::StartCue(std::string_view name) { return StartCue(name, {}); }

    void EntityActor::SuspendAutomaticActions()
    {
        m_automaticActionsSuspended = true;
        StopAction();
    }

    bool EntityActor::StartCue(std::string_view name, ActionPlayParams params)
    {
        if (!m_actorAction || !IsFinite(params.scale) || params.scale < 0.0f ||
            !m_actorAction->StartCue(name, std::move(params)))
        {
            return false;
        }
        RequestHitStop(m_actorAction->FindCue(name)->hitStopFrames);
        ApplyActionSensorChanges();
        RunCueItems();
        return true;
    }

    void EntityActor::StopAction(std::string_view name)
    {
        if (m_actorAction)
        {
            m_actorAction->Stop(name);
            ApplyActionSensorChanges();
        }
    }

    void EntityActor::StopCue(std::string_view name)
    {
        if (m_actorAction)
        {
            m_actorAction->StopCue(name);
            ApplyActionSensorChanges();
        }
    }

    void EntityActor::StopAllActions()
    {
        if (m_actorAction)
        {
            m_actorAction->StopAll();
            RunActionOutputs();
        }
    }

    bool EntityActor::RunActionItemAt(std::string_view name, std::size_t itemIndex)
    {
        return RunActionItemAt(name, itemIndex, {});
    }

    bool EntityActor::RunActionItemAt(std::string_view name, std::size_t itemIndex, const ActionPlayParams& params)
    {
        const ActorActionInfo* action = m_actorAction ? m_actorAction->FindEntry(name) : nullptr;
        if (action == nullptr || itemIndex >= action->events.size())
        {
            return false;
        }
        const ActorActionEvent& event = action->events[itemIndex];
        ActionItemRunner{.actor = *this, .length = event.length, .params = params, .name = name,
                         .independent = true, .sampleAfterBody = true}(event.item);
        return true;
    }

    void EntityActor::RunCueItems()
    {
        for (const StartedCueItem& started : m_actorAction->TakeStartedCueItems())
        {
            ActionItemRunner{.actor = *this,
                             .length = started.event.length,
                             .params = started.params,
                             .name = started.name,
                             .independent = true}(started.event.item);
        }
    }

    void EntityActor::AdvanceAction(bool advanceFixedTime)
    {
        m_actorAction->Advance(CurrentActionClock(), advanceFixedTime);
        RunActionOutputs();
    }

    ActionClock EntityActor::CurrentActionClock() const noexcept
    {
        ActionClock clock{.machine = GetStateMachine()};
        if (m_animation)
        {
            clock.clip = m_animation->CurrentClip();
            clock.clipTime = m_animation->Time();
            clock.clipLoops = m_animation->LoopCount();
        }
        return clock;
    }

    void EntityActor::ApplySensorChange(const ActionSensorChange& change)
    {
        // 入り切りは名前でセンサーを引く。持たないセンサーは .actor の誤りなので知らせて飛ばす
        HitSensor* sensor = nullptr;
        if (m_hitSensors)
        {
            sensor = m_hitSensors->Find(change.sensor);
        }
        if (sensor == nullptr)
        {
            NS_LOG_WARN(Scene,
                        ".actor {} の動作は、{} が持たないセンサー {} を指すので、切り替えなかった",
                        ActorFileName(),
                        ClassName(),
                        change.sensor);
            return;
        }
        sensor->SetActionValidity(change.valid);
    }

    bool EntityActor::RunActionEventsAt(std::string_view name, int frame)
    {
        return RunActionEventsAt(name, frame, {});
    }

    bool EntityActor::RunActionEventsAt(std::string_view name, int frame, const ActionPlayParams& params)
    {
        if (!m_actorAction)
        {
            return false;
        }
        const ActorActionInfo* action = m_actorAction->FindEntry(name);
        if (action == nullptr)
        {
            return false;
        }
        m_actorAction->AdvancePreviewSensors(name, frame);
        ApplyActionSensorChanges();
        for (const ActorActionEvent& event : action->events)
        {
            if (event.start == frame)
            {
                ActionItemRunner{.actor = *this, .length = event.length, .params = params, .name = name,
                                 .independent = true}(event.item);
            }
        }
        return true;
    }

    void EntityActor::ApplyActionSensorChanges()
    {
        for (const ActionSensorChange& change : m_actorAction->TakeSensorChanges())
        {
            ApplySensorChange(change);
        }
    }

    void EntityActor::RunActionOutputs()
    {
        ApplyActionSensorChanges();
        const ActorActionInfo* action = m_actorAction->CurrentAction();
        if (action == nullptr)
        {
            return;
        }
        for (const std::size_t index : m_actorAction->StartedEvents())
        {
            const ActorActionEvent& event = action->events[index];
            ActionItemRunner{.actor = *this, .length = event.length, .name = action->name}(event.item);
        }
    }

    bool EntityActor::IsStopped() const noexcept
    {
        if (m_hitStopFrames > 0)
        {
            return true;
        }
        return SceneActor::IsStopped();
    }

    void EntityActor::ReloadActorFileOnlyValues()
    {
        SceneActor::ReloadActorFileOnlyValues();
        ReloadActions();
    }

    void EntityActor::OnDisappear() noexcept
    {
        if (OwningScene() != nullptr && m_actorAction)
        {
            StopAllActions();
        }
        SceneActor::OnDisappear();
    }

    void EntityActor::OnFixedUpdate()
    {
        AdvanceActionsAndSound();
        // 止めは状態の時計だけを止める。並行再生の演出は固定フレームで進める
        if (!IsStopped())
        {
            StepStateMachine();
        }
        SyncPartsToBody();
        SampleActionsAfterBody();
        CountDownHitStop();
    }

    void EntityActor::AdvanceActionsAndSound()
    {
        m_startedActionThisStep = false;
        if (m_actorAction)
        {
            m_actorAction->AdvanceRuns();
            m_actorAction->AdvanceCues();
            ApplyActionSensorChanges();
            RunCueItems();
        }
        UpdateSound();
    }

    void EntityActor::StepStateMachine()
    {
        // 時計は状態の歩なので、状態を進めたフレームにだけ進める
        // clang-format off
        if (m_stateMachine) { m_stateMachine->Update(OS::FrameTimer::FixedDelta()); }
        if (m_actorAction) { AdvanceAction(!m_startedActionThisStep); }
        // clang-format on
    }

    void EntityActor::SampleActionsAfterBody()
    {
        // clang-format off
        if (m_actorAction) { m_actorAction->SampleAfterBody(); }
        // clang-format on
    }

    void EntityActor::CountDownHitStop() noexcept
    {
        if (m_hitStopFrames > 0)
        {
            --m_hitStopFrames;
        }
    }
} // namespace NS
