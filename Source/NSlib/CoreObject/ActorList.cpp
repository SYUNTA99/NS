#include "NSlib/CoreObject/ActorList.h"
#include "NSlib/Core/Types.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/CoreObject/SubObjs/Collider.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

namespace NS
{
    ActorList::ActorList() = default;
    ActorList::~ActorList()
    {
        Clear();
    }

    void ActorList::RebuildFromJson(const nlohmann::json& scene, Scene& owner, const ActorFactoryFn& factory)
    {
        // Clear が断った後に組むと古いアクターの後ろへ新しいアクターが並ぶので、組む前にここで断る
        if (m_updating)
        {
            NS_LOG_ERROR(Scene, "ActorList::RebuildFromJson: 1 歩の更新の最中に呼ばれたので組み直しを断った");
            return;
        }

        Clear();

        // カウンタは 1 始まりでファイルの id を知らない
        const nlohmann::json& objects = SceneJsonActors(scene);
        m_nextActorId = std::max(m_nextActorId, NextFreeActorId(scene));

        m_actors.reserve(objects.size());

        if (factory)
        {
            std::vector<bool> active;
            active.reserve(objects.size());
            // 先に全 object を組んで、開始は後段でまとめて行う
            for (const nlohmann::json& entry : objects)
            {
                std::unique_ptr<SceneActor> obj = factory(entry);
                if (!obj)
                {
                    continue;
                }

                // サブオブジェクトはシーンの仕組みを OnInit で受け取り済み
                NS_ASSERT(Scene,
                          obj->OwningScene() == &owner,
                          "ActorList::RebuildFromJson: {} はこのシーンで作られていない",
                          obj->ClassName());
                const ActorHeader header = ReadActorHeader(entry);
                ApplyIdentityExceptPresence(obj.get(), header);
                active.push_back(header.active);
                m_actors.push_back(std::move(obj));
            }

            MarkIndexDirty();
            if (SceneJsonUsesWorldParentPoses(scene))
            {
                MigrateWorldParentPoses();
            }
            for (std::size_t i = 0; i < m_actors.size(); ++i)
            {
                m_actors[i]->ValidateParent();
                ApplyPresence(m_actors[i].get(), ActorHeader{.active = active[i]});
            }
            for (const std::unique_ptr<SceneActor>& actor : m_actors)
            {
                actor->Start();
            }
            // 全てのアクターが開始してから、揃っている前提の用意をさせる
            for (std::unique_ptr<SceneActor>& objPtr : m_actors)
            {
                objPtr->InitAfterPlacement();
            }
        }
    }

    void ActorList::MigrateWorldParentPoses()
    {
        std::vector<std::pair<SceneActor*, Transform::Pose>> relative;
        for (const std::unique_ptr<SceneActor>& actor : m_actors)
        {
            if (const SceneActor* parent = actor->ParentActor())
            {
                const Transform& childPose = actor->Transform();
                const Transform& parentPose = parent->Transform();
                relative.emplace_back(actor.get(),
                                      Transform::RelativePose({childPose.LocalPosition(), childPose.LocalRotation()},
                                                              {parentPose.LocalPosition(), parentPose.LocalRotation()}));
            }
        }
        for (const auto& [actor, pose] : relative)
        {
            actor->Transform().SetLocalPosition(pose.position);
            actor->Transform().SetLocalRotation(pose.rotation);
            actor->AddSceneOverride("Transform", k_PositionFieldName);
            actor->AddSceneOverride("Transform", k_RotationFieldName);
        }
    }

    void ActorList::ReleaseChildren(SceneActor& parent, std::vector<uint32>* detached)
    {
        for (const std::unique_ptr<SceneActor>& actor : m_actors)
        {
            if (actor->Transform().Parent().id == parent.Id() && actor.get() != &parent)
            {
                (void)actor->SetParent(nullptr);
                if (detached != nullptr)
                {
                    detached->push_back(actor->Id());
                }
            }
        }
    }

    void ActorList::RemoveByActorId(uint32 objectId)
    {
        // フレームの最中に解放すると、そのフレームで後に呼ぶ予定の生ポインタが破棄済みになる
        if (m_updating)
        {
            NS_LOG_ERROR(
                Scene, "ActorList::RemoveByActorId: 1 歩の更新の最中に呼ばれたので id {} の解放を断った", objectId);
            return;
        }

        if (objectId == k_NoActorId)
        {
            return;
        }

        for (std::vector<std::unique_ptr<SceneActor>>::iterator it = m_actors.begin(); it != m_actors.end(); ++it)
        {
            if ((*it)->Id() != objectId)
            {
                continue;
            }

            ReleaseChildren(**it);
            (*it)->OnEndPlay();
            MarkIndexDirty();
            m_actors.erase(it);
            ResolveActorRefs();
            return;
        }
    }

