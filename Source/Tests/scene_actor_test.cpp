#include "Editor/ActionTimelinePanel.h"
#include "Editor/EditorActors.h"
#include "Editor/EditorController.h"
#include "Editor/QuitModal.h"
#include "Game/Level/DeathZoneActor.h"
#include "Game/Level/GoalActor.h"
#include "Game/PlayerActor.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/StringUtils.h"
#include "NSlib/Core/Windows/Window.h"
#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Effect.h"
#include "NSlib/CoreObject/Asset/Sound.h"
#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"
#include "NSlib/CoreObject/ClassObjs/EffectObj.h"
#include "NSlib/CoreObject/ClassObjs/MeshCollider.h"
#include "NSlib/CoreObject/ClassObjs/Shadow.h"
#include "NSlib/CoreObject/ClassObjs/SphereCollider.h"
#include "NSlib/CoreObject/ClassObjs/Transform.h"
#include "NSlib/CoreObject/IGet/IGetEffect.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/ClassObjEntry.h"
#include "NSlib/CoreObject/Reflection/ReflectedClassObjs.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Gfx/Render/EffectSystem.h"
#include "TestActorFile.h"
#include "TestLogCapture.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include "NSlib/Core/Types.h"
#include "Tests/TestSceneSetup.h"
#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using NS::Ed::EditorController;

// シーンの保存と読込が SceneActor のクラスを保つことを縛る
// 部品の構成はクラスが決め、データは値だけを運ぶ

namespace
{
    // 開始の手前で止まる ActorList の口を外から呼べるか。テンプレートにして、呼べない時を偽として受ける
    template <class List>
    concept CanInsertFromJsonFromOutside =
        requires(List& list, std::unique_ptr<NS::SceneActor> obj, const nlohmann::json& entry) {
            list.InsertFromJson(std::move(obj), entry, std::size_t{0});
        };
    template <class List>
    concept CanSpawnFromOutside = requires(List& list) { list.template Spawn<NS::SceneActor>(); };
} // namespace

TEST(SceneActor, SpawningGoesThroughTheSceneOnly)
{
    // シーンのアクターを湧かすのは開始まで済ませる Scene の口だけ。開始を飛ばして並びへ入れる道を外へ開けない
    static_assert(!CanInsertFromJsonFromOutside<NS::ActorList>);
    static_assert(!CanSpawnFromOutside<NS::ActorList>);
}

TEST(SceneActor, ClassOnlyActorBuildsWholeComposition)
{
    // 部品の一覧を持たないデータでも、クラスの OnInit が部品を全て積む
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "MapPartsActor", 1);

    NS::Scene scene;
    scene.ResetFromJson(doc);

    NS::SceneActor* actor = scene.Actors().FindByActorId(1);
    ASSERT_NE(actor, nullptr);
    EXPECT_EQ(std::string_view{actor->ClassName()}, "MapPartsActor");
    EXPECT_NE(NS::Cast<NS::MeshCollider>(actor->ColliderClassObj()), nullptr);
}

TEST(SceneActor, ToJsonKeepsClassAndValues)
{
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "PlayerActor", 1);

    NS::Scene scene;
    scene.ResetFromJson(doc);
    PlayerActor* actor = NS::Cast<PlayerActor>(scene.Actors().FindByActorId(1));
    ASSERT_NE(actor, nullptr);
    ASSERT_EQ(NS::ApplyJsonFields(actor->ShadowClassObj(), nlohmann::json{{"基本直径", 1.5f}}), 0u);
    actor->AddSceneOverride("Shadow", "基本直径");
    actor->TransformObj().SetPosition(NS::Vector3{3.0f, 4.0f, 5.0f});
    actor->AddSceneOverride("Transform", NS::k_PositionFieldName);

    const nlohmann::json saved = scene.ToJson();
    const nlohmann::json& objects = NS::SceneJsonActors(saved);
    ASSERT_EQ(objects.size(), 1u);
    EXPECT_EQ(NS::ActorJsonFile(objects[0]), "PlayerActor");

    // 読み直すと同じクラスで組まれ、変えた値が戻る
    NS::Scene reloaded;
    reloaded.ResetFromJson(saved);
    NS::SceneActor* again = reloaded.Actors().FindByActorId(1);
    ASSERT_NE(again, nullptr);
    EXPECT_EQ(std::string_view{again->ClassName()}, "PlayerActor");
    ASSERT_NE(again->ShadowClassObj(), nullptr);
    EXPECT_FLOAT_EQ(NS::FieldFloat(NS::SerializeClassObjFields(again->ShadowClassObj()), "基本直径", 0.0f), 1.5f);
    EXPECT_FLOAT_EQ(again->TransformObj().Position().x, 3.0f);
    EXPECT_FLOAT_EQ(again->TransformObj().Position().y, 4.0f);
    EXPECT_FLOAT_EQ(again->TransformObj().Position().z, 5.0f);
}

TEST(SceneActor, UnknownClassObjKeyKeepsThePlacementAsJson)
{
    // クラスの表に無い鍵があれば、黙って捨てずにアクターを作らず ERROR を出し、JSON のまま書き戻す
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "GoalActor", 1);
    NS::ActorJsonClassObjs(NS::SceneJsonActors(doc)[0])["NotInTheClass"] = nlohmann::json{{"Radius", 9.0f}};

    const TestLogCapture log;
    NS::Scene scene;
    scene.ResetFromJson(doc);
    EXPECT_EQ(log.ErrorCount(), 1);
    EXPECT_EQ(scene.Actors().FindByActorId(1), nullptr);
    const nlohmann::json saved = scene.ToJson();
    ASSERT_EQ(NS::SceneJsonActors(saved).size(), 1u);
    EXPECT_TRUE(NS::ActorJsonClassObjs(NS::SceneJsonActors(saved)[0]).contains("NotInTheClass"));
}

TEST(SceneActor, FileTextRoundTripKeepsClass)
{
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "MapPartsActor", 1);
    AddActorJson(doc, "GoalActor", 2);

    const std::string text = NS::SerializeSceneToJson(doc);
    nlohmann::json back;
    ASSERT_TRUE(NS::DeserializeSceneFromJson(back, text));

    const nlohmann::json& objects = NS::SceneJsonActors(back);
    ASSERT_EQ(objects.size(), 2u);
    EXPECT_EQ(NS::ActorJsonFile(objects[NS::FindActorIndexById(back, 1)]), "MapPartsActor");
    EXPECT_EQ(NS::ActorJsonFile(objects[NS::FindActorIndexById(back, 2)]), "GoalActor");
}

