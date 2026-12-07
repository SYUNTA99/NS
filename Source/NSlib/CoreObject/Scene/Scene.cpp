#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/Reflection/ReflectedSubObjs.h"

#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/SubObjEntry.h"
#include "NSlib/CoreObject/Reflection/ActorBuilder.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/EntityActor.h"
#include "NSlib/CoreObject/Scene/SceneCamera.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "NSlib/CoreObject/SubObjs/Collider.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "NSlib/CoreObject/UIActor.h"
#include "NSlib/Gfx/Render/DebugDraw.h"
#include "NSlib/Gfx/Render/EffectSystem.h"
#include "NSlib/Core/Windows/Clock.h"

#include <algorithm>
#include <optional>
#include <string_view>
#include <vector>

namespace NS
{
    Scene::Scene()
    {
        m_mainCamera.SetUp({0.0f, 1.0f, 0.0f});
        m_cameraManager.SetCamera(&m_mainCamera);
        m_cameraManager.SetCollision(&m_physics);
        m_sounds.SetFullVolumeDistance(m_environment.soundFullVolumeDistance);
    }

    Scene::~Scene()
    {
        OnShutdown();
    }

    void Scene::StartPlay()
    {
        NS_ASSERT(!m_playing, "ResetFromJson を通らずに始めた");
        m_playing = true;
        OnStartPlay();
    }

    void Scene::ResetFromJson(nlohmann::json scene)
    {
        // 組み直した世界へ、派生が持つ前のプレイの状態を持ち込まない
        if (m_playing)
        {
            m_playing = false;
            OnStopPlay();
        }
        SetEnvironment(ReadSceneEnvironment(scene));
        EnsureUniqueActorIds(scene);
        RebuildSceneFrom(scene);
    }

    nlohmann::json Scene::ToJson() const
    {
        nlohmann::json scene = MakeSceneJson();
        WriteSceneEnvironment(scene, m_environment);
        SetSceneJsonNextActorId(scene, m_actors.NextActorId());
        nlohmann::json& objects = SceneJsonActors(scene);
        for (const SceneActor* obj : m_actors)
        {
            objects.push_back(ActorToJson(obj));
        }
        for (const nlohmann::json& object : m_unresolvedActors)
        {
            objects.push_back(object);
        }
        return scene;
    }

    void Scene::SetEnvironment(const SceneEnvironment& environment) noexcept
    {
        m_environment = environment;
        m_environment.soundFullVolumeDistance = ValidSoundFullVolumeDistance(environment.soundFullVolumeDistance);
        m_sounds.SetFullVolumeDistance(m_environment.soundFullVolumeDistance);
    }

    void Scene::SetSimulationEnabled(bool enabled) noexcept
    {
        m_simulationEnabled = enabled;
        m_simulationPaused = false;
        m_simulationStepFrames = 0;
        CancelStopScene();
    }

    void Scene::StepSimulation() noexcept
    {
        m_simulationPaused = true;
        m_simulationStepFrames += 1;
    }

    void Scene::RequestStopScene(const SceneActor* mover, int steps) noexcept
    {
        NS_ASSERT(mover != nullptr, "止め始めるアクターが無い");
        // 止めている間は先に止め始めたアクターが持つ
        if (m_stopSceneSteps > 0 && !IsStopSceneMover(mover))
        {
            return;
        }
        const uint32 moverId = mover->Id();
        // アドレスと id の両方を比べる理由は IsStopSceneMover と同じ
        const bool sameRequester =
            m_stopSceneRequested && mover == m_stopSceneRequester && moverId == m_stopSceneRequesterId;
        // 同じフレームに先にヒットストップを要求したアクターが持つ
        if (m_stopSceneRequested && !sameRequester && m_requestedStopSceneSteps > 0)
        {
            return;
        }
        if (steps <= 0)
        {
            m_requestedStopSceneSteps = 0;
        }
        else if (sameRequester)
        {
            m_requestedStopSceneSteps = std::max(m_requestedStopSceneSteps, steps);
        }
        else
        {
            m_requestedStopSceneSteps = steps;
        }
        m_stopSceneRequested = true;
        m_stopSceneRequester = mover;
        m_stopSceneRequesterId = moverId;
    }

