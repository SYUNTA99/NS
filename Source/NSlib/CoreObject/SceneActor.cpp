#include "NSlib/CoreObject/SceneActor.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/ActorInitInfo.h"
#include "NSlib/CoreObject/Asset/AnimClip.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Effect.h"
#include "NSlib/CoreObject/ClassObjs/Animation.h"
#include "NSlib/CoreObject/ClassObjs/Collider.h"
#include "NSlib/CoreObject/ClassObjs/DirectionalLight.h"
#include "NSlib/CoreObject/ClassObjs/EffectObj.h"
#include "NSlib/CoreObject/ClassObjs/SoundObj.h"
#include "NSlib/CoreObject/ClassObjs/HitSensor.h"
#include "NSlib/CoreObject/ClassObjs/MeshCollider.h"
#include "NSlib/CoreObject/ClassObjs/Model.h"
#include "NSlib/CoreObject/ClassObjs/Shadow.h"
#include "NSlib/CoreObject/ClassObjs/WorldLines.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Reflection/ActorBuilder.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreObject/Reflection/ReflectedClassObjs.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/System/SceneRenderer.h"
#include "NSlib/Phys/PhysicsSystem.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <variant>

namespace NS
{

    NS_REFLECT_BEGIN_IMPL(SceneActor, Object)
    NS_CLASSOBJ(m_transform, "Transform")
    NS_CLASSOBJ(m_model, "Model")
    NS_CLASSOBJ(m_animation, "Animation")
    NS_CLASSOBJ(m_shadow, "Shadow")
    NS_CLASSOBJ(m_light, "DirectionalLight")
    NS_CLASSOBJ(m_worldLines, "WorldLines")
    NS_CLASSOBJ(m_collider, "Collider")
    NS_CLASSOBJ(m_hitSensors, "HitSensors")
    NS_CLASSOBJ(m_effect, "Effect")
    NS_CLASSOBJ(m_sound, "Sound")
    // 保存のキーは改名の前の名前のまま。変えると、今ある .actor とシーンのファイルの部品の行が読めなくなる
    NS_CLASSOBJ(m_actorAction, "ActionTimeline")
    NS_CLASSOBJ(m_stateMachine, "StateMachine")
    NS_REFLECT_END_IMPL()

    SceneActor::SceneActor() noexcept
    {
        // Init 前にも姿勢を使うため、Transform はここで用意する
        CreateClassObj(m_transform);
        Appear();
    }

    Transform& SceneActor::TransformObj() noexcept
    {
        return *m_transform;
    }

    const Transform& SceneActor::TransformObj() const noexcept
    {
        return *m_transform;
    }

    const ClassObjInfo* SceneActor::FindReflectedMember(const void* member) const
    {
        for (const ReflectionInfo* info = GetReflection(); info != nullptr; info = info->base)
        {
            for (std::size_t i = 0; i < info->classObjCount; ++i)
            {
                const ClassObjInfo& field = info->classObjs[i];
                if (field.member(this) == member)
                {
                    return &field;
                }
            }
        }
        return nullptr;
    }

    void SceneActor::ReportInvalidClassObj(const ClassObjInfo* field) const
    {
        if (field == nullptr)
        {
            NS_LOG_ERROR(Scene, "{} の部品の所有メンバーがリフレクションに未登録", ClassName());
            return;
        }
        NS_LOG_ERROR(Scene, "{} の部品 {} は作成済みか、保存キーが使用済み", ClassName(), field->key);
    }

    bool SceneActor::IsClassObjKeyCreated(std::string_view key) const
    {
        bool created = false;
        ForEachReflectedClassObj(this, [&](const ClassObjInfo& field, const Object*) {
            if (field.key == key)
            {
                created = true;
            }
        });
        return created;
    }

    IStateMachine* SceneActor::GetStateMachine() noexcept
    {
        if (m_stateMachine == nullptr)
        {
            return nullptr;
        }
        return m_stateMachine->Machine();
    }

    const IStateMachine* SceneActor::GetStateMachine() const noexcept
    {
        if (m_stateMachine == nullptr)
        {
            return nullptr;
        }
        return m_stateMachine->Machine();
    }

    void SceneActor::Appear()
    {
        NS_ASSERT(Scene, !IsPendingDestroy(), "Destroy した個体を Appear で出そうとしている: {}", m_name);
        if (m_presence != Presence::Disappeared)
        {
            return;
        }
        m_presence = Presence::Appeared;
        OnAppear();
    }