// 書く途中で失敗しても前の .scene を壊さない。壊れると、そのシーンに置いた全部のアクターを失う
TEST(SceneJson, SaveThatCannotFinishLeavesTheFileAsItWas)
{
    using NS::OS::FileSystem;
    const std::string directory = FileSystem::Combine(
        FileSystem::Combine(FileSystem::Combine(FileSystem::ContentRoot(), "build"), "TestSceneFiles"),
        "SaveKeepsOldFile");
    ASSERT_TRUE(FileSystem::CreateDirectories(directory));
    const std::string path = FileSystem::Combine(directory, "level.scene");

    nlohmann::json original = NS::MakeSceneJson();
    AddActorJson(original, "GoalActor", 1);
    ASSERT_TRUE(NS::SaveSceneToJsonFile(original, path));
    const std::optional<std::string> before = FileSystem::ReadAllText(path);
    ASSERT_TRUE(before.has_value());

    // 書く途中の失敗を、一時のファイルの置き場をディレクトリで塞いで作る
    const std::string blocker = path + ".tmp";
    ASSERT_TRUE(FileSystem::CreateDirectories(blocker));
    nlohmann::json edited = NS::MakeSceneJson();
    AddActorJson(edited, "MapPartsActor", 2);
    {
        const TestLogCapture log;
        EXPECT_FALSE(NS::SaveSceneToJsonFile(edited, path));
    }
    const std::optional<std::string> after = FileSystem::ReadAllText(path);
    ASSERT_TRUE(after.has_value());
    EXPECT_EQ(*after, *before);

    std::error_code error;
    std::filesystem::remove_all(std::filesystem::path{NS::OS::StringUtils::WideFromUtf8(directory)}, error);
}

TEST(SceneActor, EnvironmentRoundTripsThroughFileAndScene)
{
    nlohmann::json doc = NS::MakeSceneJson();
    NS::WriteSceneEnvironment(doc,
                              NS::SceneEnvironment{
                                  .skybox = "Assets/Skybox/kurt",
                                  .music = NS::AssetManager::Get().LoadSound("Assets/Sounds/bgm_course.wav"),
                                  .musicVolume = 0.3f});

    const std::string text = NS::SerializeSceneToJson(doc);
    nlohmann::json decoded;
    ASSERT_TRUE(NS::DeserializeSceneFromJson(decoded, text));
    const NS::SceneEnvironment read = NS::ReadSceneEnvironment(decoded);
    EXPECT_EQ(read.skybox, "Assets/Skybox/kurt");
    ASSERT_NE(read.music, nullptr);
    EXPECT_EQ(read.music->Path(), "Assets/Sounds/bgm_course.wav");
    EXPECT_FLOAT_EQ(read.musicVolume, 0.3f);

    NS::Scene scene;
    scene.ResetFromJson(decoded);
    EXPECT_EQ(scene.SkyboxPath(), "Assets/Skybox/kurt");
    const NS::SceneEnvironment saved = NS::ReadSceneEnvironment(scene.ToJson());
    EXPECT_EQ(saved.skybox, "Assets/Skybox/kurt");
    ASSERT_NE(saved.music, nullptr);
    EXPECT_EQ(saved.music->Path(), "Assets/Sounds/bgm_course.wav");
    EXPECT_FLOAT_EQ(saved.musicVolume, 0.3f);
}

// ファイルの曲の音量が 0〜1 の外でも、読んだ値もシーンが持つ値も 0〜1 に収まる
TEST(SceneActor, MusicVolumeFromTheFileIsClampedToZeroToOne)
{
    for (const std::pair<float, float>& volume : {std::pair{5.0f, 1.0f}, std::pair{-1.0f, 0.0f}})
    {
        nlohmann::json doc = NS::MakeSceneJson();
        NS::WriteSceneEnvironment(doc, NS::SceneEnvironment{.musicVolume = volume.first});
        EXPECT_FLOAT_EQ(NS::ReadSceneEnvironment(doc).musicVolume, volume.second) << volume.first;
        NS::Scene scene;
        scene.ResetFromJson(doc);
        EXPECT_FLOAT_EQ(scene.Environment().musicVolume, volume.second) << volume.first;
    }
}

// environment の欄の名前と値は SceneEnvironment のリフレクションが決める
TEST(SceneActor, EnvironmentIsWrittenAndReadByTheReflectedFields)
{
    const NS::ReflectionInfo* info = NS::SceneEnvironment::StaticReflection();
    ASSERT_NE(info, nullptr);
    ASSERT_GT(info->fieldCount, 0u);
    const NS::SceneEnvironment written{.skybox = "Assets/Skybox/kurt"};
    const nlohmann::json fields = NS::SerializeReflectedFields(&written, *info);

    nlohmann::json doc = NS::MakeSceneJson();
    NS::WriteSceneEnvironment(doc, written);
    EXPECT_EQ(doc["environment"], fields);

    // リフレクションで書いた environment を読み直すと同じ値になり、警告を出さない
    const TestLogCapture log;
    nlohmann::json reflected = NS::MakeSceneJson();
    reflected["environment"] = fields;
    const NS::SceneEnvironment read = NS::ReadSceneEnvironment(reflected);
    EXPECT_EQ(NS::SerializeReflectedFields(&read, *info), fields);
    EXPECT_EQ(log.WarningCount(), 0);
}

TEST(SceneLoad, EveryShippedSceneWritesBackByteForByte)
{
    // 読んで書き戻すとファイルと同じ文字になる。形をまとめ直しても保存の形は変えない
    const std::filesystem::path folder = std::filesystem::path{NS::OS::FileSystem::ContentRoot()} / "Assets" / "Scenes";
    int checked = 0;
    for (const std::filesystem::directory_entry& file : std::filesystem::directory_iterator{folder})
    {
        if (file.path().extension() != ".scene")
        {
            continue;
        }
        const std::optional<std::string> text = NS::OS::FileSystem::ReadAllText(file.path().string());
        ASSERT_TRUE(text.has_value()) << file.path().string();
        nlohmann::json doc;
        ASSERT_TRUE(NS::DeserializeSceneFromJson(doc, *text)) << file.path().string();
        EXPECT_EQ(NS::SerializeSceneToJson(doc), *text) << file.path().string();
        ++checked;
    }
    EXPECT_GT(checked, 0);
}