    void Scene::ApplyStopSceneRequest() noexcept
    {
        if (!m_stopSceneRequested)
        {
            return;
        }
        m_stopSceneRequested = false;
        // 止めている間に頼めるのは止め始めたアクターだけなので、ここでは比べない
        if (m_requestedStopSceneSteps <= 0)
        {
            m_stopSceneSteps = 0;
            return;
        }
        m_stopSceneSteps = std::max(m_stopSceneSteps, m_requestedStopSceneSteps);
        m_stopSceneMover = m_stopSceneRequester;
        m_stopSceneMoverId = m_stopSceneRequesterId;
    }

    void Scene::CancelStopScene() noexcept
    {
        m_stopSceneSteps = 0;
        m_stopSceneRequested = false;
    }

    bool Scene::IsStopSceneMover(const SceneActor* actor) const noexcept
    {
        // id の無い JSON から読んだアクターは id が 0 で重なるので、アドレスも比べる
        return m_stopSceneSteps > 0 && actor == m_stopSceneMover && actor->Id() == m_stopSceneMoverId;
    }

    bool Scene::IsStopSceneRequester(const SceneActor* actor) const noexcept
    {
        // アドレスと id の両方を比べる理由は IsStopSceneMover と同じ
        return m_stopSceneRequested && m_requestedStopSceneSteps > 0 && actor == m_stopSceneRequester &&
               actor->Id() == m_stopSceneRequesterId;
    }

    float Scene::RenderAlpha(float frameAlpha) const noexcept
    {
        if (!m_simulationEnabled || m_simulationPaused)
        {
            return 1.0f;
        }
        return frameAlpha;
    }

    void Scene::StartSpawned(SceneActor* obj)
    {
        NS_ASSERT(obj != nullptr, "開始するアクターが無い");
        obj->Start();
        obj->InitAfterPlacement();
    }

    std::unique_ptr<SceneActor> Scene::BuildOrKeepUnresolved(const nlohmann::json& actorJson)
    {
        std::unique_ptr<SceneActor> built = ActorFromJson(actorJson, *this);
        const uint32 id = ActorJsonId(actorJson);
        std::vector<nlohmann::json>::iterator kept = std::find_if(
            m_unresolvedActors.begin(), m_unresolvedActors.end(), [id](const nlohmann::json& unresolved) {
                return ActorJsonId(unresolved) == id;
            });
        if (built)
        {
            if (kept != m_unresolvedActors.end())
            {
                m_unresolvedActors.erase(kept);
            }
            return built;
        }
        if (kept != m_unresolvedActors.end())
        {
            *kept = actorJson;
        }
        else
        {
            m_unresolvedActors.push_back(actorJson);
        }
        return nullptr;
    }

    SceneActor* Scene::SpawnFromJson(const nlohmann::json& actorJson, std::size_t index)
    {
        std::unique_ptr<SceneActor> built = BuildOrKeepUnresolved(actorJson);
        if (!built)
        {
            return nullptr;
        }
        SceneActor* raw = m_actors.InsertFromJson(std::move(built), actorJson, index);
        if (raw == nullptr)
        {
            return nullptr;
        }
        StartSpawned(raw);
        return raw;
    }