    void SceneActor::Disappear() noexcept
    {
        if (m_presence != Presence::Appeared)
        {
            return;
        }
        m_presence = Presence::Disappeared;
        OnDisappear();
    }

    void SceneActor::Destroy() noexcept
    {
        Disappear();
        m_presence = Presence::PendingDestroy;
    }

    SoundObj* SceneActor::CreateClassObj(std::unique_ptr<SoundObj>& member)
    {
        return EmplaceClassObj<SoundObj, SoundObj>(member, m_scene);
    }

    EffectObj* SceneActor::CreateClassObj(std::unique_ptr<EffectObj>& member)
    {
        return EmplaceClassObj<EffectObj, EffectObj>(member, m_scene, &TransformObj());
    }

    Vector3 SceneActor::GravityDirection() const noexcept
    {
        return Phys::k_GravityDirection;
    }

    void SceneActor::AddGravity(Vector3& velocity, float strength, float dt) const noexcept
    {
        Phys::AddGravity(velocity, strength, dt);
    }

    float GetFrameRate(const SceneActor* actor) noexcept
    {
        NS_ASSERT(Scene, actor != nullptr, "GetFrameRate: アクターが null");
        return actor->m_frameRate;
    }

    bool SetFrameRate(SceneActor* actor, float rate) noexcept
    {
        NS_ASSERT(Scene, actor != nullptr, "SetFrameRate: アクターが null");
        if (!std::isfinite(rate) || !IsPositive(rate))
        {
            NS_LOG_ERROR(
                Scene, "SetFrameRate: 体の倍率 {} は正の有限値でない。前の {} を残す", rate, actor->m_frameRate);
            return false;
        }
        actor->m_frameRate = rate;
        return true;
    }

    float GetFrameDelta(const SceneActor* actor) noexcept
    {
        return OS::FrameTimer::FixedDelta() * GetFrameRate(actor);
    }

    SceneActor::~SceneActor() noexcept = default;

    void SceneActor::InitWithCodeValues(std::string_view actorFile)
    {
        m_actorFileName = ClassName();
        if (!actorFile.empty())
        {
            m_actorFileName = std::string{actorFile};
        }
        OnInit();
    }

    void SceneActor::RegisterDrawParts()
    {
        // 出入りの切り替えと外す事は OnAppear・OnDisappear・OnEndPlay が行う。OnInit の中で隠した物は隠れた組で入れる
        if (m_scene == nullptr)
        {
            return;
        }
        SceneRenderer* renderer = m_scene->GetSceneRenderer();
        if (m_model)
        {
            renderer->RegisterModel(m_model.get(), &TransformObj());
            renderer->SetModelEnabled(m_model.get(), IsAppeared());
        }
        if (m_shadow)
        {
            renderer->RegisterShadow(m_shadow.get(), &TransformObj());
            renderer->SetShadowEnabled(m_shadow.get(), IsAppeared());
        }
        if (m_light)
        {
            renderer->RegisterLight(m_light.get(), &TransformObj());
            renderer->SetLightEnabled(m_light.get(), IsAppeared());
        }
        if (m_worldLines)
        {
            renderer->RegisterWorldLines(m_worldLines.get());
            renderer->SetWorldLinesEnabled(m_worldLines.get(), IsAppeared());
        }
    }

    bool SceneActor::IsSceneOverride(std::string_view part, std::string_view field) const
    {
        return m_sceneOverrides.contains(SceneOverrideKey{std::string{part}, std::string{field}});
    }

    void SceneActor::AddSceneOverride(std::string_view part, std::string_view field)
    {
        m_sceneOverrides.insert(SceneOverrideKey{std::string{part}, std::string{field}});
    }

    void SceneActor::RemoveSceneOverride(std::string_view part, std::string_view field)
    {
        m_sceneOverrides.erase(SceneOverrideKey{std::string{part}, std::string{field}});
    }