TEST(SceneLoad, EveryShippedPlacementOverridesOnlyMarkedFields)
{
    // シーンのアクターが持つ欄は、参照の欄とグローバルの項目 (姿勢を含む) だけ。ほかの欄は読む時に捨てられる
    NS::ActorFileLibrary::Get().Reload();
    const std::filesystem::path folder = std::filesystem::path{NS::OS::FileSystem::ContentRoot()} / "Assets" / "Scenes";
    int checked = 0;
    for (const std::filesystem::directory_entry& file : std::filesystem::recursive_directory_iterator{folder})
    {
        if (file.path().extension() != ".scene")
        {
            continue;
        }
        nlohmann::json doc;
        ASSERT_TRUE(NS::LoadSceneFromJsonFile(doc, file.path().string())) << file.path().string();
        for (const nlohmann::json& object : NS::SceneJsonActors(doc))
        {
            const std::unique_ptr<NS::SceneActor> baselineOwned = ActorFromFile(NS::ActorJsonFile(object));
            ASSERT_NE(baselineOwned, nullptr);
            const NS::SceneActor& baseline = *baselineOwned;
            NS::ForEachReflectedClassObj(&baseline, [&](const NS::ClassObjInfo& row, const NS::Object* part) {
                const nlohmann::json* fields = NS::ClassObjFields(object, row.key);
                if (fields == nullptr)
                {
                    return;
                }
                for (nlohmann::json::const_iterator field = fields->begin(); field != fields->end(); ++field)
                {
                    const NS::FieldDesc* desc = NS::FindField(part->GetReflection(), field.key());
                    ASSERT_NE(desc, nullptr) << row.key << " " << field.key();
                    EXPECT_TRUE(desc->scope == NS::FieldScope::Global || desc->type == NS::FieldType::ActorRef)
                        << file.path().string() << " " << NS::ActorJsonFile(object) << " " << row.key << " "
                        << field.key();
                    ++checked;
                }
            });
        }
    }
    EXPECT_GT(checked, 0);
}

TEST(SceneLoad, EveryShippedPlacementNamesOnlyRegisteredParts)
{
    // シーンに置いたアクターの部品のキーは、全部そのアクターのクラスに登録されたキー。登録に無いキーは読む時に ERROR になる
    NS::ActorFileLibrary::Get().Reload();
    const std::filesystem::path folder = std::filesystem::path{NS::OS::FileSystem::ContentRoot()} / "Assets" / "Scenes";
    int checked = 0;
    for (const std::filesystem::directory_entry& file : std::filesystem::recursive_directory_iterator{folder})
    {
        if (file.path().extension() != ".scene")
        {
            continue;
        }
        nlohmann::json doc;
        ASSERT_TRUE(NS::LoadSceneFromJsonFile(doc, file.path().string())) << file.path().string();
        for (const nlohmann::json& object : NS::SceneJsonActors(doc))
        {
            const std::unique_ptr<NS::SceneActor> baseline = ActorFromFile(NS::ActorJsonFile(object));
            ASSERT_NE(baseline, nullptr);
            std::vector<std::string> registered;
            NS::ForEachReflectedClassObj(baseline.get(), [&](const NS::ClassObjInfo& row, const NS::Object*) {
                registered.emplace_back(row.key);
            });
            const nlohmann::json& parts = NS::ActorJsonClassObjs(object);
            for (nlohmann::json::const_iterator part = parts.begin(); part != parts.end(); ++part)
            {
                EXPECT_NE(std::find(registered.begin(), registered.end(), part.key()), registered.end())
                    << file.path().string() << " " << NS::ActorJsonFile(object) << " " << part.key();
                ++checked;
            }
        }
    }
    EXPECT_GT(checked, 0);
}

TEST(SceneJson, RefValueRoundTripsAndRejectsOtherShapes)
{
    // 参照の欄は {"ref": id}。名前で書かれた参照と壊れた形は id として読まない
    const nlohmann::json value = NS::MakeRefValue(NS::ActorRef{7});
    EXPECT_TRUE(NS::IsRefValue(value));
    NS::ActorRef read{};
    ASSERT_TRUE(NS::ReadRefValue(value, read));
    EXPECT_EQ(read.id, 7u);

    NS::ActorRef untouched{3};
    EXPECT_FALSE(NS::ReadRefValue(nlohmann::json{{"ref", "Goal"}}, untouched));
    EXPECT_FALSE(NS::ReadRefValue(nlohmann::json{{"ref", -1}}, untouched));
    EXPECT_FALSE(NS::ReadRefValue(nlohmann::json(7), untouched));
    EXPECT_EQ(untouched.id, 3u);
}

// 名前で書かれた参照の相手が手編集で消えた・改名されたファイルは、読み込みで警告を出して参照を未設定に戻す
TEST(SceneJson, ReadingARefToAMissingNameWarnsAndClearsTheRef)
{
    nlohmann::json scene = NS::MakeSceneJson();
    NS::SceneJsonActors(scene) = {
        {{"actor", "GoalActor"}, {"id", 1u}, {"name", "target"}, {"classObjs", {{"Model", nlohmann::json::object()}}}},
        {{"actor", "GoalActor"}, {"id", 2u}, {"classObjs", {{"Model", {{"reference", {{"ref", 1u}}}}}}}}};
    nlohmann::json file = nlohmann::json::parse(NS::SerializeSceneToJson(scene));
    ASSERT_EQ(file["objects"][1]["classObjs"]["Model"]["reference"]["ref"], "target");
    file["objects"][1]["classObjs"]["Model"]["reference"]["ref"] = "renamed";

    const TestLogCapture log;
    nlohmann::json restored;
    ASSERT_TRUE(NS::DeserializeSceneFromJson(restored, file.dump()));
    EXPECT_EQ(NS::SceneJsonActors(restored)[1]["classObjs"]["Model"]["reference"], (nlohmann::json{{"ref", 0u}}));
    ASSERT_EQ(log.WarningCount(), 1);
    EXPECT_NE(log.Warnings()[0].find("1 件"), std::string::npos) << log.Warnings()[0];
}

TEST(SceneJson, ActorHeaderRoundTrips)
{
    nlohmann::json object = NS::MakeActorJson();
    NS::WriteActorHeader(object, NS::ActorHeader{.id = 4, .actorFile = "GoalActor", .name = "Ball", .active = false});
    const NS::ActorHeader header = NS::ReadActorHeader(object);
    EXPECT_EQ(header.id, 4u);
    EXPECT_EQ(header.actorFile, "GoalActor");
    EXPECT_EQ(header.name, "Ball");
    EXPECT_FALSE(header.active);
}

TEST(SceneJson, NextFreeActorIdStepsPastTheLargestId)
{
    // 手編集で nextObjectId がアクターの id より小さいファイルもある。次の id は最大の id の次より前に戻らない
    nlohmann::json doc = NS::MakeSceneJson();
    EXPECT_EQ(NS::NextFreeActorId(doc), 1u);
    AddActorJson(doc, "GoalActor", 5);
    NS::SetSceneJsonNextActorId(doc, 2);
    EXPECT_EQ(NS::NextFreeActorId(doc), 6u);
    NS::SetSceneJsonNextActorId(doc, 10);
    EXPECT_EQ(NS::NextFreeActorId(doc), 10u);
}