    DetachedActor ActorList::DetachByActorId(uint32 objectId, bool detachChildren)
    {
        // フレームの最中に外すと、そのフレームで後に呼ぶ予定の生ポインタが一覧の外を指す
        if (m_updating)
        {
            NS_LOG_ERROR(
                Scene, "ActorList::DetachByActorId: 1 歩の更新の最中に呼ばれたので id {} を外すのを断った", objectId);
            return DetachedActor{};
        }

        const std::size_t index = IndexOfActorId(objectId);
        if (index >= m_actors.size())
        {
            return DetachedActor{};
        }

        DetachedActor detached;
        detached.index = index;
        detached.wasAppeared = m_actors[index]->IsAppeared();
        if (detachChildren)
        {
            ReleaseChildren(*m_actors[index], &detached.children);
        }
        m_actors[index]->Disappear();
        detached.actor = std::move(m_actors[index]);
        m_actors.erase(m_actors.begin() + static_cast<std::ptrdiff_t>(index));
        MarkIndexDirty();
        ResolveActorRefs();
        return detached;
    }

    SceneActor* ActorList::Reattach(DetachedActor detached)
    {
        if (!detached.actor)
        {
            return nullptr;
        }
        NS_ASSERT(Scene,
                  FindByActorId(detached.actor->Id()) == nullptr,
                  "id {} のアクターが一覧に居るのに、外した物を戻そうとしている",
                  detached.actor->Id());

        SceneActor* raw = detached.actor.get();
        const std::size_t index = std::min(detached.index, m_actors.size());
        m_actors.insert(m_actors.begin() + static_cast<std::ptrdiff_t>(index), std::move(detached.actor));
        MarkIndexDirty();
        for (const uint32 id : detached.children)
        {
            SceneActor* child = FindByActorId(id);
            if (child != nullptr && !child->Transform().Parent().IsSet())
            {
                (void)child->SetParent(raw);
            }
        }
        ResolveActorRefs();
        if (detached.wasAppeared)
        {
            raw->Appear();
        }
        return raw;
    }

    void ActorList::RemoveDestroyed()
    {
        if (m_updating)
        {
            NS_LOG_ERROR(Scene,
                         "ActorList::RemoveDestroyed: 1 歩の更新の最中に呼ばれたので Destroy した個体の解放を断った");
            return;
        }
        for (const std::unique_ptr<SceneActor>& actor : m_actors)
        {
            const SceneActor* parent = actor->ParentActor();
            if (parent != nullptr && parent->IsPendingDestroy())
            {
                (void)actor->SetParent(nullptr);
            }
        }
        const std::size_t removed = std::erase_if(m_actors, [](const std::unique_ptr<SceneActor>& obj) {
            if (!obj->IsPendingDestroy())
            {
                return false;
            }
            obj->OnEndPlay();
            return true;
        });
        if (removed > 0)
        {
            MarkIndexDirty();
            ResolveActorRefs();
        }
    }

    SceneActor* ActorList::ActorAt(std::size_t index) const noexcept
    {
        if (index >= m_actors.size())
        {
            return nullptr;
        }
        return m_actors[index].get();
    }

    SceneActor* ActorList::FindByActorId(uint32 objectId) noexcept
    {
        if (objectId == k_NoActorId)
        {
            return nullptr;
        }

        if (m_indexDirty)
        {
            for (std::unique_ptr<SceneActor>& obj : m_actors)
            {
                if (obj->Id() != k_NoActorId)
                {
                    m_index.emplace(obj->Id(), obj.get());
                }
            }
            m_indexDirty = false;
        }

        const std::unordered_map<uint32, SceneActor*>::iterator it = m_index.find(objectId);
        if (it == m_index.end())
        {
            return nullptr;
        }
        return it->second;
    }

    void ActorList::MarkIndexDirty() noexcept
    {
        m_index.clear();
        m_indexDirty = true;
    }

    void ActorList::ResolveActorRefs()
    {
        for (const std::unique_ptr<SceneActor>& actor : m_actors)
        {
            actor->ResolveActorRefs();
        }
    }

    SceneActor* ActorList::FindActor(ActorRef ref) noexcept { return FindByActorId(ref.id); }

    void ActorList::SyncColliders(Phys::PhysicsSystem& physics, bool parentedOnly)
    {
        for (const std::unique_ptr<SceneActor>& actor : m_actors)
        {
            Collider* collider = actor->ColliderSubObj();
            if (collider != nullptr && actor->IsAppeared() && (!parentedOnly || actor->Transform().Parent().IsSet()))
            {
                collider->SyncToPhysics(actor->Transform().WorldMatrix(), physics);
            }
        }
    }

    void ActorList::SyncShadows()
    {
        for (const std::unique_ptr<SceneActor>& actor : m_actors)
        {
            // 消えている物の影は描かないので探さない
            if (actor->IsAppeared())
            {
                actor->UpdateShadowGround();
            }
        }
    }

    void ActorList::SnapshotActors()
    {
        for (std::unique_ptr<SceneActor>& obj : m_actors)
        {
            obj->SnapshotForInterpolation();
        }
    }

    void ActorList::BeginStep() noexcept
    {
        NS_ASSERT(Scene, !m_updating, "1 歩の更新を入れ子で呼んでいる");
        m_updating = true;
    }

    void ActorList::EndStep() noexcept { m_updating = false; }

