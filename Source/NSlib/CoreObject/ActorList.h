#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/Reflection/ActorRef.h"
#include "NSlib/CoreObject/SceneActor.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace NS
{
    class Scene;
    namespace Phys
    {
        class PhysicsSystem;
    }
    //! アクターの JSON 1 件からアクターを組むファクトリ
    using ActorFactoryFn = std::function<std::unique_ptr<SceneActor>(const nlohmann::json&)>;

    //! 解放せずに一覧から外したアクター
    struct DetachedActor
    {
        std::unique_ptr<SceneActor> actor;
        std::size_t index = 0;
        bool wasAppeared = false;
        std::vector<uint32> children;
    };

    //! アクターを所有し、永続 id から参照を解決する一覧
    class ActorList : public NonCopyable
    {
    public:
        ActorList();
        ~ActorList();

        [[nodiscard]] std::size_t IndexOfActorId(uint32 objectId) const noexcept;

        void RenameActor(SceneActor* obj, std::string_view name);

        void ChangeActorFile(SceneActor* obj, std::string_view actorFileName);

        void Clear();

        //! objectId 一致のアクターを破棄して所有リストから外す
        void RemoveByActorId(uint32 objectId);

        //! SceneActor::Destroy を呼ばれたアクターを破棄して所有リストから外す
        void RemoveDestroyed();

        [[nodiscard]] SceneActor* FindByActorId(uint32 objectId) noexcept;

        //! Scene が固定フレームを 1 つ進めている最中なら真
        [[nodiscard]] bool IsStepping() const noexcept { return m_updating; }

        [[nodiscard]] SceneActor* FindActor(ActorRef ref) noexcept;

        void SyncColliders(Phys::PhysicsSystem& physics, bool parentedOnly = false);

        void SyncShadows();

        //! 全アクターの補間の前の値を保存する
        void SnapshotActors();

        [[nodiscard]] uint32 AllocateActorId() noexcept { return m_nextActorId++; }

        [[nodiscard]] uint32 NextActorId() const noexcept { return m_nextActorId; }

        [[nodiscard]] std::size_t ActorCount() const noexcept { return m_actors.size(); }

        [[nodiscard]] SceneActor* ActorAt(std::size_t index) const noexcept;

        class Iterator
        {
        public:
            [[nodiscard]] SceneActor* operator*() const noexcept { return m_slot->get(); }
            Iterator& operator++() noexcept
            {
                ++m_slot;
                return *this;
            }
            [[nodiscard]] bool operator!=(const Iterator& rhs) const noexcept { return m_slot != rhs.m_slot; }

        private:
            friend class ActorList;
            explicit Iterator(const std::unique_ptr<SceneActor>* slot) noexcept : m_slot(slot) {}
            const std::unique_ptr<SceneActor>* m_slot = nullptr;
        };

        [[nodiscard]] Iterator begin() const noexcept { return Iterator{m_actors.data()}; }
        [[nodiscard]] Iterator end() const noexcept { return Iterator{m_actors.data() + m_actors.size()}; }

    private:
        // 入れる口は開始の手前で止まるので、開始まで済ませる Scene だけに開く
        friend class Scene;

        void RebuildFromJson(const nlohmann::json& scene, Scene& owner, const ActorFactoryFn& factory);

        void BeginStep() noexcept;
        void EndStep() noexcept;
        void UpdateActors();
        void PrepareRenderActors();
        void ScheduleAppeared();

        SceneActor* InsertFromJson(std::unique_ptr<SceneActor> obj, const nlohmann::json& entry, std::size_t index);

        //! objectId のアクターを Disappear してから、解放せずに一覧から外す
        [[nodiscard]] DetachedActor DetachByActorId(uint32 objectId, bool detachChildren = false);

        SceneActor* Reattach(DetachedActor detached);

        //! 並びが変わったので索引を捨てる
        void MarkIndexDirty() noexcept;
        //! 一覧に入れた後と外した後に呼び、全部のアクターに ActorRef の指す相手を取得し直させる
        void ResolveActorRefs();

        void MigrateWorldParentPoses();
        void ReleaseChildren(SceneActor& parent, std::vector<uint32>* detached = nullptr);

        void ApplyIdentityExceptPresence(SceneActor* obj, const ActorHeader& header);
        static void ApplyPresence(SceneActor* obj, const ActorHeader& header);

        std::vector<std::unique_ptr<SceneActor>> m_actors;
        std::vector<SceneActor*> m_scheduled;
        std::unordered_map<uint32, SceneActor*>
            m_index;
        bool m_indexDirty = true;
        uint32 m_nextActorId = 1;
        bool m_updating = false;
    };

}