TEST(SceneActor, ApplyFromJsonNumbersANameThatIsAlreadyUsed)
{
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "GoalActor", 1);
    AddActorJson(doc, "GoalActor", 2);
    NS::SetActorJsonName(NS::SceneJsonActors(doc)[0], "Ball");
    NS::SetActorJsonName(NS::SceneJsonActors(doc)[1], "Other");
    NS::Scene scene;
    scene.ResetFromJson(doc);

    nlohmann::json snapshot = NS::SceneJsonActors(scene.ToJson())[1];
    NS::SetActorJsonName(snapshot, "Ball");
    const NS::SceneActor* applied = ApplySnapshot(scene, snapshot);
    ASSERT_NE(applied, nullptr);
    EXPECT_EQ(applied->Name(), "Ball_1");
}

// Undo の JSON で隠れていたアクターを出す時は、JSON の位置を当ててから出す。補間の前の値が古い位置から始まらない
TEST(SceneActor, ApplyFromJsonShowsAHiddenActorAtTheSnapshotPosition)
{
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "GoalActor", 1);
    NS::Scene scene;
    scene.ResetFromJson(doc);
    NS::SceneActor* actor = scene.Actors().FindByActorId(1);
    ASSERT_NE(actor, nullptr);
    const NS::Vector3 shown{4.0f, 0.0f, 0.0f};
    actor->TransformObj().SetPosition(shown);
    actor->AddSceneOverride("Transform", NS::k_PositionFieldName);
    const nlohmann::json snapshot = NS::SceneJsonActors(scene.ToJson())[0];
    actor->TransformObj().SetPosition(NS::Vector3{});
    actor->Disappear();
    actor->TransformObj().Snapshot();

    ASSERT_EQ(ApplySnapshot(scene, snapshot), actor);
    EXPECT_TRUE(actor->IsAppeared());
    EXPECT_FLOAT_EQ(actor->TransformObj().Position().x, shown.x);
    EXPECT_FLOAT_EQ(actor->TransformObj().PreviousPosition().x, shown.x);
}

TEST(SceneActor, PhysicsSettingsIsNotAPlaceableClassObj)
{
    EXPECT_EQ(NS::TypeRegistry::Get().Find("PhysicsSettings"), nullptr);
}

TEST(SceneActor, ShippedSceneUsesRegisteredClasses)
{
    // 出荷シーンのアクターはどれも見つかる .actor を指し、そのクラスは登録済み。作られないアクターが無い
    const std::string path = NS::OS::FileSystem::Combine(
        NS::OS::FileSystem::Combine(NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets"), "Scenes"),
        "new_scene.scene");
    nlohmann::json doc;
    ASSERT_TRUE(NS::LoadSceneFromJsonFile(doc, path));

    const nlohmann::json& objects = NS::SceneJsonActors(doc);
    ASSERT_FALSE(objects.empty());
    for (const nlohmann::json& object : objects)
    {
        const std::string_view actorFile = NS::ActorJsonFile(object);
        const std::string className = NS::ActorFileLibrary::Get().ClassNameOf(actorFile);
        ASSERT_FALSE(className.empty()) << NS::ActorJsonName(object) << " " << actorFile;
        const NS::TypeRegistry::Entry* entry = NS::TypeRegistry::Get().Find(className);
        ASSERT_NE(entry, nullptr) << className;
        EXPECT_NE(entry->create, nullptr) << className;
    }
}

// コースが始まる前のやり直しは位置を動かさず、動きと体力だけを最初へ戻す
TEST(SceneActor, RestartBeforeTheCourseStartsKeepsThePosition)
{
    const NS::Vector3 placed{3.0f, 40.0f, 3.0f};
    nlohmann::json doc = NS::MakeSceneJson();
    nlohmann::json playerJson = NS::Ed::MakePrototypeJson<PlayerActor>();
    NS::Ed::SetActorJsonPosition(playerJson, placed);
    NS::SceneJsonActors(doc).push_back(std::move(playerJson));
    NS::EnsureUniqueActorIds(doc);
    NS::Scene scene;
    scene.ResetFromJson(doc);
    PlayerActor* player = FindPlayer(scene.Actors());
    ASSERT_NE(player, nullptr);
    const int fullHealth = player->Health();
    player->ApplyDamage(1);
    ASSERT_LT(player->Health(), fullHealth);

    player->Restart();
    EXPECT_FLOAT_EQ(player->TransformObj().Position().x, placed.x);
    EXPECT_FLOAT_EQ(player->TransformObj().Position().y, placed.y);
    EXPECT_FLOAT_EQ(player->TransformObj().Position().z, placed.z);
    EXPECT_EQ(player->Health(), fullHealth);
}

TEST(SceneLoad, RejectsPreviousHierarchySchema)
{
    nlohmann::json previous = NS::MakeSceneJson();
    previous["version"] = 6;
    nlohmann::json loaded;
    const TestLogCapture log;
    EXPECT_FALSE(NS::DeserializeSceneFromJson(loaded, previous.dump()));
    EXPECT_EQ(log.ErrorCount(), 1);
}

TEST(SceneLoad, RejectsVersionBeforeTheClassObjsKey)
{
    // 版 7 のファイルは持ち物を別の鍵に書いていた。読むと全部の値が黙って既定に戻る
    nlohmann::json previous = NS::MakeSceneJson();
    previous["version"] = 7;
    nlohmann::json loaded;
    const TestLogCapture log;
    EXPECT_FALSE(NS::DeserializeSceneFromJson(loaded, previous.dump()));
    EXPECT_EQ(log.ErrorCount(), 1);
}

TEST(SceneLoad, RejectsVersionWhosePlacementsNameTheClass)
{
    // 版 8 のアクターは class にクラス名を書いていた。読むと .actor を指さないアクターが全部作られない
    nlohmann::json previous = NS::MakeSceneJson();
    previous["version"] = 8;
    nlohmann::json loaded;
    const TestLogCapture log;
    EXPECT_FALSE(NS::DeserializeSceneFromJson(loaded, previous.dump()));
    EXPECT_EQ(log.ErrorCount(), 1);
}

namespace
{
    // PlayerActor の当たりの半径だけを変えた、クラス名と違う名前で敷く .actor の中身
    nlohmann::json HeavyRockActorFile()
    {
        nlohmann::json actorFile = CodeValuesActorFile("PlayerActor");
        NS::ActorJsonClassObjs(actorFile)["CharaCtrl"]["半径"] = 2.5f;
        return actorFile;
    }

    float RadiusOf(const NS::SceneActor* actor)
    {
        NS_ASSERT(Game, actor != nullptr, "RadiusOf: 渡したアクターか部品が無い");
        const PlayerActor* player = NS::Cast<PlayerActor>(actor);
        if (player == nullptr)
        {
            return -1.0f;
        }
        return player->CharaCtrl().CapsuleRadius();
    }
} // namespace

TEST(SceneLoad, PlacementBuildsTheClassAndValuesOfTheActorFileItNames)
{
    // シーンのアクターの actor は .actor の名前。クラスは .actor の中の class から引き、.actor の値が敷かれる
    const ScopedActorFile heavy{"HeavyRock", HeavyRockActorFile()};
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "HeavyRock", 1);
    NS::Scene scene;
    scene.ResetFromJson(doc);

    const NS::SceneActor* actor = scene.Actors().FindByActorId(1);
    ASSERT_NE(actor, nullptr);
    EXPECT_NE(NS::Cast<PlayerActor>(actor), nullptr);
    EXPECT_EQ(actor->ActorFileName(), "HeavyRock");
    EXPECT_FLOAT_EQ(RadiusOf(actor), 2.5f);

    // 保存は同じ .actor を指す。上書きしていない項目は書かない
    const nlohmann::json saved = scene.ToJson();
    const nlohmann::json& object = NS::SceneJsonActors(saved)[0];
    EXPECT_EQ(NS::ActorJsonFile(object), "HeavyRock");
    const nlohmann::json* savedCharaCtrl = NS::ClassObjFields(object, "CharaCtrl");
    ASSERT_NE(savedCharaCtrl, nullptr);
    EXPECT_FALSE(savedCharaCtrl->contains("半径"));
}

