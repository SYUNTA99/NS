#pragma once

#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/Object.h"

#include "NSlib/Core/Types.h"
#include <compare>
#include <concepts>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace NS
{
    class Model;
    class Animation;
    class Shadow;
    class DirectionalLight;
    class Collider;
    class EffectObj;
    class SoundObj;
    class Scene;
    class SceneSubObj;
    struct ActorInitInfo;
    namespace Phys
    {
        class PhysicsSystem;
    }

    class SceneActor : public Object
    {
    public:
        SceneActor() noexcept;
        virtual ~SceneActor() noexcept;
        [[nodiscard]] uint32 Id() const noexcept { return m_id; }
        [[nodiscard]] const std::string& Name() const noexcept { return m_name; }
        [[nodiscard]] const std::string& ActorFileName() const noexcept { return m_actorFileName; }

        [[nodiscard]] bool IsSceneOverride(std::string_view part, std::string_view field) const;
        void AddSceneOverride(std::string_view part, std::string_view field);
        void RemoveSceneOverride(std::string_view part, std::string_view field);
        void ClearSceneOverrides() noexcept { m_sceneOverrides.clear(); }
        NS_REFLECT_DECLARE(SceneActor)

        void Appear();
        void Disappear() noexcept;
        //! 世界から外し、そのフレームを回し終えた後に解放させる
        void Destroy() noexcept;
        [[nodiscard]] bool IsAppeared() const noexcept { return m_presence == Presence::Appeared; }
        //! Destroy を呼ばれて、フレームの後の解放を待っている場合 true
        [[nodiscard]] bool IsPendingDestroy() const noexcept { return m_presence == Presence::PendingDestroy; }

        [[nodiscard]] Scene* OwningScene() const noexcept { return m_scene; }

        [[nodiscard]] EffectObj* GetEffect() noexcept { return m_effect.get(); }
        [[nodiscard]] const EffectObj* GetEffect() const noexcept { return m_effect.get(); }
        [[nodiscard]] SoundObj* GetSound() noexcept { return m_sound.get(); }
        [[nodiscard]] const SoundObj* GetSound() const noexcept { return m_sound.get(); }

        [[nodiscard]] NS::Transform& Transform() noexcept;
        [[nodiscard]] const NS::Transform& Transform() const noexcept;

        [[nodiscard]] SceneActor* ParentActor() const noexcept;
        //! ワールド座標と回転を保って付け替える。nullptr で親を外す。
        [[nodiscard]] bool SetParent(SceneActor* parent);

        [[nodiscard]] Model* GetModel() noexcept { return m_model.get(); }
        [[nodiscard]] const Model* GetModel() const noexcept { return m_model.get(); }
        [[nodiscard]] Animation* GetAnimation() noexcept { return m_animation.get(); }
        [[nodiscard]] const Animation* GetAnimation() const noexcept { return m_animation.get(); }
        [[nodiscard]] Shadow* GetShadow() noexcept { return m_shadow.get(); }
        [[nodiscard]] const Shadow* GetShadow() const noexcept { return m_shadow.get(); }
        [[nodiscard]] DirectionalLight* GetLight() noexcept { return m_light.get(); }
        [[nodiscard]] const DirectionalLight* GetLight() const noexcept { return m_light.get(); }
        [[nodiscard]] Collider* GetCollider() noexcept { return m_collider.get(); }
        [[nodiscard]] const Collider* GetCollider() const noexcept { return m_collider.get(); }
        [[nodiscard]] virtual bool IsStopped() const noexcept;

        void Update();
        virtual void PrepareRender();

        //! 全アクターの初期化後に一度呼ぶ
        virtual void InitAfterPlacement() {}

        virtual void ResolveActorRefs() {}

        void Start();
        virtual void OnStart();
        virtual void OnEndPlay();

        virtual void ReloadActorFileOnlyValues() {}

        virtual void OnTriggerEnter([[maybe_unused]] SceneActor* other) {}
        virtual void OnTriggerStay([[maybe_unused]] SceneActor* other) {}

        void ReloadAssets();

    protected:
        virtual void OnInit() {}
        //! 素材のフィールドを引いた直後に呼ぶ
        virtual void OnAssetsLoaded();

        template <class TBase, class T = TBase, class... TArgs>
            requires std::derived_from<T, TBase> && std::derived_from<T, Object>
        T* CreateSubObj(std::unique_ptr<TBase>& member, TArgs&&... args)
        {
            return EmplaceSubObj<TBase, T>(member, std::forward<TArgs>(args)...);
        }
        SoundObj* CreateSubObj(std::unique_ptr<SoundObj>& member);
        EffectObj* CreateSubObj(std::unique_ptr<EffectObj>& member);

        virtual void OnAppear();
        virtual void OnDisappear() noexcept;
        virtual void OnFixedUpdate();
        [[nodiscard]] virtual float AnimationStepSeconds() const noexcept;
        void UpdateSound();
        void SyncPartsToBody();

    private:
        friend class ActorList;
        friend class Scene;

        [[nodiscard]] bool CanSetParent(const SceneActor* parent) const noexcept;
        void ValidateParent();
        template <class T, class... TArgs> friend std::unique_ptr<T> CreateActor(TArgs&&... args);
        friend std::unique_ptr<SceneActor> CreateActorOfClass(std::string_view className);
        friend std::unique_ptr<SceneActor> CreateActorOfClass(std::string_view className, const ActorInitInfo& info);
        friend std::unique_ptr<SceneActor> CreateActorWithCodeValues(std::string_view className,
                                                                     std::string_view actorFile);
        void Init(const ActorInitInfo* info);
        void InitWithCodeValues(std::string_view actorFile);
        void NotifySceneSubObjs(void (SceneSubObj::*notify)(Scene&, SceneActor&));
        void SyncColliders(Phys::PhysicsSystem& physics);
        //! 補間の前の値として、ルートの Transform と Model の今の値を保存する
        void SnapshotForInterpolation() noexcept;
        void UpdateShadowGround() noexcept;
        void SetId(uint32 id) noexcept { m_id = id; }
        void SetName(std::string name) noexcept { m_name = std::move(name); }
        [[nodiscard]] const SubObjInfo* FindReflectedMember(const void* member) const;
        [[nodiscard]] bool IsSubObjKeyCreated(std::string_view key) const;
        void ReportInvalidSubObj(const SubObjInfo* field) const;
        template <class TBase, class T = TBase, class... TArgs>
            requires std::derived_from<T, TBase> && std::derived_from<T, Object>
        T* EmplaceSubObj(std::unique_ptr<TBase>& member, TArgs&&... args)
        {
            const SubObjInfo* field = FindReflectedMember(&member);
            if (field == nullptr || member != nullptr || IsSubObjKeyCreated(field->key))
            {
                ReportInvalidSubObj(field);
                return nullptr;
            }
            std::unique_ptr<T> subObj = std::make_unique<T>(std::forward<TArgs>(args)...);
            T* raw = subObj.get();
            member = std::move(subObj);
            return raw;
        }
        // PendingDestroy からはどこへも移らない
        enum class Presence : uint8
        {
            Disappeared,
            Appeared,
            PendingDestroy,
        };
        uint32 m_id = 0;
        std::string m_name;
        std::string m_actorFileName;
        struct SceneOverrideKey
        {
            std::string subObjKey;
            std::string fieldName;

            [[nodiscard]] std::strong_ordering operator<=>(const SceneOverrideKey& other) const noexcept = default;
        };
        std::set<SceneOverrideKey> m_sceneOverrides;
        Scene* m_scene = nullptr;
        Presence m_presence = Presence::Disappeared;
        NS_SUBOBJ("Transform", m_transform);
        std::unique_ptr<NS::Transform> m_transform;

    protected:
        NS_SUBOBJ("Model", m_model);
        std::unique_ptr<Model> m_model;
        NS_SUBOBJ("Animation", m_animation);
        std::unique_ptr<Animation> m_animation;
        NS_SUBOBJ("Shadow", m_shadow);
        std::unique_ptr<Shadow> m_shadow;
        NS_SUBOBJ("DirectionalLight", m_light);
        std::unique_ptr<DirectionalLight> m_light;
        NS_SUBOBJ("Collider", m_collider);
        std::unique_ptr<Collider> m_collider;
        NS_SUBOBJ("Effect", m_effect);
        std::unique_ptr<EffectObj> m_effect;
        NS_SUBOBJ("Sound", m_sound);
        std::unique_ptr<SoundObj> m_sound;

    private:
        bool m_started = false;
    };

    //! T を作り、サブオブジェクト・クラスと同じ名前の .actor・素材まで済ませて返す
    template <class T, class... TArgs> [[nodiscard]] std::unique_ptr<T> CreateActor(TArgs&&... args)
    {
        static_assert(std::derived_from<T, SceneActor>, "T は SceneActor の派生でなければならない");
        std::unique_ptr<T> actor = std::make_unique<T>(std::forward<TArgs>(args)...);
        SceneActor& base = *actor;
        base.Init(nullptr);
        return actor;
    }

}