    SceneActor* Scene::ApplyFromJson(const nlohmann::json& snapshot,
                                     std::unique_ptr<SceneActor>* replaced,
                                     std::size_t spawnIndex)
    {
        NS_ASSERT(replaced != nullptr, "作り直した時の古いアクターを受ける先が無い");
        SceneActor* obj = m_actors.FindByActorId(ActorJsonId(snapshot));
        if (obj == nullptr)
        {
            return SpawnFromJson(snapshot, spawnIndex);
        }
        // サブオブジェクトはクラスで決まるので、同じクラスなら .actor が替わっても作り直さずに値を書き直せる
        const std::string_view actorFile = ActorJsonFile(snapshot);
        const std::string className = ActorFileLibrary::Get().ClassNameOf(actorFile);
        if (!className.empty() && className != obj->ClassName())
        {
            NS_LOG_ERROR(
                         "id {} の .actor {} のクラス {} が今の {} と違う",
                         obj->Id(),
                         actorFile,
                         className,
                         obj->ClassName());
            return nullptr;
        }
        const nlohmann::json* values = ActorFileLibrary::Get().Values(actorFile);
        if (values == nullptr)
        {
            return RebuildActorFromJson(snapshot, replaced);
        }
        const std::optional<nlohmann::json> merged = MergeLayer(*values, snapshot, FieldDestination::Scene, obj);
        if (!merged.has_value())
        {
            return RebuildActorFromJson(snapshot, replaced);
        }
        const nlohmann::json& object = *merged;
        const bool actorFileChanged = actorFile != obj->ActorFileName();
        const ActorHeader header = ReadActorHeader(snapshot);
        m_actors.ApplyIdentityExceptPresence(obj, header);
        ReadSceneOverrides(obj, snapshot);
        // 親の無い配置では親の欄自体が省かれる。
        const nlohmann::json* transform = SubObjFields(object, "Transform");
        const ActorRef parent = transform != nullptr ? FieldActorRef(*transform, PARENT_FIELD_NAME) : ActorRef{};
        bool written = obj->Transform().Parent().id != parent.id;
        obj->Transform().m_parent = parent;
        ForEachReflectedSubObj(obj, [&](const SubObjInfo& field, Object* subObj) {
            const nlohmann::json* fields = SubObjFields(object, field.key);
            if (fields == nullptr || SerializeSubObjFields(subObj) == *fields)
            {
                return;
            }
            (void)ApplyJsonFields(subObj, *fields);
            written = true;
        });
        if (actorFileChanged)
        {
            obj->ReloadActorFileOnlyValues();
        }
        if (written || actorFileChanged)
        {
            obj->ValidateParent();
            obj->ReloadAssets();
        }
        // 出す時は今の姿で当たりと補間の前の値を揃えるので、JSON の値を全部当ててから出す
        ActorList::ApplyPresence(obj, header);
        // 書き換えたフィールドに ActorRef があれば、指す相手を取得し直す
        if (written)
        {
            obj->ResolveActorRefs();
        }
        return obj;
    }

    SceneActor* Scene::RebuildActorFromJson(const nlohmann::json& snapshot, std::unique_ptr<SceneActor>* replaced)
    {
        // 古いアクターは解放せずに呼び出し元へ渡す
        DetachedActor detached = m_actors.DetachByActorId(ActorJsonId(snapshot));
        if (!detached.actor)
        {
            return nullptr;
        }
        *replaced = std::move(detached.actor);
        // 組めない姿は居ない姿として扱い、JSON は BuildOrKeepUnresolved が持つ
        std::unique_ptr<SceneActor> built = BuildOrKeepUnresolved(snapshot);
        if (!built)
        {
            return nullptr;
        }
        SceneActor* raw = m_actors.InsertFromJson(std::move(built), snapshot, detached.index);
        if (raw == nullptr)
        {
            return nullptr;
        }
        StartSpawned(raw);
        return raw;
    }

    void Scene::RemoveActor(uint32 objectId)
    {
        m_actors.RemoveByActorId(objectId);
        std::erase_if(m_unresolvedActors, [objectId](const nlohmann::json& unresolved) {
            return ActorJsonId(unresolved) == objectId;
        });
    }