TEST(SceneActor, SnapshotNamingAnotherActorFileKeepsTheActor)
{
    // 同じクラスの別の .actor を指す控えを当てても、同じアクターのまま替えた先の .actor の値になる
    const ScopedActorFile heavy{"HeavyRock", HeavyRockActorFile()};
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "PlayerActor", 1);
    NS::Scene scene;
    scene.ResetFromJson(doc);
    const NS::SceneActor* before = scene.Actors().FindByActorId(1);
    ASSERT_NE(before, nullptr);

    nlohmann::json snapshot = NS::SceneJsonActors(scene.ToJson())[0];
    NS::SetActorJsonFile(snapshot, "HeavyRock");
    const NS::SceneActor* applied = ApplySnapshot(scene, snapshot);
    ASSERT_NE(applied, nullptr);
    EXPECT_EQ(applied, before);
    EXPECT_EQ(applied->ActorFileName(), "HeavyRock");
    EXPECT_FLOAT_EQ(RadiusOf(applied), 2.5f);
}

TEST(SceneActor, SnapshotNamingAnotherClassActorFileIsRejected)
{
    // 違うクラスの .actor を指す控えは当てない。アクターも保存の中身も当てる前のまま残る
    const ScopedActorFile goal{"GoalActor", CodeValuesActorFile("GoalActor")};
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "MapPartsActor", 1);
    NS::Scene scene;
    scene.ResetFromJson(doc);
    const NS::SceneActor* before = scene.Actors().FindByActorId(1);
    ASSERT_NE(before, nullptr);
    const nlohmann::json saved = scene.ToJson();

    nlohmann::json snapshot = NS::SceneJsonActors(saved)[0];
    NS::SetActorJsonFile(snapshot, "GoalActor");
    const TestLogCapture log;
    EXPECT_EQ(ApplySnapshot(scene, snapshot), nullptr);
    EXPECT_EQ(log.ErrorCount(), 1);
    EXPECT_EQ(scene.Actors().FindByActorId(1), before);
    EXPECT_EQ(before->ActorFileName(), "MapPartsActor");
    EXPECT_EQ(scene.ToJson(), saved);
}

TEST(SceneActor, SnapshotWithMissingActorFileHandsBackTheOldActor)
{
    // 見つからない .actor を指す控えは JSON のまま持ち、古いアクターは解放せずに呼び手へ返す
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "GoalActor", 1);
    NS::Scene scene;
    scene.ResetFromJson(doc);
    const NS::SceneActor* before = scene.Actors().FindByActorId(1);
    ASSERT_NE(before, nullptr);

    nlohmann::json snapshot = NS::SceneJsonActors(scene.ToJson())[0];
    NS::SetActorJsonFile(snapshot, "NoSuchActor");
    const TestLogCapture log;
    std::unique_ptr<NS::SceneActor> replaced;
    EXPECT_EQ(scene.ApplyFromJson(snapshot, &replaced), nullptr);
    EXPECT_EQ(replaced.get(), before);
    EXPECT_EQ(scene.Actors().FindByActorId(1), nullptr);
    const nlohmann::json saved = scene.ToJson();
    ASSERT_EQ(NS::SceneJsonActors(saved).size(), 1u);
    EXPECT_EQ(NS::SceneJsonActors(saved)[0], snapshot);
    ASSERT_NE(replaced, nullptr);
    replaced->OnEndPlay();
}

TEST(SceneActor, SnapshotNamingAnotherActorFileReloadsActions)
{
    // 束と動作は .actor だけに書くので、替えた先の .actor から読み直す
    nlohmann::json tunedFile = CodeValuesActorFile("PlayerActor");
    NS::ActorActionInfo action;
    action.name = "試しの動作";
    NS::WriteActorActions(tunedFile, {action});
    const ScopedActorFile tuned{"TunedPlayer", std::move(tunedFile)};
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "PlayerActor", 1);
    NS::Scene scene;
    scene.ResetFromJson(doc);
    const NS::SceneActor* before = scene.Actors().FindByActorId(1);
    ASSERT_NE(before, nullptr);
    ASSERT_NE(before->ActorActionClassObj(), nullptr);
    ASSERT_EQ(before->ActorActionClassObj()->FindAction("試しの動作"), nullptr);

    nlohmann::json snapshot = NS::SceneJsonActors(scene.ToJson())[0];
    NS::SetActorJsonFile(snapshot, "TunedPlayer");
    const NS::SceneActor* applied = ApplySnapshot(scene, snapshot);
    ASSERT_NE(applied, nullptr);
    EXPECT_EQ(applied, before);
    EXPECT_NE(applied->ActorActionClassObj()->FindAction("試しの動作"), nullptr);
}

namespace
{
    // エフェクトの資産の欄を 1 つだけ持つ部品
    class EffectFieldPart final : public NS::Object
    {
    public:
        NS::Effect* asset = nullptr;
        NS_REFLECT_BEGIN(EffectFieldPart, NS::Object)
        NS_FIELD(asset, "資産")
        NS_REFLECT_END()
    };

    // 部品 EffectFieldPart を持つアクター
    class EffectFieldActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_BEGIN(EffectFieldActor, NS::SceneActor)
        NS_CLASSOBJ(part, "EffectFieldPart")
        NS_REFLECT_END()

        std::unique_ptr<EffectFieldPart> part;

    protected:
        void OnInit() override
        {
            CreateClassObj(m_effect, this, &TransformObj());
            CreateClassObj(part);
        }
    };
} // namespace

NS_CLASS(EffectFieldActor)