    void ActorList::ScheduleAppeared()
    {
        NS_ASSERT(Scene, m_updating, "BeginStep の前にアクターを回している");
        m_scheduled.clear();
        for (const std::unique_ptr<SceneActor>& obj : m_actors)
        {
            if (obj->IsAppeared())
            {
                m_scheduled.push_back(obj.get());
            }
        }
    }

    void ActorList::UpdateActors()
    {
        ScheduleAppeared();
        if (std::any_of(m_scheduled.begin(), m_scheduled.end(), [](const SceneActor* actor) {
                return actor->Transform().Parent().IsSet();
            }))
        {
            // コードで子の世界座標を読む時も、このフレームに更新された親の姿勢を使えるようにする。
            std::vector<SceneActor*> parentFirst;
            parentFirst.reserve(m_scheduled.size());
            std::unordered_set<const SceneActor*> visited;
            std::vector<SceneActor*> chain;
            for (SceneActor* actor : m_scheduled)
            {
                for (SceneActor* current = actor; current != nullptr && visited.insert(current).second;
                     current = current->ParentActor())
                {
                    if (current->IsAppeared())
                    {
                        chain.push_back(current);
                    }
                }
                parentFirst.insert(parentFirst.end(), chain.rbegin(), chain.rend());
                chain.clear();
            }
            m_scheduled.swap(parentFirst);
        }
        for (SceneActor* actor : m_scheduled)
        {
            // 解放の口はフレームの間は断るので、積んだ生ポインタは生きている
            if (!actor->IsAppeared())
            {
                continue;
            }
            actor->Update();
        }
    }

    void ActorList::PrepareRenderActors()
    {
        ScheduleAppeared();
        for (SceneActor* actor : m_scheduled)
        {
            if (!actor->IsAppeared())
            {
                continue;
            }
            actor->PrepareRender();
        }
    }

    void ActorList::ApplyIdentityExceptPresence(SceneActor* obj, const ActorHeader& header)
    {
        NS_ASSERT(Scene, obj != nullptr, "ActorList::ApplyIdentityExceptPresence: 写す先のアクターが無い");
        obj->SetId(header.id);
        ChangeActorFile(obj, header.actorFile);
        RenameActor(obj, header.name);
    }

    void ActorList::ChangeActorFile(SceneActor* obj, std::string_view actorFileName)
    {
        NS_ASSERT(Scene, obj != nullptr, "ActorList::ChangeActorFile: .actor の名前を書くアクターが無い");
        obj->m_actorFileName = actorFileName;
    }

    void ActorList::ApplyPresence(SceneActor* obj, const ActorHeader& header)
    {
        NS_ASSERT(Scene, obj != nullptr, "ActorList::ApplyPresence: 写す先のアクターが無い");
        if (header.active)
        {
            obj->Appear();
        }
        else
        {
            obj->Disappear();
        }
    }

    SceneActor* ActorList::InsertFromJson(std::unique_ptr<SceneActor> obj,
                                          const nlohmann::json& entry,
                                          std::size_t index)
    {
        if (!obj)
        {
            return nullptr;
        }
        // 組み直さずに 1 体だけ入れるので、読込の一意化を通らない
        const ActorHeader header = ReadActorHeader(entry);
        ApplyIdentityExceptPresence(obj.get(), header);
        m_nextActorId = std::max(m_nextActorId, obj->Id() + 1);

        SceneActor* raw = obj.get();
        index = std::min(index, m_actors.size());
        m_actors.insert(m_actors.begin() + static_cast<std::ptrdiff_t>(index), std::move(obj));
        MarkIndexDirty();
        raw->ValidateParent();
        ApplyPresence(raw, header);
        ResolveActorRefs();
        return raw;
    }

    std::size_t ActorList::IndexOfActorId(uint32 objectId) const noexcept
    {
        if (objectId == k_NoActorId)
        {
            return m_actors.size();
        }
        for (std::size_t i = 0; i < m_actors.size(); ++i)
        {
            if (m_actors[i]->Id() == objectId)
            {
                return i;
            }
        }
        return m_actors.size();
    }

    void ActorList::RenameActor(SceneActor* obj, std::string_view name)
    {
        NS_ASSERT(Scene, obj != nullptr, "ActorList::RenameActor: 名前を変えるアクターが無い");
        std::unordered_set<std::string> used;
        used.reserve(m_actors.size());
        for (const std::unique_ptr<SceneActor>& existing : m_actors)
        {
            if (existing.get() != obj)
            {
                used.insert(existing->Name());
            }
        }
        obj->SetName(MakeUniqueActorName(name, used));
    }

    void ActorList::Clear()
    {
        if (m_updating)
        {
            NS_LOG_ERROR(Scene, "ActorList::Clear: 1 歩の更新の最中に呼ばれたのでアクターの解放を断った");
            return;
        }

        for (std::vector<std::unique_ptr<SceneActor>>::reverse_iterator it = m_actors.rbegin(); it != m_actors.rend();
             ++it)
        {
            (*it)->OnEndPlay();
        }
        MarkIndexDirty();
        m_actors.clear();
    }

}