    DetachedActor Scene::DetachActor(uint32 objectId)
    {
        DetachedActor detached = m_actors.DetachByActorId(objectId, true);
        std::erase_if(m_unresolvedActors, [objectId](const nlohmann::json& unresolved) {
            return ActorJsonId(unresolved) == objectId;
        });
        return detached;
    }

    SceneActor* Scene::ReattachActor(DetachedActor detached)
    {
        NS_ASSERT(
                  !detached.actor || detached.actor->OwningScene() == this,
                  "別のシーンから外したアクターを戻そうとしている");
        return m_actors.Reattach(std::move(detached));
    }

    void Scene::ClearEffects() noexcept
    {
        Gfx::EffectSystem* effects = m_sceneRenderer.Effects();
        if (effects != nullptr)
        {
            effects->StopAll();
            effects->Update(0.0f);
        }
    }

    void Scene::ClearWorld()
    {
        ClearViewEffects();
        m_padRumble.Clear();
        Fade().Cancel();
        m_actors.Clear();
        m_unresolvedActors.clear();
        ClearEffects();
#if !defined(NS_SHIPPING)
        Gfx::ClearDebugDraw();
#endif
    }

    void Scene::RebuildSceneFrom(const nlohmann::json& scene)
    {
        ClearWorld();
        // 仮想カメラの付け外しは、所有者の SceneActor が OnInit / OnEndPlay で行う
        m_actors.RebuildFromJson(
            scene, *this, [this](const nlohmann::json& entry) { return BuildOrKeepUnresolved(entry); });
        m_physics.OptimizeBroadPhase();
    }

    void Scene::OnUpdate()
    {
        ApplyStopSceneRequest();
        if (!m_simulationEnabled)
        {
            m_actors.SnapshotActors();
            m_actors.SyncColliders(m_physics);
            m_actors.SyncShadows();
            return;
        }

        if (m_simulationPaused)
        {
            if (m_simulationStepFrames <= 0)
            {
                m_actors.SnapshotActors();
                m_actors.SyncColliders(m_physics);
                m_actors.SyncShadows();
                return;
            }
            m_simulationStepFrames -= 1;
        }

        // 補間描画用
        m_actors.SnapshotActors();
#if !defined(NS_SHIPPING)
        Gfx::BeginDebugDrawStep();
#endif
        // フレームの間はアクターを解放しない
        m_actors.BeginStep();
        if (IsSceneStopped())
        {
            StepStopped();
        }
        else
        {
            StepWorld();
        }
        m_actors.EndStep();
        m_actors.RemoveDestroyed();
        // 影は、動く床・物理・ゲームの流れの瞬間移動まで全部動いた後の地面を探す
        m_actors.SyncShadows();
        // フレームの途中で CancelStopScene が解いた時は数えない
        if (m_stopSceneSteps > 0)
        {
            m_stopSceneSteps -= 1;
        }
    }

    void Scene::StepWorld()
    {
        m_actors.UpdateActors();
        m_actors.SyncColliders(m_physics, true);
        // Jolt の broadphase の木は、アクターが全部動いた後で組み直す
        m_physics.Update(OS::FrameTimer::FixedDelta());
        CheckTriggers();
        OnSceneUpdate();
        StepView();
    }

    void Scene::ClearTriggerOverlaps() noexcept
    {
        for (SceneActor* actor : m_actors)
        {
            ForEachReflectedSubObj<Collider>(actor, [](Collider& collider) { collider.ClearOverlaps(); });
        }
    }