TEST(SceneActor, SnapshotReloadsEffectAsset)
{
    NS::OS::Window window(NS::OS::WindowDesc{.title = "控えのエフェクトの試し", .size = {32, 32}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets(NS::OS::FileSystem::ContentRoot());
    const NS::AssetManagerScope useAssets{assets};
    const ScopedActorFile plain{"EffectFieldActor", CodeValuesActorFile("EffectFieldActor")};
    nlohmann::json sparkFile = CodeValuesActorFile("EffectFieldActor");
    NS::ActorJsonClassObjs(sparkFile)["EffectFieldPart"]["資産"] = "Assets/Effects/impact.core.efkefc";
    const ScopedActorFile spark{"SparkRock", std::move(sparkFile)};
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "EffectFieldActor", 1);
    NS::Scene scene;
    scene.GetSceneRenderer()->SetDevice(&device);
    scene.ResetFromJson(doc);
    NS::Gfx::EffectSystem* effects = scene.GetEffectSystem();
    ASSERT_NE(effects, nullptr);
    EffectFieldActor* actor = NS::Cast<EffectFieldActor>(scene.Actors().FindByActorId(1));
    ASSERT_NE(actor, nullptr);
    ASSERT_NE(actor->part->asset, nullptr);
    ASSERT_FALSE(effects->Play(actor->part->asset->D3D(), "test", {}).IsValid());

    nlohmann::json snapshot = NS::SceneJsonActors(scene.ToJson())[0];
    NS::SetActorJsonFile(snapshot, "SparkRock");
    ASSERT_NE(ApplySnapshot(scene, snapshot), nullptr);
    EXPECT_TRUE(effects->Play(actor->part->asset->D3D(), "test", {}).IsValid());
}

TEST(SceneLoad, PlacementWithoutItsActorFileIsKeptAndItsIdStaysTaken)
{
    // .actor の見つからないアクターは作らずに ERROR を出す。保存で消さず、その id を新しいアクターに振らない
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "GoalActor", 1);
    AddActorJson(doc, "NoSuchActor", 7);
    nlohmann::json& lost = NS::SceneJsonActors(doc)[1];
    NS::SetActorJsonName(NS::SceneJsonActors(doc)[0], "Rock");
    NS::SetActorJsonName(lost, "Lost");
    NS::ActorJsonClassObjs(lost)["Collider"] = nlohmann::json{{"半径", 3.0f}};
    NS::Ed::SetActorJsonPosition(lost, NS::Vector3{1.0f, 2.0f, 3.0f});
    NS::SetSceneJsonNextActorId(doc, 2);

    const TestLogCapture log;
    NS::Scene scene;
    scene.ResetFromJson(doc);
    EXPECT_EQ(log.ErrorCount(), 1);
    EXPECT_EQ(scene.Actors().FindByActorId(7), nullptr);
    EXPECT_EQ(scene.Actors().ActorCount(), 1u);

    const nlohmann::json saved = scene.ToJson();
    const nlohmann::json& objects = NS::SceneJsonActors(saved);
    ASSERT_EQ(objects.size(), 2u);
    EXPECT_EQ(objects[1], NS::SceneJsonActors(doc)[1]);

    const NS::SceneActor* added = SpawnFromActorFile<GL::Level::GoalActor>(scene, "GoalActor", "Added");
    ASSERT_NE(added, nullptr);
    EXPECT_GT(added->Id(), 7u);
}

// 1 体だけ入れる道 (戻しの控えを当てる・入れる) も、.actor の見つからないアクターを読む時と同じく JSON のまま持つ。
// 持つ JSON は id ごとに 1 つで、その id を消すと消え、組めた時は持たない
TEST(SceneLoad, PlacementWithoutItsActorFileIsKeptOnEveryWayIn)
{
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "GoalActor", 1);
    AddActorJson(doc, "GoalActor", 2);
    NS::SetSceneJsonNextActorId(doc, 3);
    const TestLogCapture log;
    NS::Scene scene;
    scene.ResetFromJson(doc);
    ASSERT_EQ(scene.Actors().ActorCount(), 2u);

    nlohmann::json lostFirst = NS::SceneJsonActors(doc)[0];
    NS::SetActorJsonFile(lostFirst, "NoSuchActor");
    nlohmann::json lostSecond = NS::SceneJsonActors(doc)[1];
    NS::SetActorJsonFile(lostSecond, "NoSuchActor");

    // 作り直す道: アクターは消え、JSON が保存に残る。同じ id を 2 回当てても 1 つ
    EXPECT_EQ(ApplySnapshot(scene, lostFirst), nullptr);
    EXPECT_EQ(ApplySnapshot(scene, lostFirst), nullptr);
    // 入れる道
    scene.RemoveActor(2);
    EXPECT_EQ(scene.SpawnFromJson(lostSecond), nullptr);
    EXPECT_EQ(scene.Actors().ActorCount(), 0u);
    {
        const nlohmann::json kept = scene.ToJson();
        const nlohmann::json& saved = NS::SceneJsonActors(kept);
        ASSERT_EQ(saved.size(), 2u);
        EXPECT_EQ(saved[0], lostFirst);
        EXPECT_EQ(saved[1], lostSecond);
    }

    // 消すと持たない。組める控えを当てると、アクターに戻り JSON を持たない
    scene.RemoveActor(1);
    EXPECT_NE(ApplySnapshot(scene, NS::SceneJsonActors(doc)[1]), nullptr);
    const nlohmann::json saved = scene.ToJson();
    ASSERT_EQ(NS::SceneJsonActors(saved).size(), 1u);
    EXPECT_EQ(NS::ActorJsonFile(NS::SceneJsonActors(saved)[0]), "GoalActor");
    EXPECT_EQ(NS::ActorJsonId(NS::SceneJsonActors(saved)[0]), 2u);
}

// テストもゲームと同じく .actor を通して入れる。.actor の値にシーンの上書きを重ね、新しい id を振る
TEST(SceneActor, SpawnFromActorFileWritesTheSceneOverridesOverTheActorFile)
{
    NS::Scene scene;
    const nlohmann::json overrides = {{"Transform", {{"位置", {1.0f, 2.0f, 3.0f}}}}};
    const GL::Level::GoalActor* goal =
        SpawnFromActorFile<GL::Level::GoalActor>(scene, "GoalActor", "Goal", overrides);
    ASSERT_NE(goal, nullptr);
    EXPECT_EQ(goal->ActorFileName(), "GoalActor");
    EXPECT_FLOAT_EQ(goal->TransformObj().Position().y, 2.0f);
    EXPECT_NE(goal->Id(), 0u);
    EXPECT_EQ(scene.Actors().ActorCount(), 1u);
}

