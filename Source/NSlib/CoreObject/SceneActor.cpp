#include "NSlib/CoreObject/SceneActor.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/CoreObject/ActorInitInfo.h"
#include "NSlib/CoreObject/Asset/AnimClip.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Effect.h"
#include "NSlib/CoreObject/SubObjs/Animation.h"
#include "NSlib/CoreObject/SubObjs/Collider.h"
#include "NSlib/CoreObject/SubObjs/DirectionalLight.h"
#include "NSlib/CoreObject/SubObjs/EffectObj.h"
#include "NSlib/CoreObject/SubObjs/SoundObj.h"
#include "NSlib/CoreObject/SubObjs/MeshCollider.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/SubObjs/Shadow.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Reflection/ActorBuilder.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreObject/Reflection/ReflectedSubObjs.h"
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
    NS_SUBOBJ(m_transform, "Transform")
    NS_SUBOBJ(m_model, "Model")
    NS_SUBOBJ(m_animation, "Animation")
    NS_SUBOBJ(m_shadow, "Shadow")
    NS_SUBOBJ(m_light, "DirectionalLight")
    NS_SUBOBJ(m_collider, "Collider")
    NS_SUBOBJ(m_effect, "Effect")
    NS_SUBOBJ(m_sound, "Sound")
    NS_REFLECT_END_IMPL()

    SceneActor::SceneActor() noexcept
    {
        // Init 前にも姿勢を使うため、Transform はここで用意する
        CreateSubObj(m_transform, *this);
        Appear();
    }

    NS::Transform& SceneActor::Transform() noexcept
    {
        return *m_transform;
    }

    const NS::Transform& SceneActor::Transform() const noexcept
    {
        return *m_transform;
    }

    SceneActor* SceneActor::ParentActor() const noexcept
    {
        return m_scene != nullptr ? m_scene->Actors().FindActor(m_transform->Parent()) : nullptr;
    }

    bool SceneActor::CanSetParent(const SceneActor* parent) const noexcept
    {
        if (parent == nullptr)
        {
            return true;
        }
        if (m_scene == nullptr || parent->OwningScene() != m_scene || parent->IsPendingDestroy() ||
            m_scene->Actors().FindByActorId(parent->Id()) != parent)
        {
            return false;
        }
        std::size_t remaining = m_scene->Actors().ActorCount();
        while (parent != nullptr && remaining > 0)
        {
            if (parent == this)
            {
                return false;
            }
            parent = parent->ParentActor();
            --remaining;
        }
        return parent == nullptr;
    }

    bool SceneActor::SetParent(SceneActor* parent)
    {
        if (!CanSetParent(parent))
        {
            return false;
        }
        const uint32 id = parent != nullptr ? parent->Id() : k_NoActorId;
        if (m_transform->Parent().id == id)
        {
            return true;
        }
        m_transform->ChangeParent(parent);
        AddSceneOverride("Transform", k_PositionFieldName);
        AddSceneOverride("Transform", k_RotationFieldName);
        return true;
    }

    void SceneActor::ValidateParent()
    {
        const SceneActor* parent = ParentActor();
        if (parent != nullptr && !CanSetParent(parent))
        {
            NS_LOG_WARN(Scene, "{} の親子関係が循環するため親を外した", Name());
            (void)SetParent(nullptr);
        }
    }

    const SubObjInfo* SceneActor::FindReflectedMember(const void* member) const
    {
        for (const ReflectionInfo* info = GetReflection(); info != nullptr; info = info->base)
        {
            for (std::size_t i = 0; i < info->subObjCount; ++i)
            {
                const SubObjInfo& field = info->subObjs[i];
                if (field.member(this) == member)
                {
                    return &field;
                }
            }
        }
        return nullptr;
    }

    void SceneActor::ReportInvalidSubObj(const SubObjInfo* field) const
    {
        if (field == nullptr)
        {
            NS_LOG_ERROR(Scene, "{} の部品の所有メンバーがリフレクションに未登録", ClassName());
            return;
        }
        NS_LOG_ERROR(Scene, "{} の部品 {} は作成済みか、保存キーが使用済み", ClassName(), field->key);
    }

    bool SceneActor::IsSubObjKeyCreated(std::string_view key) const
    {
        bool created = false;
        ForEachReflectedSubObj(this, [&](const SubObjInfo& field, const Object*) {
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

    SoundObj* SceneActor::CreateSubObj(std::unique_ptr<SoundObj>& member)
    {
        return EmplaceSubObj<SoundObj, SoundObj>(member, m_scene);
    }

    EffectObj* SceneActor::CreateSubObj(std::unique_ptr<EffectObj>& member)
    {
        return EmplaceSubObj<EffectObj, EffectObj>(member, m_scene, &Transform());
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
        // 出入りの切り替えと外す事は OnAppear・OnDisappear・OnEndPlay が行う
        if (m_scene == nullptr)
        {
            return;
        }
        SceneRenderer* renderer = m_scene->GetSceneRenderer();
        if (m_model)
        {
            renderer->RegisterModel(m_model.get(), &Transform());
            renderer->SetModelEnabled(m_model.get(), IsAppeared());
        }
        if (m_shadow)
        {
            renderer->RegisterShadow(m_shadow.get(), &Transform());
            renderer->SetShadowEnabled(m_shadow.get(), IsAppeared());
        }
        if (m_light)
        {
            renderer->RegisterLight(m_light.get(), &Transform());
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
        // サブオブジェクトは作る時にシーンの仕組みを受け取るので、OnInit より前にシーンを決める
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
            ApplyActorSubObjs(this, *info->placement);
            ReadSceneOverrides(this, *info->placement);
        }
        ReloadAssets();
    }

    void SceneActor::ReloadAssets()
    {
        LoadAssetFields(this);
        // フィールドを替えずに描くメッシュは読み直した素材を指さないので外す
        if (m_model)
        {
            m_model->SetMesh(nullptr);
        }
        OnAssetsLoaded();
    }

    void SceneActor::OnAssetsLoaded()
    {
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
        // 描く物は OnInit の直後に RegisterDrawParts が入れてある
        if (m_collider)
        {
            NS_ASSERT(Scene, m_scene != nullptr, "OnStart: シーンに居ないアクターの当たり");
            Phys::PhysicsSystem& physics = m_scene->Physics();
            m_collider->SyncToPhysics(Transform().WorldMatrix(), physics);
            m_collider->RemoveFromPhysics(physics);
        }
        // 一覧には全部のアクターが入っているので、自分より後ろのアクターも取得できる
        ResolveActorRefs();
        OnAppear();
        // clang-format off
        if (m_animation) { m_animation->BindToModel(m_model.get()); }
        // clang-format on
    }

    void SceneActor::OnAppear()
    {
        // サブオブジェクトをシーンの仕組みへつなぐので、シーンに付いていない間は何もしない
        if (OwningScene() == nullptr || !IsAppeared())
        {
            return;
        }
        // clang-format off
        if (m_model) { m_scene->GetSceneRenderer()->SetModelEnabled(m_model.get(), true); }
        if (m_shadow) { m_scene->GetSceneRenderer()->SetShadowEnabled(m_shadow.get(), true); }
        if (m_light) { m_scene->GetSceneRenderer()->SetLightEnabled(m_light.get(), true); }
        if (m_collider) { m_collider->ReturnToPhysics(Transform().WorldMatrix(), m_scene->Physics()); }
        // clang-format on
        SnapshotForInterpolation();
        UpdateShadowGround();
    }

    void SceneActor::OnDisappear() noexcept
    {
        if (OwningScene() == nullptr)
        {
            return;
        }
        // clang-format off
        if (m_model) { m_scene->GetSceneRenderer()->SetModelEnabled(m_model.get(), false); }
        if (m_shadow) { m_scene->GetSceneRenderer()->SetShadowEnabled(m_shadow.get(), false); }
        if (m_light) { m_scene->GetSceneRenderer()->SetLightEnabled(m_light.get(), false); }
        m_scene->GetCameraManager()->RemoveModifiersOf(this);
        if (m_collider) { m_collider->RemoveFromPhysics(m_scene->Physics()); }
        // 出ていた粒は寿命まで残し、新しい粒だけを止める
        if (m_effect) { m_effect->StopRootAll(); }
        // 鳴らし続けていた音を、居ないアクターが鳴らし続けない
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
        if (m_collider && IsAppeared())
        {
            NS_ASSERT(Scene, m_scene != nullptr, "SyncPartsToBody: シーンに居ないアクターの当たり");
            m_collider->SyncToPhysics(Transform().WorldMatrix(), m_scene->Physics());
        }
        // clang-format off
        // 追従するエフェクトも、体を動かした後の位置と向きへ置き直す
        if (m_effect) { m_effect->Update(); }
        // clang-format on
    }

    void SceneActor::UpdateShadowGround() noexcept
    {
        if (m_shadow)
        {
            NS_ASSERT(Scene, m_scene != nullptr, "UpdateShadowGround: シーンに居ないアクターの影");
            m_shadow->Update(m_scene->Physics(), Transform().Position());
        }
    }

    void SceneActor::SnapshotForInterpolation() noexcept
    {
        Transform().Snapshot();
        // clang-format off
        if (m_model) { m_model->Snapshot(); }
        // clang-format on
    }

    void SceneActor::PrepareRender()
    {
        // clang-format off
        if (m_animation) { m_animation->Update(m_model.get(), AnimationStepSeconds()); }
        // clang-format on
    }

    float SceneActor::AnimationStepSeconds() const noexcept
    {
        return OS::FrameTimer::FixedDelta();
    }

    void SceneActor::OnEndPlay()
    {
        // 描く物と当たりの body は消えても残っているので、出ていたかを問わずここで外す
        Disappear();
        if (OwningScene() == nullptr)
        {
            return;
        }
        // clang-format off
        if (m_model) { m_scene->GetSceneRenderer()->UnregisterModel(m_model.get()); }
        if (m_shadow) { m_scene->GetSceneRenderer()->UnregisterShadow(m_shadow.get()); }
        if (m_light) { m_scene->GetSceneRenderer()->UnregisterLight(m_light.get()); }
        if (m_collider) { m_collider->Unregister(m_scene->Physics()); }
        // clang-format on
    }

}
