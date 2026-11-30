#include "Editor/EditorActors.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/SubObjs/BoxCollider.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/SubObjs/SphereCollider.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/ReflectedSubObjs.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/Core/Windows/FileSystem.h"
#include "TestActorFile.h"
#include "TestLogCapture.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{
    class PlainSubObj final : public NS::Object
    {};

    class OrderActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_BEGIN(OrderActor, NS::SceneActor)
        NS_SUBOBJ(first, "First")
        NS_SUBOBJ(second, "Second")
        NS_REFLECT_END()

        std::unique_ptr<PlainSubObj> first;
        std::unique_ptr<PlainSubObj> second;
        NS::BoxCollider* box = nullptr;
        NS::SphereCollider* refused = nullptr;

    protected:
        void OnInit() override
        {
            CreateSubObj(first);
            box = CreateSubObj<NS::Collider, NS::BoxCollider>(m_collider);
            CreateSubObj(second);
            CreateSubObj(m_model);
            refused = CreateSubObj<NS::Collider, NS::SphereCollider>(m_collider);
        }
    };

    class NameClashActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_BEGIN(NameClashActor, NS::SceneActor)
        NS_SUBOBJ(clash, "Model")
        NS_REFLECT_END()

        NS::Model* model = nullptr;
        std::unique_ptr<PlainSubObj> clash;

    protected:
        void OnInit() override
        {
            CreateSubObj(clash);
            model = CreateSubObj(m_model);
        }
    };

    // 基底の OnInit を呼ばずに、共通の部分を InitShape に出す
    class MiddleActor : public NS::SceneActor
    {
    protected:
        void OnInit() override
        {
            InitShape();
            CreateSubObj<NS::Collider, NS::BoxCollider>(m_collider);
        }
        void InitShape() { CreateSubObj(m_model); }
    };

    class GrandActor final : public MiddleActor
    {
    protected:
        void OnInit() override
        {
            InitShape();
            CreateSubObj<NS::Collider, NS::SphereCollider>(m_collider);
        }
    };

    // Init は作る関数だけが呼ぶ。外から呼べると、1 つの個体に 2 回書ける
    template <class TActor = NS::SceneActor> void CheckInitIsClosed()
    {
        static_assert(!requires(TActor& actor) { actor.Init(); });
    }

    // シーンへ入れる口はアクターの JSON (SpawnFromJson) だけ。型から作る口があると .actor を通らないアクターが入り、
    // 外で作った個体を受ける口があると Init していない個体が一覧に入る
    template <class TScene = NS::Scene> void CheckSceneBuildsItsOwnActors()
    {
        static_assert(!requires(TScene& scene) { scene.template SpawnActor<NS::SceneActor>(std::string{}); });
        static_assert(!requires(TScene& scene, std::unique_ptr<NS::SceneActor> actor) {
            scene.SpawnActor(std::move(actor), std::string{});
        });
        static_assert(!requires(TScene& scene, std::unique_ptr<NS::SceneActor> actor) {
            scene.AdoptActor(std::move(actor), std::string{});
        });
    }

} // namespace

class SubObjInitProbeActor final : public NS::SceneActor
{
public:
    int inits = 0;
    NS_REFLECT_NONE(SubObjInitProbeActor, NS::SceneActor)

protected:
    void OnInit() override
    {
        ++inits;
        CreateSubObj(m_model);
    }
};
NS_CLASS(SubObjInitProbeActor)

// 素材を読んだ時に、シーンの一覧に居たか・始まっていたかを控える
class AssetTimingProbeActor final : public NS::SceneActor
{
public:
    int loads = 0;
    bool inListAtLoad = false;
    bool startedAtLoad = false;
    bool started = false;

    NS_REFLECT_NONE(AssetTimingProbeActor, NS::SceneActor)

    void OnStart() override
    {
        started = true;
        NS::SceneActor::OnStart();
    }

protected:
    void OnAssetsLoaded() override
    {
        NS::SceneActor::OnAssetsLoaded();
        ++loads;
        startedAtLoad = started;
        // 型から湧かす道は一覧へ入る時に id を振るので、id で引かずに一覧を端から見る
        inListAtLoad = false;
        const NS::Scene* scene = OwningScene();
        if (scene == nullptr)
        {
            return;
        }
        for (const NS::SceneActor* actor : scene->Actors())
        {
            if (actor == this)
            {
                inListAtLoad = true;
            }
        }
    }
};
NS_CLASS(AssetTimingProbeActor)

TEST(SubObj, CreateEnumeratesRootThenSlotsThenDerivedInCreationOrder)
{
    const TestLogCapture log;
    const std::unique_ptr<OrderActor> actor = NS::CreateActor<OrderActor>();
    EXPECT_EQ(log.ErrorCount(), 1);
    ASSERT_NE(actor->first, nullptr);
    ASSERT_NE(actor->second, nullptr);
    ASSERT_NE(actor->ColliderSubObj(), nullptr);
    std::vector<std::string> names;
    NS::ForEachReflectedSubObj(actor.get(), [&](const NS::SubObjInfo& field, const NS::Object* part) {
        if (std::string_view{field.key} == "First")
        {
            EXPECT_EQ(part, actor->first.get());
        }
        if (std::string_view{field.key} == "Collider")
        {
            EXPECT_EQ(part, actor->ColliderSubObj());
        }
        names.push_back(field.key);
    });
    EXPECT_EQ(names, (std::vector<std::string>{"Transform", "Model", "Collider", "First", "Second"}));
}