// .actor の無い名前は、シーンを読む時と同じく作らずに ERROR を出す。コードの値だけで作る道は無い
TEST(SceneActor, SpawnFromActorFileWithoutTheActorFileReportsAnErrorAndMakesNothing)
{
    const TestLogCapture log;
    NS::Scene scene;
    EXPECT_EQ(SpawnFromActorFile<NS::SceneActor>(scene, "NoSuchActor"), nullptr);
    EXPECT_EQ(log.ErrorCount(), 1);
    EXPECT_EQ(scene.Actors().ActorCount(), 0u);
}

TEST(SceneActor, ActorMadeFromATypeAnswersTheActorFileOfItsClass)
{
    // 型から作るアクターは、クラスと同じ名前の .actor を敷く
    NS::Scene scene;
    const NS::SceneActor* spawned = SpawnFromActorFile<GL::Level::GoalActor>(scene, "GoalActor", "Spawned");
    ASSERT_NE(spawned, nullptr);
    EXPECT_EQ(spawned->ActorFileName(), "GoalActor");
    const std::unique_ptr<GL::Level::GoalActor> made = NS::CreateActor<GL::Level::GoalActor>();
    EXPECT_EQ(made->ActorFileName(), "GoalActor");
}

// 欄の表示名と部品の登録が保存の鍵なので、鍵が変わると読み直した値が静かに既定へ戻る
TEST(SceneLoad, EveryFieldKeySurvivesWritingBack)
{
    // Assets/Actors の .actor を 1
    // 本ずつ、シーンで上書きできる項目を全部書いて置く。読んで書き戻すと、置いた鍵が全部残る
    NS::ActorFileLibrary::Get().Reload();
    nlohmann::json doc = NS::MakeSceneJson();
    NS::uint32 id = 1;
    for (const std::string& name : NS::ActorFileLibrary::Get().Names())
    {
        const std::unique_ptr<NS::SceneActor> actor =
            NS::CreateActorOfClass(NS::ActorFileLibrary::Get().ClassNameOf(name), NS::ActorInitInfo{.actorFile = name});
        ASSERT_NE(actor, nullptr) << name;
        nlohmann::json object = NS::MakeActorJson();
        NS::SetActorJsonFile(object, name);
        NS::SetActorJsonId(object, id);
        ++id;
        NS::ForEachReflectedClassObj(actor.get(), [&](const NS::ClassObjInfo& row, const NS::Object* part) {
            const nlohmann::json values = NS::SerializeClassObjFields(part);
            for (nlohmann::json::const_iterator field = values.begin(); field != values.end(); ++field)
            {
                const NS::FieldDesc* desc = NS::FindField(part->GetReflection(), field.key());
                if (desc != nullptr && NS::CanWriteField(NS::FieldDestination::Scene, *desc))
                {
                    NS::ActorJsonClassObjs(object)[std::string{row.key}][field.key()] = field.value();
                }
            }
        });
        NS::SceneJsonActors(doc).push_back(std::move(object));
    }
    ASSERT_FALSE(NS::SceneJsonActors(doc).empty());
    NS::Scene scene;
    scene.ResetFromJson(doc);

    const nlohmann::json written = scene.ToJson();
    const nlohmann::json& writtenObjects = NS::SceneJsonActors(written);
    const nlohmann::json& fileObjects = NS::SceneJsonActors(doc);
    ASSERT_EQ(writtenObjects.size(), fileObjects.size());
    int checked = 0;
    for (std::size_t i = 0; i < fileObjects.size(); ++i)
    {
        const nlohmann::json& writtenParts = NS::ActorJsonClassObjs(writtenObjects[i]);
        const nlohmann::json& fileParts = NS::ActorJsonClassObjs(fileObjects[i]);
        for (nlohmann::json::const_iterator part = fileParts.begin(); part != fileParts.end(); ++part)
        {
            const std::string where = std::string{NS::ActorJsonFile(fileObjects[i])} + " " + part.key();
            ASSERT_TRUE(writtenParts.contains(part.key())) << where;
            for (nlohmann::json::const_iterator field = part->begin(); field != part->end(); ++field)
            {
                EXPECT_TRUE(writtenParts[part.key()].contains(field.key())) << where << " " << field.key();
                ++checked;
            }
        }
    }
    EXPECT_GT(checked, 0);
}