    void Scene::CheckTriggers()
    {
        for (SceneActor* triggerOwner : m_actors)
        {
            ForEachReflectedSubObj<Collider>(triggerOwner, [this, triggerOwner](Collider& collider) {
                if (!collider.IsCollisionEnabled() || !collider.IsTrigger())
                {
                    return;
                }
                if (!triggerOwner->IsAppeared())
                {
                    collider.ClearOverlaps();
                    return;
                }
                // 中に居たままシーンから外れた相手は下の判定で調べないので、ここでオーバーラップリストから外す
                collider.ForgetOverlapsIf(
                    [this](uint32 actorId) { return m_actors.FindByActorId(actorId) == nullptr; });
                for (SceneActor* candidate : m_actors)
                {
                    if (candidate == triggerOwner)
                    {
                        continue;
                    }
                    EntityActor* entity = Cast<EntityActor>(candidate);
                    if (entity == nullptr || entity->GetCharaCtrl() == nullptr)
                    {
                        continue;
                    }
                    if (!entity->IsAppeared() || !triggerOwner->IsAppeared() || !collider.IsCollisionEnabled() || !collider.IsTrigger())
                    {
                        collider.SetOverlapping(entity->Id(), false);
                        continue;
                    }
                    const bool inside = collider.OverlapsCapsule(
                        triggerOwner->Transform().WorldMatrix(), entity->GetCharaCtrl()->WorldCapsule());
                    const bool wasInside = collider.IsOverlapping(entity->Id());
                    collider.SetOverlapping(entity->Id(), inside);
                    if (!inside)
                    {
                        continue;
                    }
                    if (wasInside)
                    {
                        triggerOwner->OnTriggerStay(entity);
                    }
                    else
                    {
                        triggerOwner->OnTriggerEnter(entity);
                    }
                }
            });
        }
    }

    void Scene::StepStopped()
    {
        m_actors.UpdateActors();
        m_actors.SyncColliders(m_physics, true);
        StepViewStopped();
    }

    void Scene::StepView()
    {
        StepViewStopped();
        // エフェクトの世界は同じフレームのアクターが出した演出を受けてから進む
        m_sceneRenderer.Update();
    }

    void Scene::StepViewStopped()
    {
        // 仮想カメラはアクターと OnSceneUpdate が動かした後の相手を追い、続けて選び直す
        m_cameraManager.Update();
        m_ui.Update();
        m_fade.Update(OS::FrameTimer::FixedDelta());
        // 画面の演出と振動は、アクターの PrepareRender の後に進める
        m_actors.PrepareRenderActors();
        OnSceneVisualUpdate();
        m_padRumble.Update();
        m_sounds.Update();
    }

    void Scene::OnShutdown()
    {
        ClearWorld();
        m_cameraManager.SetCamera(nullptr);
    }

    void Scene::OnRender()
    {
        // 世界が実時間で進まない間は、前の固定フレームからの経過の割合に意味が無い
        const float alpha = RenderAlpha(OS::FrameTimer::Alpha());
        // 姿勢はビューに依らないので 1 フレームに 1 回
        if (m_simulationEnabled)
        {
            m_cameraManager.Evaluate(alpha);
        }
        m_sceneRenderer.Render(m_mainCamera, m_ui, m_fade, m_environment.skybox, alpha);
    }

    SceneRenderer* Scene::GetSceneRenderer() const noexcept
    {
        return const_cast<SceneRenderer*>(&m_sceneRenderer);
    }

    CameraManager* Scene::GetCameraManager() const noexcept
    {
        return const_cast<CameraManager*>(&m_cameraManager);
    }

    Gfx::EffectSystem* Scene::GetEffectSystem() const noexcept { return m_sceneRenderer.Effects(); }

    void Scene::SetAudioDevice(Audio::AudioDevice* device) noexcept
    {
        if (device != m_audioDevice)
        {
            // GetSoundSystem が nullptr を返すようになると、番号を持つ側が止められなくなる
            m_sounds.StopAll();
        }
        m_audioDevice = device;
    }

    Audio::SoundSystem* Scene::GetSoundSystem() noexcept
    {
        if (m_audioDevice == nullptr)
        {
            return nullptr;
        }
        return &m_sounds;
    }

    SceneCamera* Scene::MainCamera() noexcept { return &m_mainCamera; }
}
