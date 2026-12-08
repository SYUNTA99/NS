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
        NS_REFLECT_CLASS(OrderActor, NS::SceneActor)

        NS_SUBOBJ("First", first);
        std::unique_ptr<PlainSubObj> first;
        NS_SUBOBJ("Second", second);
        std::unique_ptr<PlainSubObj> second;
        NS::BoxCollider* box = nullptr;
        NS::SphereCollider* refused = nullptr;

    protected:
        void OnInit() override
        {
            CreateSubObj(second);
            box = CreateSubObj<NS::Collider, NS::BoxCollider>(m_collider);
            CreateSubObj(first);
            CreateSubObj(m_model);
            refused = CreateSubObj<NS::Collider, NS::SphereCollider>(m_collider);
        }
    };

    class NameClashActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_CLASS(NameClashActor, NS::SceneActor)

        NS::Model* model = nullptr;
        NS_SUBOBJ("Model", clash);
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

    template <class TActor = NS::SceneActor> void CheckInitIsClosed()
    {
        static_assert(!requires(TActor& actor) { actor.Init(); });
    }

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

}

class SubObjInitProbeActor final : public NS::SceneActor
{
public:
    int inits = 0;
    NS_REFLECT_CLASS(SubObjInitProbeActor, NS::SceneActor)

protected:
    void OnInit() override
    {
        ++inits;
        CreateSubObj(m_model);
    }
};
NS_CLASS(SubObjInitProbeActor)

// 素材を読んだ時に、シーンの一覧に居たか・始まっていたかを保存する
class AssetTimingProbeActor final : public NS::SceneActor
{
public:
    int loads = 0;
    bool inListAtLoad = false;
    bool startedAtLoad = false;
    bool started = false;

    NS_REFLECT_CLASS(AssetTimingProbeActor, NS::SceneActor)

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
        // 型から湧かす経路は一覧へ入る時に id を振るので、id で引かずに一覧を端から見る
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

TEST(SubObj, EnumeratesBaseThenDerivedInDeclarationOrder)
{
    const TestLogCapture log;
    const std::unique_ptr<OrderActor> actor = NS::CreateActor<OrderActor>();
    EXPECT_EQ(log.ErrorCount(), 1);
    ASSERT_NE(actor->first, nullptr);
    ASSERT_NE(actor->second, nullptr);
    ASSERT_NE(actor->GetCollider(), nullptr);
    std::vector<std::string> names;
    NS::ForEachReflectedSubObj(actor.get(), [&](const NS::SubObjInfo& field, const NS::Object* part) {
        if (std::string_view{field.key} == "First")
        {
            EXPECT_EQ(part, actor->first.get());
        }
        if (std::string_view{field.key} == "Collider")
        {
            EXPECT_EQ(part, actor->GetCollider());
        }
        names.push_back(field.key);
    });
    EXPECT_EQ(names, (std::vector<std::string>{"Transform", "Model", "Collider", "First", "Second"}));
}

// 保存のキーの順は NS_SUBOBJ の行の順、壊す順はメンバーの宣言の逆順で決まる。
// 登録されている全部のクラスで、NS_SUBOBJ の並びとメンバーの宣言の並び (番地の順) が揃っている
TEST(SubObj, EveryClassRegistersItsSubObjsInDeclarationOrder)
{
    int checked = 0;
    for (const NS::TypeRegistry::Entry& entry : NS::TypeRegistry::Get().Entries())
    {
        const std::unique_ptr<NS::SceneActor> actor = entry.create();
        ASSERT_NE(actor, nullptr) << entry.className;
        for (const NS::ReflectionInfo* info = actor->GetReflection(); info != nullptr; info = info->base)
        {
            for (std::size_t i = 1; i < info->subObjCount; ++i)
            {
                const char* before = static_cast<const char*>(info->subObjs[i - 1].member(actor.get()));
                const char* after = static_cast<const char*>(info->subObjs[i].member(actor.get()));
                EXPECT_LT(before, after) << entry.className << " の " << info->typeName << " の "
                                         << info->subObjs[i - 1].key << " と " << info->subObjs[i].key;
                ++checked;
            }
        }
    }
    EXPECT_GT(checked, 0);
}

TEST(SubObj, SecondCreateInTheSameSlotIsRefused)
{
    const TestLogCapture log;
    const std::unique_ptr<OrderActor> actor = NS::CreateActor<OrderActor>();
    EXPECT_EQ(log.ErrorCount(), 1);
    EXPECT_EQ(actor->refused, nullptr);
    EXPECT_EQ(actor->GetCollider(), actor->box);
}

TEST(SubObj, SlotIsRefusedWhenItsNameIsTaken)
{
    const TestLogCapture log;
    const std::unique_ptr<NameClashActor> actor = NS::CreateActor<NameClashActor>();
    EXPECT_EQ(log.ErrorCount(), 1);
    EXPECT_EQ(actor->model, nullptr);
    EXPECT_EQ(actor->GetModel(), nullptr);
}

TEST(SubObj, GrandchildReplacesTheCollisionTypeChosenByTheMiddleBase)
{
    const std::unique_ptr<MiddleActor> middle = NS::CreateActor<MiddleActor>();
    EXPECT_NE(NS::Cast<NS::BoxCollider>(middle->GetCollider()), nullptr);

    const std::unique_ptr<GrandActor> grand = NS::CreateActor<GrandActor>();
    EXPECT_NE(NS::Cast<NS::SphereCollider>(grand->GetCollider()), nullptr);
    EXPECT_NE(grand->GetModel(), nullptr);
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
    EXPECT_NE(fromJson->GetModel(), nullptr);

    const std::unique_ptr<NS::SceneActor> baselineOwned = ActorFromFile("SubObjInitProbeActor");
    ASSERT_NE(baselineOwned, nullptr);
    const NS::SceneActor& baseline = *baselineOwned;
    const SubObjInitProbeActor* probe = NS::Cast<SubObjInitProbeActor>(&baseline);
    ASSERT_NE(probe, nullptr);
    EXPECT_EQ(probe->inits, 1);
    EXPECT_NE(probe->GetModel(), nullptr);
}

// どの経路で作っても、素材はフィールドを書いた後・一覧に入る前・OnStart の前に 1 回だけ読む
TEST(SubObj, EveryBuildPathLoadsAssetsOnceBeforeEnteringTheScene)
{
    NS::AssetManager assets{NS::FileSystem::ContentRoot()};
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

// AssetManager を差していない間も素材を読む経路を通る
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
