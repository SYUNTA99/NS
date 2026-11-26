#include "NSlib/CoreObject/SceneActor.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Windows/Clock.h"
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
    NS_CLASSOBJ(m_collider, "Collider")
    NS_CLASSOBJ(m_hitSensors, "HitSensors")
    NS_CLASSOBJ(m_effect, "Effect")
    NS_CLASSOBJ(m_sound, "Sound")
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
        if (m_hitSensors) { m_hitSensors->DisableAll(); }
        m_scene->GetCameraManager()->RemoveModifiersOf(this);
        if (m_collider) { m_collider->RemoveFromPhysics(m_scene->Physics()); }
        // 出ていた粒は寿命まで残し、新しい粒だけを止める
        if (m_effect) { m_effect->StopRootAll(); }
        // 鳴らし続けていた音を、居ないアクターが鳴らし続けない。1 回の音は最後まで鳴らす
        if (m_sound) { m_sound->StopLoopAll(); }
    }

    bool SceneActor::IsStopped() const noexcept
    {
        return m_scene != nullptr && m_scene->IsSceneStopped() && !m_scene->IsStopSceneMover(this);
    }

    void SceneActor::Update()
    {
        OnFixedUpdate();
    }

    void SceneActor::OnFixedUpdate()
    {
        UpdateSound();
        SyncPartsToBody();
    }

    void SceneActor::UpdateSound()
    {
        // clang-format off
        if (m_sound) { m_sound->Update(); }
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
        // clang-format on
    }

    void SceneActor::PrepareRender()
    {
        // clang-format off
        if (m_animation) { m_animation->Update(m_model.get(), OS::FrameTimer::FixedDelta()); }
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
        if (m_hitSensors) { m_hitSensors->EndAll(this); }
        if (m_collider) { m_collider->Unregister(m_scene->Physics()); }
        // clang-format on
    }

} // namespace NS