    void SceneActor::Init(const ActorInitInfo* info)
    {
        m_actorFileName = ClassName();
        if (info != nullptr && !info->actorFile.empty())
        {
            m_actorFileName = std::string{info->actorFile};
        }
        // 部品は作る時にシーンの仕組みを受け取るので、OnInit より前にシーンを決める。書くのはここだけ
        if (info != nullptr)
        {
            m_scene = info->scene;
        }
        OnInit();
        RegisterDrawParts();
        ApplyActorFile(this);
        ReloadActorFileOnlyValues();
        if (info != nullptr && info->placement != nullptr)
        {
            ApplyActorClassObjs(this, *info->placement);
            ReadSceneOverrides(this, *info->placement);
        }
        // 素材の参照は欄にある。欄を書き終えてから読む
        ReloadAssets();
    }

    void SceneActor::ReloadActorFileOnlyValues()
    {
        ReloadActorFileOnlyValuesExceptActions();
        ReloadActions();
    }

    void SceneActor::ReloadActions()
    {
        if (!m_actorAction)
        {
            return;
        }
        m_actorAction->ReloadActions(ActorFileName());
        RunActionOutputs();
    }

    void SceneActor::ReloadActorFileOnlyValuesExceptActions()
    {
        // clang-format off
        if (m_hitSensors) { m_hitSensors->ReloadValues(this); }
        // clang-format on
    }

    void SceneActor::ReloadAssets()
    {
        LoadAssetFields(this);
        // 欄を替えずに描くメッシュ (自機の姿) は読み直した素材を指さないので外す。差し直すのは OnAssetsLoaded
        if (m_model)
        {
            m_model->SetMesh(nullptr);
        }
        OnAssetsLoaded();
    }

    void SceneActor::OnAssetsLoaded()
    {
        // 読んだ素材から作る物。骨格は Model のメッシュの欄の Mesh から、当たりは Model のメッシュの名前から作る
        if (m_animation)
        {
            const Mesh* mesh = nullptr;
            if (m_model)
            {
                mesh = m_model->MeshField();
            }
            m_animation->UseMesh(mesh);
        }
        if (MeshCollider* meshCollider = Cast<MeshCollider>(m_collider.get()))
        {
            if (m_model)
            {
                meshCollider->SetShape(AssetManager::Get().LoadMeshShape(m_model->MeshRef()));
            }
            else
            {
                NS_LOG_WARN(Scene, "{} は Model が無いので、メッシュの当たりは空のまま", ClassName());
            }
        }
    }

    void SceneActor::Start()
    {
        if (m_started)
        {
            return;
        }
        m_started = true;
        OnStart();
    }

    void SceneActor::OnStart()
    {
        // 描く物は OnInit の直後に RegisterDrawParts が、センサーは OnInit で入れてある。当たりの body は配置と素材を読んだ後の形で 1 回だけ作り、
        // 出ている物だけを OnAppear が PhysicsSystem へ入れる
        if (m_collider)
        {
            NS_ASSERT(Scene, m_scene != nullptr, "OnStart: シーンに居ないアクターの当たり");
            Phys::PhysicsSystem& physics = m_scene->Physics();
            // 入れてから外す 2 つは組。片方だけでは、消えているアクターの body が入ったままになる
            m_collider->SyncToPhysics(TransformObj().WorldMatrix(), physics);
            m_collider->RemoveFromPhysics(physics);
        }
        // 一覧には全部のアクターが入っているので、自分より後ろのアクターも取得できる
        ResolveActorRefs();
        OnAppear();
        // 作る時に 1 回だけの物
        // clang-format off
        if (m_animation) { m_animation->BindToModel(m_model.get()); }
        // clang-format on
    }

    void SceneActor::OnAppear()
    {
        // 部品をシーンの仕組みへつなぐので、シーンに付いていない間は何もしない
        if (OwningScene() == nullptr || !IsAppeared())
        {
            return;
        }
        // clang-format off
        if (m_model) { m_scene->GetSceneRenderer()->SetModelEnabled(m_model.get(), true); }
        if (m_shadow) { m_scene->GetSceneRenderer()->SetShadowEnabled(m_shadow.get(), true); }
        if (m_light) { m_scene->GetSceneRenderer()->SetLightEnabled(m_light.get(), true); }
        if (m_worldLines) { m_scene->GetSceneRenderer()->SetWorldLinesEnabled(m_worldLines.get(), true); }
        if (m_collider) { m_collider->ReturnToPhysics(TransformObj().WorldMatrix(), m_scene->Physics()); }
        if (m_hitSensors) { m_hitSensors->EnableAll(); }
        // clang-format on
        // 出た所から描き始める。前の値が原点や消えた所のままだと、そこから補間して見える
        SnapshotForInterpolation();
        // 影も出た所の地面を探す。歩の外で出た物は、歩の最後の SyncShadows より先に描かれる
        UpdateShadowGround();
    }