TEST(SceneActor, DirectEffectEditUpdatesAndUndoesOnceForAllActorsOfTheFile)
{
    const ScopedActorFileDirectory directory("DirectEffectEdit");
    NS::OS::Window window(NS::OS::WindowDesc{.title = "素材の参照の編集", .size = {32, 32}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets(NS::OS::FileSystem::ContentRoot());
    const NS::AssetManagerScope useAssets{assets};
    nlohmann::json actorFile = CodeValuesActorFile("EffectFieldActor");
    const ScopedActorFile actorDefinition{"EffectEditorRock", std::move(actorFile)};
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "EffectEditorRock", 1);
    AddActorJson(doc, "EffectEditorRock", 2);
    NS::Scene scene;
    scene.GetSceneRenderer()->SetDevice(&device);
    scene.ResetFromJson(doc);
    NS::Gfx::EffectSystem* effects = scene.GetEffectSystem();
    ASSERT_NE(effects, nullptr);
    const NS::Effect* core = assets.LoadEffect("Assets/Effects/impact.core.efkefc");
    EffectFieldActor* rock = NS::Cast<EffectFieldActor>(scene.Actors().FindByActorId(1));
    ASSERT_NE(rock, nullptr);
    ASSERT_FALSE(effects->Play(rock->part->asset->D3D(), "test", {}).IsValid());
    const NS::FieldDesc* field = NS::FindField(rock->part->GetReflection(), "資産");
    ASSERT_NE(field, nullptr);
    const NS::ClassObjInfo* row = nullptr;
    NS::ForEachReflectedClassObj(rock, [&](const NS::ClassObjInfo& candidate, NS::Object* part) {
        if (part == rock->part.get())
        {
            row = &candidate;
        }
    });
    ASSERT_NE(row, nullptr);
    const nlohmann::json before = *NS::ActorFileLibrary::Get().Find("EffectEditorRock");
    EditorController controller{scene};
    controller.SelectActorById(1);
    const std::size_t undoBefore = controller.Editor().Undo().UndoSize();
    controller.BeginClassObjEdit();
    ASSERT_EQ(NS::ApplyJsonFields(rock->part.get(), {{"資産", core->Path()}}), 0u);
    controller.FinishFieldWrite(rock, field->type);
    controller.NoteFieldEdit(rock, *row, field->name);
    controller.CommitClassObjEdit();
    EXPECT_EQ(controller.Editor().Undo().UndoSize(), undoBefore + 1);
    EXPECT_TRUE(effects->Play(rock->part->asset->D3D(), "test", {}).IsValid());
    for (const NS::uint32 id : {1u, 2u})
    {
        const EffectFieldActor* instance = NS::Cast<EffectFieldActor>(scene.Actors().FindByActorId(id));
        ASSERT_NE(instance, nullptr);
        EXPECT_EQ(NS::SerializeClassObjFields(instance->part.get())["資産"], core->Path());
    }
    ASSERT_TRUE(controller.Editor().PerformUndo());
    EXPECT_EQ(*NS::ActorFileLibrary::Get().Find("EffectEditorRock"), before);
    EXPECT_EQ(NS::SerializeClassObjFields(rock->part.get())["資産"], "");
    ASSERT_TRUE(controller.Editor().PerformRedo());
    EXPECT_EQ(NS::SerializeClassObjFields(rock->part.get())["資産"], core->Path());
    const std::optional<nlohmann::json> written =
        NS::ReadActorFileAt(NS::OS::FileSystem::Combine(directory.Path(), "EffectEditorRock.actor"));
    ASSERT_TRUE(written.has_value());
    EXPECT_EQ(NS::ActorJsonClassObjs(*written)["EffectFieldPart"]["資産"], core->Path());
}

// インスペクターの欄の編集は編集するたびに書く。外で変わったファイルには書かず、未保存のまま残す
TEST(SceneActor, FieldEditKeepsAFileChangedOutsideAndStaysPending)
{
    const ScopedActorFileDirectory directory("FieldEditChangedOutside");
    const ScopedActorFile actorDefinition{"ChangedGoal", CodeValuesActorFile("GoalActor")};
    ASSERT_TRUE(NS::ActorFileLibrary::Get().Save("ChangedGoal"));
    NS::Scene scene;
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "ChangedGoal", 1);
    scene.ResetFromJson(doc);
    GL::Level::GoalActor* goal = NS::Cast<GL::Level::GoalActor>(scene.Actors().FindByActorId(1));
    ASSERT_NE(goal, nullptr);
    const NS::ClassObjInfo* row = nullptr;
    NS::ForEachReflectedClassObj(goal, [&](const NS::ClassObjInfo& candidate, NS::Object* part) {
        if (part == &goal->Params())
        {
            row = &candidate;
        }
    });
    ASSERT_NE(row, nullptr);
    const std::string path = NS::OS::FileSystem::Combine(directory.Path(), "ChangedGoal.actor");
    const std::optional<std::string> saved = NS::OS::FileSystem::ReadAllText(path);
    ASSERT_TRUE(saved.has_value());
    const std::string handEdit = *saved + "\n";
    WriteActorFile(directory.Path(), "ChangedGoal", handEdit);

    EditorController editor(scene);
    editor.SelectActorById(1);
    editor.BeginClassObjEdit();
    ASSERT_EQ(NS::ApplyJsonFields(&goal->Params(), {{"クリアの暗転秒", 0.8f}}), 0u);
    editor.NoteFieldEdit(goal, *row, "クリアの暗転秒");
    editor.CommitClassObjEdit();
    editor.Editor().Undo().Clear();

    EXPECT_EQ(NS::OS::FileSystem::ReadAllText(path), handEdit);
    NS::Ed::ActionTimelinePanel timeline;
    EXPECT_TRUE(NS::Ed::HasUnsavedWork(editor, timeline));
    EXPECT_FALSE(NS::Ed::SaveAllForQuit(editor, timeline));
    EXPECT_EQ(NS::OS::FileSystem::ReadAllText(path), handEdit);
    EXPECT_TRUE(NS::Ed::HasUnsavedWork(editor, timeline));
}

TEST(SceneActor, FailedDirectFieldSaveStaysPendingAfterTheSceneHistoryIsCleared)
{
    const ScopedActorFileDirectory directory("FailedDirectFieldSave");
    const ScopedActorFile actorDefinition{"FailedGoal", CodeValuesActorFile("GoalActor")};
    ASSERT_TRUE(NS::ActorFileLibrary::Get().Save("FailedGoal"));
    NS::Scene scene;
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "FailedGoal", 1);
    scene.ResetFromJson(doc);
    GL::Level::GoalActor* goal = NS::Cast<GL::Level::GoalActor>(scene.Actors().FindByActorId(1));
    ASSERT_NE(goal, nullptr);
    const NS::ClassObjInfo* row = nullptr;
    NS::ForEachReflectedClassObj(goal, [&](const NS::ClassObjInfo& candidate, NS::Object* part) {
        if (part == &goal->Params())
        {
            row = &candidate;
        }
    });
    ASSERT_NE(row, nullptr);
    const std::string blocker = NS::OS::FileSystem::Combine(directory.Path(), "FailedGoal.actor.tmp");
    ASSERT_TRUE(NS::OS::FileSystem::CreateDirectories(blocker));
    EditorController editor(scene);
    editor.SelectActorById(1);
    editor.BeginClassObjEdit();
    ASSERT_EQ(NS::ApplyJsonFields(&goal->Params(), {{"クリアの暗転秒", 0.8f}}), 0u);
    editor.NoteFieldEdit(goal, *row, "クリアの暗転秒");
    editor.CommitClassObjEdit();
    editor.Editor().Undo().Clear();
    ASSERT_FALSE(editor.HasUnsavedSceneChanges());
    NS::Ed::ActionTimelinePanel timeline;
    EXPECT_TRUE(NS::Ed::HasUnsavedWork(editor, timeline));
    EXPECT_FALSE(NS::Ed::SaveAllForQuit(editor, timeline));
    EXPECT_TRUE(NS::Ed::HasUnsavedWork(editor, timeline));
    const std::optional<nlohmann::json> beforeRetry =
        NS::ReadActorFileAt(NS::OS::FileSystem::Combine(directory.Path(), "FailedGoal.actor"));
    ASSERT_TRUE(beforeRetry.has_value());
    EXPECT_FLOAT_EQ(NS::ActorJsonClassObjs(*beforeRetry)["Params"]["クリアの暗転秒"].get<float>(), 0.4f);
    std::error_code error;
    EXPECT_TRUE(std::filesystem::remove(std::filesystem::path{NS::OS::StringUtils::WideFromUtf8(blocker)}, error));
    EXPECT_FALSE(error);
    EXPECT_TRUE(NS::Ed::SaveAllForQuit(editor, timeline));
    EXPECT_FALSE(NS::Ed::HasUnsavedWork(editor, timeline));
    const std::optional<nlohmann::json> afterRetry =
        NS::ReadActorFileAt(NS::OS::FileSystem::Combine(directory.Path(), "FailedGoal.actor"));
    ASSERT_TRUE(afterRetry.has_value());
    EXPECT_FLOAT_EQ(NS::ActorJsonClassObjs(*afterRetry)["Params"]["クリアの暗転秒"].get<float>(), 0.8f);
}