TEST(SubObj, SecondCreateInTheSameSlotIsRefused)
{
    const TestLogCapture log;
    const std::unique_ptr<OrderActor> actor = NS::CreateActor<OrderActor>();
    EXPECT_EQ(log.ErrorCount(), 1);
    EXPECT_EQ(actor->refused, nullptr);
    EXPECT_EQ(actor->ColliderSubObj(), actor->box);
}

TEST(SubObj, SlotIsRefusedWhenItsNameIsTaken)
{
    const TestLogCapture log;
    const std::unique_ptr<NameClashActor> actor = NS::CreateActor<NameClashActor>();
    EXPECT_EQ(log.ErrorCount(), 1);
    EXPECT_EQ(actor->model, nullptr);
    EXPECT_EQ(actor->ModelSubObj(), nullptr);
}

TEST(SubObj, GrandchildReplacesTheCollisionTypeChosenByTheMiddleBase)
{
    const std::unique_ptr<MiddleActor> middle = NS::CreateActor<MiddleActor>();
    EXPECT_NE(NS::Cast<NS::BoxCollider>(middle->ColliderSubObj()), nullptr);

    const std::unique_ptr<GrandActor> grand = NS::CreateActor<GrandActor>();
    EXPECT_NE(NS::Cast<NS::SphereCollider>(grand->ColliderSubObj()), nullptr);
    EXPECT_NE(grand->ModelSubObj(), nullptr);
}

TEST(SubObj, OnlyTheBuildersCanInitAndEnterAnActor)
{
    CheckInitIsClosed();
    CheckSceneBuildsItsOwnActors();
}

TEST(SubObj, EveryBuildPathRunsOnInitExactlyOnce)
{
    const ScopedActorFile probeFile{"SubObjInitProbeActor", CodeValuesActorFile("SubObjInitProbeActor")};
    NS::Scene scene;
    const std::unique_ptr<SubObjInitProbeActor> loose = NS::CreateActor<SubObjInitProbeActor>();
    EXPECT_EQ(loose->inits, 1);

    const SubObjInitProbeActor* fromJson =
        NS::Cast<SubObjInitProbeActor>(scene.SpawnFromJson(NS::Ed::MakePrototypeJson<SubObjInitProbeActor>()));
    ASSERT_NE(fromJson, nullptr);
    EXPECT_EQ(fromJson->inits, 1);
    EXPECT_NE(fromJson->ModelSubObj(), nullptr);

    const std::unique_ptr<NS::SceneActor> baselineOwned = ActorFromFile("SubObjInitProbeActor");
    ASSERT_NE(baselineOwned, nullptr);
    const NS::SceneActor& baseline = *baselineOwned;
    const SubObjInitProbeActor* probe = NS::Cast<SubObjInitProbeActor>(&baseline);
    ASSERT_NE(probe, nullptr);
    EXPECT_EQ(probe->inits, 1);
    EXPECT_NE(probe->ModelSubObj(), nullptr);
}

// どの道で作っても、素材は欄を書いた後・一覧に入る前・OnStart の前に 1 回だけ読む
TEST(SubObj, EveryBuildPathLoadsAssetsOnceBeforeEnteringTheScene)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::AssetManagerScope useAssets{assets};
    const ScopedActorFile probeFile{"AssetTimingProbeActor", CodeValuesActorFile("AssetTimingProbeActor")};
    NS::Scene scene;
    const auto check = [](const NS::SceneActor* built, const char* path) {
        SCOPED_TRACE(path);
        const AssetTimingProbeActor* actor = NS::Cast<AssetTimingProbeActor>(built);
        ASSERT_NE(actor, nullptr);
        EXPECT_EQ(actor->loads, 1);
        EXPECT_FALSE(actor->inListAtLoad);
        EXPECT_FALSE(actor->startedAtLoad);
        EXPECT_TRUE(actor->started);
    };

    nlohmann::json placed = NS::Ed::MakePrototypeJson<AssetTimingProbeActor>();
    NS::SetActorJsonId(placed, 1);
    nlohmann::json doc = NS::MakeSceneJson();
    NS::SceneJsonActors(doc).push_back(placed);
    scene.ResetFromJson(doc);
    check(scene.Actors().FindByActorId(1), "組み直し");

    check(scene.SpawnFromJson(NS::Ed::MakePrototypeJson<AssetTimingProbeActor>()), "JSON から湧かす");
}

// AssetManager を差していない間も素材を読む道を通る。試しも本番と同じ順を通る
TEST(SubObj, ActorLoadsAssetsWithoutAssetManagerScope)
{
    NS::Scene scene;
    const AssetTimingProbeActor* actor = SpawnFromActorFile<AssetTimingProbeActor>(scene, "AssetTimingProbeActor");
    ASSERT_NE(actor, nullptr);
    EXPECT_EQ(actor->loads, 1);
}

TEST(SubObj, PrototypeJsonListsTheSubObjsInit)
{
    const nlohmann::json prototype = NS::Ed::MakePrototypeJson<SubObjInitProbeActor>();
    EXPECT_NE(NS::SubObjFields(prototype, "Model"), nullptr);
}