    void SceneActor::OnDisappear() noexcept
    {
        if (OwningScene() == nullptr)
        {
            return;
        }
        // 描く物・センサー・当たりの body は壊さずに残す。消えている間、描く物は組が無効で、センサーは IsValid
        // が偽になり、 当たりの body は PhysicsSystem の外に出る
        // clang-format off
        if (m_model) { m_scene->GetSceneRenderer()->SetModelEnabled(m_model.get(), false); }
        if (m_shadow) { m_scene->GetSceneRenderer()->SetShadowEnabled(m_shadow.get(), false); }
        if (m_light) { m_scene->GetSceneRenderer()->SetLightEnabled(m_light.get(), false); }
        if (m_worldLines) { m_scene->GetSceneRenderer()->SetWorldLinesEnabled(m_worldLines.get(), false); }
        // 動作は外す前に止める。入り切りの途中のセンサーを戻す頼みが、外したセンサーを開け直さないため
        if (m_actorAction) { StopAllActions(); }
        if (m_hitSensors) { m_hitSensors->DisableAll(); }
        m_scene->GetCameraManager()->RemoveModifiersOf(this);
        if (m_collider) { m_collider->RemoveFromPhysics(m_scene->Physics()); }
        // 出ていた粒は寿命まで残し、新しい粒だけを止める
        if (m_effect) { m_effect->StopRootAll(); }
        // 鳴らし続けていた音を、居ないアクターが鳴らし続けない。1 回の音は最後まで鳴らす
        if (m_sound) { m_sound->StopLoopAll(); }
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
            SceneActor& actor;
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

    void SceneActor::RequestHitStop(int frames) noexcept { m_hitStopFrames = std::max(m_hitStopFrames, frames); }

    void SceneActor::OverrideHitStop(int frames) noexcept
    {
        NS_ASSERT(Scene, frames >= 0, "OverrideHitStop: 止めの長さ {} が負", frames);
        m_hitStopFrames = std::max(frames, 0);
    }

    bool SceneActor::StartAction(std::string_view name)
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

    bool SceneActor::StartStateAction(std::string_view name)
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

    void SceneActor::StopAction()
    {
        if (!m_actorAction)
        {
            return;
        }
        m_actorAction->Stop();
        RunActionOutputs();
    }

    bool SceneActor::StartCue(std::string_view name) { return StartCue(name, {}); }

    void SceneActor::SuspendAutomaticActions()
    {
        m_automaticActionsSuspended = true;
        StopAction();
    }

    bool SceneActor::StartCue(std::string_view name, ActionPlayParams params)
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

    void SceneActor::StopAction(std::string_view name)
    {
        if (m_actorAction)
        {
            m_actorAction->Stop(name);
            ApplyActionSensorChanges();
        }
    }

    void SceneActor::StopCue(std::string_view name)
    {
        if (m_actorAction)
        {
            m_actorAction->StopCue(name);
            ApplyActionSensorChanges();
        }
    }

    void SceneActor::StopAllActions()
    {
        if (m_actorAction)
        {
            m_actorAction->StopAll();
            RunActionOutputs();
        }
    }

    bool SceneActor::RunActionItemAt(std::string_view name, std::size_t itemIndex)
    {
        return RunActionItemAt(name, itemIndex, {});
    }

    bool SceneActor::RunActionItemAt(std::string_view name, std::size_t itemIndex, const ActionPlayParams& params)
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

    void SceneActor::RunCueItems()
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

    void SceneActor::AdvanceAction(bool advanceFixedTime)
    {
        m_actorAction->Advance(CurrentActionClock(), advanceFixedTime);
        RunActionOutputs();
    }

    ActionClock SceneActor::CurrentActionClock() const noexcept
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

    void SceneActor::ApplySensorChange(const ActionSensorChange& change)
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

    bool SceneActor::RunActionEventsAt(std::string_view name, int frame)
    {
        return RunActionEventsAt(name, frame, {});
    }

    bool SceneActor::RunActionEventsAt(std::string_view name, int frame, const ActionPlayParams& params)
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

    void SceneActor::ApplyActionSensorChanges()
    {
        for (const ActionSensorChange& change : m_actorAction->TakeSensorChanges())
        {
            ApplySensorChange(change);
        }
    }

    void SceneActor::RunActionOutputs()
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

    bool SceneActor::IsStopped() const noexcept
    {
        if (m_hitStopFrames > 0)
        {
            return true;
        }
        return m_scene != nullptr && m_scene->IsSceneStopped() && !m_scene->IsStopSceneMover(this);
    }

    void SceneActor::Update()
    {
        OnFixedUpdate();
    }

    void SceneActor::OnFixedUpdate()
    {
        AdvanceActionsAndSound();
        // 止めは状態の時計だけを止める。並行再生の演出は固定フレームで進める
        if (!IsStopped())
        {
            StepStateMachine();
        }
        SyncPartsToBody();
        CountDownHitStop();
    }

    void SceneActor::AdvanceActionsAndSound()
    {
        m_startedActionThisStep = false;
        if (m_actorAction)
        {
            m_actorAction->AdvanceRuns();
            m_actorAction->AdvanceCues();
            ApplyActionSensorChanges();
            RunCueItems();
        }
        // clang-format off
        if (m_sound) { m_sound->Update(); }
        // clang-format on
    }

    void SceneActor::StepStateMachine()
    {
        // 時計は状態の歩なので、状態を進めたフレームにだけ進める
        // clang-format off
        if (m_stateMachine) { m_stateMachine->Update(GetFrameDelta(this)); }
        if (m_actorAction) { AdvanceAction(!m_startedActionThisStep); }
        // clang-format on
    }

    void SceneActor::SyncPartsToBody()
    {
        // 置く側の当たりは体を動かした後の姿へ揃える。姿も形も変わっていなければ Collider は何もしない
        // 状態機械の中で消えたアクターの body は PhysicsSystem の外にあるので揃えない
        if (m_collider && IsAppeared())
        {
            NS_ASSERT(Scene, m_scene != nullptr, "SyncPartsToBody: シーンに居ないアクターの当たり");
            m_collider->SyncToPhysics(TransformObj().WorldMatrix(), m_scene->Physics());
        }
        // clang-format off
        // 追従するエフェクトも、体を動かした後の位置と向きへ置き直す。消えている間は OnDisappear が一覧を空にしている
        if (m_effect) { m_effect->Update(); }
        // clang-format on
        if (m_actorAction) { m_actorAction->SampleAfterBody(); }
    }

    void SceneActor::CountDownHitStop() noexcept
    {
        if (m_hitStopFrames > 0)
        {
            --m_hitStopFrames;
        }
    }

    void SceneActor::UpdateShadowGround() noexcept
    {
        if (m_shadow)
        {
            NS_ASSERT(Scene, m_scene != nullptr, "UpdateShadowGround: シーンに居ないアクターの影");
            m_shadow->Update(m_scene->Physics(), TransformObj().Position());
        }
    }

    void SceneActor::SnapshotForInterpolation() noexcept
    {
        TransformObj().Snapshot();
        // clang-format off
        if (m_model) { m_model->Snapshot(); }
        if (m_worldLines) { m_worldLines->Snapshot(); }
        // clang-format on
    }

    void SceneActor::PrepareRender()
    {
        // clang-format off
        if (m_animation) { m_animation->Update(m_model.get(), GetFrameDelta(this)); }
        // clang-format on
    }

    void SceneActor::OnEndPlay()
    {
        // 描く物・センサー・当たりの body は消えても残っているので、出ていたかを問わずここで外す
        Disappear();
        if (OwningScene() == nullptr)
        {
            return;
        }
        // clang-format off
        if (m_model) { m_scene->GetSceneRenderer()->UnregisterModel(m_model.get()); }
        if (m_shadow) { m_scene->GetSceneRenderer()->UnregisterShadow(m_shadow.get()); }
        if (m_light) { m_scene->GetSceneRenderer()->UnregisterLight(m_light.get()); }
        if (m_worldLines) { m_scene->GetSceneRenderer()->UnregisterWorldLines(m_worldLines.get()); }
        if (m_hitSensors) { m_hitSensors->EndAll(this); }
        if (m_collider) { m_collider->Unregister(m_scene->Physics()); }
        // clang-format on
    }

} // namespace NS
