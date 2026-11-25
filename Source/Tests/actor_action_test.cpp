#include "Tests/TestScreenAction.h"
#include "NSlib/CoreObject/EntityActor.h"
#include "Tests/TestViewCamera.h"
#include "Game/Level/SensorKinds.h"
#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Sound.h"
#include "NSlib/CoreObject/ClassObjs/Animation.h"
#include "NSlib/CoreObject/ClassObjs/Model.h"
#include "NSlib/CoreObject/ClassObjs/HitSensor.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/StateMachineOf.h"
#include "TestActorFile.h"
#include "TestLogCapture.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

// 動作のタイムラインのファイルの形・読み込みと保存の往復・壊れた動作の扱いと、動作を状態の歩で進める部品を縛る

namespace
{
    struct TestActionItemInfo
    {
        std::string_view typeName = "TestActionItem";
        std::string_view label = "試験用の演出";
        float amount = 0.0f;

        void Start(const NS::ActionItemStart& start) const
        {
            const NS::Vector3 origin = start.params.origin.value_or(NS::Vector3{});
            start.actor->TransformObj().SetPosition(origin + NS::Vector3{amount * start.params.scale, 0.0f, 0.0f});
        }

        NS_REFLECT_BEGIN(TestActionItemInfo, void)
        NS_FIELD(amount, "量")
        NS_REFLECT_END_VALUE()
    };
    NS_ACTION_ITEM(TestActionItemInfo)

    // 長さだけを持つクリップ。動作の時計はクリップの名前と骨を見ない
    NS::Anim::AnimClip ClipOf(float duration)
    {
        NS::Anim::AnimClip clip;
        clip.duration = duration;
        return clip;
    }

    // 当たる直前の動作の形。振動とカメラの揺れと画面の光を、状態に入ってからの歩に置く
    NS::ActorActionInfo MakeBeforeContactAction()
    {
        NS::ActionPadInfo pad;
        pad.left.count = 2;
        pad.left.keys[0] = NS::Curve::Key{0.0f, 1.0f};
        pad.left.keys[1] = NS::Curve::Key{6.0f, 0.85f};
        NS::ActorActionInfo action;
        action.name = "BeforeContactCenter";
        action.events = {
            {pad, 0, 7},
            {NS::ActionCameraInfo{}, 4, 2},
            {NS::ActionScreenShaderInfo{}, 4, 0},
        };
        return action;
    }
} // namespace

TEST(ActorActionInfo, ARegisteredItemRoundTripsThroughAnAction)
{
    const nlohmann::json doc = {
        {"name", "Custom"},
        {"events", nlohmann::json::array({{{"type", "TestActionItem"},
                                          {"start", 3},
                                          {"length", 5},
                                          {"fields", {{"量", 0.5f}}}}})},
    };
    std::string error;
    const auto action = NS::ParseActorActionInfo(doc, error);
    ASSERT_TRUE(action.has_value()) << error;
    ASSERT_EQ(action->events.size(), 1u);
    const auto* track = action->events[0].item.As<TestActionItemInfo>();
    ASSERT_NE(track, nullptr);
    EXPECT_FLOAT_EQ(track->amount, 0.5f);
    EXPECT_EQ(action->events[0].start, 3);
    EXPECT_EQ(action->events[0].length, 5);
    EXPECT_EQ(NS::ActorActionInfoToJson(*action)["events"][0], doc["events"][0]);
}

TEST(ActorActionInfo, OldEntriesDefaultToActionAndCuesKeepTheirKind)
{
    nlohmann::json doc{{"name", "Landing"}, {"events", nlohmann::json::array()}};
    std::string error;
    const auto legacy = NS::ParseActorActionInfo(doc, error);
    ASSERT_TRUE(legacy) << error;
    EXPECT_EQ(legacy->kind, NS::ActionKind::Action);
    EXPECT_EQ(NS::ActorActionInfoToJson(*legacy), doc);

    doc["kind"] = "cue";
    const auto cue = NS::ParseActorActionInfo(doc, error);
    ASSERT_TRUE(cue) << error;
    EXPECT_EQ(cue->kind, NS::ActionKind::Cue);
    EXPECT_EQ(NS::ActorActionInfoToJson(*cue), doc);

    doc["kind"] = "sound";
    EXPECT_FALSE(NS::ParseActorActionInfo(doc, error));
    EXPECT_NE(error.find("kind"), std::string::npos);
}

TEST(ActorActionInfo, ScreenShaderKeepsItsFixedValuesCurvesAndMaskSelection)
{
    NS::ActionScreenShaderInfo screen;
    screen.shaderPath = "Shaders/screen_distortion.ps.hlsl";
    screen.maskSource = true;
    screen.params["halfWidth"].numbers = {0.125};
    NS::Curve& radius = screen.curves["radius"][0];
    radius.count = 2;
    radius.keys[0] = {.x = 0.0f, .y = 0.2f};
    radius.keys[1] = {.x = 4.0f, .y = 0.6f};
    const NS::ActorActionInfo before{.name = "Ring", .events = {{screen, 0, 8}}};
    std::string error;
    const auto after = NS::ParseActorActionInfo(NS::ActorActionInfoToJson(before), error);
    ASSERT_TRUE(after.has_value()) << error;
    ASSERT_EQ(after->events.size(), 1u);
    const auto* readScreen = after->events[0].item.As<NS::ActionScreenShaderInfo>();
    ASSERT_NE(readScreen, nullptr);
    EXPECT_EQ(readScreen->shaderPath, screen.shaderPath);
    EXPECT_TRUE(readScreen->maskSource);
    EXPECT_EQ(readScreen->params, screen.params);
    EXPECT_EQ(readScreen->curves, screen.curves);
    EXPECT_FLOAT_EQ(readScreen->curves.at("radius")[0].Evaluate(2.0f), 0.4f);
}

// 事象は種類・始まりの歩・長さ・欄を持ち、並びの順のまま往復する
TEST(ActorActionInfo, EventsRoundTripThroughTheFileFormInOrder)
{
    const NS::ActorActionInfo written = MakeBeforeContactAction();
    const nlohmann::json doc = NS::ActorActionInfoToJson(written);
    EXPECT_EQ(doc["name"].get<std::string>(), "BeforeContactCenter");
    ASSERT_EQ(doc["events"].size(), 3u);
    EXPECT_EQ(doc["events"][1]["type"].get<std::string>(), "Camera");
    EXPECT_EQ(doc["events"][1]["start"].get<int>(), 4);

    std::string error;
    const std::optional<NS::ActorActionInfo> read = NS::ParseActorActionInfo(doc, error);
    ASSERT_TRUE(read.has_value()) << error;
    // センサーの入り切りの無い動作は鍵を書かない
    EXPECT_FALSE(doc.contains("sensors"));
    EXPECT_TRUE(read->sensors.empty());
    ASSERT_EQ(read->events.size(), written.events.size());
    for (std::size_t i = 0; i < written.events.size(); ++i)
    {
        SCOPED_TRACE(i);
        EXPECT_EQ(read->events[i].item.TypeName(), written.events[i].item.TypeName());
        EXPECT_EQ(read->events[i].start, written.events[i].start);
        EXPECT_EQ(read->events[i].length, written.events[i].length);
    }
    EXPECT_EQ(read->events[0].item.As<NS::ActionPadInfo>()->left,
              written.events[0].item.As<NS::ActionPadInfo>()->left);
    EXPECT_EQ(NS::ActorActionInfoToJson(*read), doc);
}

// 動作の項目は 6 つの種類 (アニメーション・効果音・エフェクト・振動・カメラ・画面) で、種類の名前と欄が往復する
TEST(ActorActionInfo, EachActionItemKindRoundTripsThroughTheFileForm)
{
    NS::ActionAnimInfo anim;
    anim.blendSeconds = 0.2f;
    anim.looping = false;
    NS::ActionSoundInfo sound;
    sound.sound = NS::AssetManager::Get().LoadSound("Assets/Sounds/jump.wav");
    sound.volume = 0.5f;
    sound.positional = true;
    NS::ActionPadInfo pad;
    pad.left.count = 1;
    pad.left.keys[0] = NS::Curve::Key{0.0f, 0.7f};
    NS::ActionCameraInfo camera;
    camera.trauma = 0.4f;
    const auto screen = TestFlashItem(0.3f, 6);
    NS::ActorActionInfo written;
    written.name = "Jump";
    written.events = {
        {anim, 0, 10}, {sound, 0, 1}, {NS::ActionEffectInfo{}, 1, 1}, {pad, 2, 4}, {camera, 3, 5}, {screen, 4, 2}};

    const nlohmann::json doc = NS::ActorActionInfoToJson(written);
    const char* const typeNames[] = {"Anim", "Sound", "Effect", "Pad", "Camera", "ScreenShader"};
    ASSERT_EQ(doc["events"].size(), std::size(typeNames));
    for (std::size_t i = 0; i < std::size(typeNames); ++i)
    {
        SCOPED_TRACE(i);
        EXPECT_EQ(doc["events"][i]["type"].get<std::string>(), typeNames[i]);
    }

    std::string error;
    const std::optional<NS::ActorActionInfo> read = NS::ParseActorActionInfo(doc, error);
    ASSERT_TRUE(read.has_value()) << error;
    EXPECT_FLOAT_EQ(read->events[0].item.As<NS::ActionAnimInfo>()->blendSeconds, 0.2f);
    EXPECT_FALSE(read->events[0].item.As<NS::ActionAnimInfo>()->looping);
    ASSERT_NE(read->events[1].item.As<NS::ActionSoundInfo>()->sound, nullptr);
    EXPECT_EQ(read->events[1].item.As<NS::ActionSoundInfo>()->sound->Path(), "Assets/Sounds/jump.wav");
    EXPECT_FLOAT_EQ(read->events[1].item.As<NS::ActionSoundInfo>()->volume, 0.5f);
    EXPECT_TRUE(read->events[1].item.As<NS::ActionSoundInfo>()->positional);
    EXPECT_EQ(read->events[3].item.As<NS::ActionPadInfo>()->left, pad.left);
    EXPECT_FLOAT_EQ(read->events[4].item.As<NS::ActionCameraInfo>()->trauma, 0.4f);
    EXPECT_FLOAT_EQ(read->events[5].item.As<NS::ActionScreenShaderInfo>()->params.at("alpha").numbers.front(), 0.3f);
    EXPECT_EQ(NS::ActorActionInfoToJson(*read), doc);
}

// 当たりの反応の種類 (白い光・持ち主以外の止め・形・持ち主へ渡す項目) は動作の項目ではないので、動作ごと読まない
TEST(ActorActionInfo, UnknownItemKindsRejectTheAction)
{
    for (const char* type : {"Flash", "Invalid", "NoSuchItem", "Owner"})
    {
        SCOPED_TRACE(type);
        nlohmann::json doc = nlohmann::json{{"name", "A"}};
        doc["events"] = nlohmann::json::array({nlohmann::json{{"type", type}, {"start", 0}, {"length", 1}}});
        std::string error;
        EXPECT_FALSE(NS::ParseActorActionInfo(doc, error).has_value());
        EXPECT_NE(error.find(type), std::string::npos);
    }
}

// センサーの入り切りは、どのセンサーか・入れるか外すか・始まり・長さを持ち、並びの順のまま往復する
TEST(ActorActionInfo, SensorSwitchesRoundTripThroughTheFileForm)
{
    NS::ActorActionInfo written;
    written.name = "Swing";
    written.sensors = {{.sensor = "Attack", .valid = true, .start = 2, .length = 5},
                       {.sensor = "Body", .valid = false, .start = 0, .length = 3}};
    const nlohmann::json doc = NS::ActorActionInfoToJson(written);
    ASSERT_EQ(doc["sensors"].size(), 2u);
    EXPECT_EQ(doc["sensors"][0]["sensor"].get<std::string>(), "Attack");
    EXPECT_EQ(doc["sensors"][0]["start"].get<int>(), 2);

    std::string error;
    const std::optional<NS::ActorActionInfo> read = NS::ParseActorActionInfo(doc, error);
    ASSERT_TRUE(read.has_value()) << error;
    ASSERT_EQ(read->sensors.size(), 2u);
    for (std::size_t i = 0; i < written.sensors.size(); ++i)
    {
        SCOPED_TRACE(i);
        EXPECT_EQ(read->sensors[i].sensor, written.sensors[i].sensor);
        EXPECT_EQ(read->sensors[i].valid, written.sensors[i].valid);
        EXPECT_EQ(read->sensors[i].start, written.sensors[i].start);
        EXPECT_EQ(read->sensors[i].length, written.sensors[i].length);
    }
    EXPECT_EQ(NS::ActorActionInfoToJson(*read), doc);
}

// 動作の長さ (状態の歩の回数) は往復する。鍵が無い動作は長さを決めておらず、決めていない長さは鍵を書かない
TEST(ActorActionInfo, TheActionLengthRoundTripsAndIsUnsetWhenMissing)
{
    const TestLogCapture log;
    NS::ActorActionInfo written;
    written.name = "AirDash";
    written.length = 29;
    const nlohmann::json doc = NS::ActorActionInfoToJson(written);
    ASSERT_TRUE(doc.contains("length"));
    EXPECT_EQ(doc.at("length").get<int>(), 29);
    std::string error;
    const std::optional<NS::ActorActionInfo> read = NS::ParseActorActionInfo(doc, error);
    ASSERT_TRUE(read.has_value()) << error;
    EXPECT_EQ(read->length, 29);
    EXPECT_EQ(NS::ActorActionInfoToJson(*read), doc);

    const std::optional<NS::ActorActionInfo> missing =
        NS::ParseActorActionInfo(nlohmann::json::parse(R"({"name": "A", "events": []})"), error);
    ASSERT_TRUE(missing.has_value()) << error;
    EXPECT_EQ(missing->length, 0);
    EXPECT_FALSE(NS::ActorActionInfoToJson(*missing).contains("length"));
    EXPECT_EQ(log.WarningCount(), 0);
}

TEST(ActorActionInfo, MissingFieldsKeepTheDefaultsAndUnknownFieldsAreSkipped)
{
    const nlohmann::json doc = nlohmann::json::parse(R"({"name": "A", "古い欄": 0, "events": [
        {"type": "ScreenShader", "start": 1, "length": 6, "fields": {"params": {"alpha": 0.3}, "消した欄": 2}},
        {"type": "Camera", "start": 2, "length": 7}
    ], "sensors": [
        {"sensor": "Body", "start": 1, "length": 2, "古い欄": 1}
    ]})");
    std::string error;
    const TestLogCapture log;
    const std::optional<NS::ActorActionInfo> read = NS::ParseActorActionInfo(doc, error);
    ASSERT_TRUE(read.has_value()) << error;
    ASSERT_EQ(read->events.size(), 2u);
    EXPECT_FLOAT_EQ(read->events[0].item.As<NS::ActionScreenShaderInfo>()->params.at("alpha").numbers.front(), 0.3f);
    EXPECT_FLOAT_EQ(read->events[1].item.As<NS::ActionCameraInfo>()->trauma, NS::ActionCameraInfo{}.trauma);
    ASSERT_EQ(read->sensors.size(), 1u);
    EXPECT_EQ(read->sensors[0].sensor, "Body");
    EXPECT_EQ(read->sensors[0].valid, NS::ActionSensorEvent{}.valid);
    EXPECT_EQ(log.WarningCount(), 3);
    EXPECT_EQ(log.ErrorCount(), 0);
}

// 入り切りはセンサーを名前で指す。名前の無い物と空の名前は、どのセンサーか決まらないので読まない
TEST(ActorActionInfo, SensorSwitchWithoutANameIsRefused)
{
    for (const char* row : {R"({"start": 0, "length": 2})",
                            R"({"sensor": "", "start": 0, "length": 2})",
                            R"({"sensor": true, "start": 0, "length": 2})"})
    {
        SCOPED_TRACE(row);
        nlohmann::json doc = nlohmann::json{{"name", "A"}, {"events", nlohmann::json::array()}};
        doc["sensors"] = nlohmann::json::array({nlohmann::json::parse(row)});
        std::string error;
        EXPECT_FALSE(NS::ParseActorActionInfo(doc, error).has_value());
        EXPECT_NE(error.find("sensor"), std::string::npos);
    }
}

TEST(ActorActionInfo, BrokenActionsAreRejectedWithAReason)
{
    const char* const broken[] = {
        R"({"events": []})",
        R"({"name": "", "events": []})",
        R"({"name": "A"})",
        R"({"name": "A", "events": [{"type": "Explode", "start": 0, "length": 1}]})",
        R"({"name": "A", "events": [{"type": "ScreenShader", "start": 0, "length": -1}]})",
        // 時計は状態に入った歩を 0 と数えるので、負の始まりは来ない
        R"({"name": "A", "events": [{"type": "ScreenShader", "start": -1, "length": 1}]})",
        R"({"name": "A", "events": [{"type": "ScreenShader", "start": 1.5, "length": 1}]})",
        R"({"name": "A", "events": [{"type": "ScreenShader", "length": 1}]})",
        R"({"name": "A", "events": [{"type": "ScreenShader", "start": 0}]})",
        R"({"name": "A", "events": [], "sensors": {}})",
        R"({"name": "A", "events": [], "sensors": [{"start": 0, "length": -1}]})",
        R"({"name": "A", "events": [], "sensors": [{"length": 1}]})",
        R"({"name": "A", "events": [], "sensors": [{"sensor": 1, "start": 0, "length": 1}]})",
        R"({"name": "A", "events": [], "sensors": [{"sensor": "Body", "start": 0, "length": 1, "valid": "on"}]})",
        R"({"name": "A", "events": [], "sensors": ["Attack"]})",
        R"({"name": "A", "events": [], "length": -1})",
        R"({"name": "A", "events": [], "length": 1.5})",
        R"("A")",
    };
    for (const char* text : broken)
    {
        SCOPED_TRACE(text);
        std::string error;
        EXPECT_FALSE(NS::ParseActorActionInfo(nlohmann::json::parse(text), error).has_value());
        EXPECT_FALSE(error.empty());
    }
}

// .actor の動作の並びは、壊れた動作と名前の重なった動作を ERROR で知らせて読まず、残りを読む
TEST(ActorActionInfo, ActorFileSkipsBrokenAndDuplicateActions)
{
    nlohmann::json actorFile = CodeValuesActorFile("PlayerActor");
    NS::SetActorFileActions(actorFile, nlohmann::json::parse(R"([
        {"name": "BeforeContact", "events": []},
        {"name": "Broken", "events": [{"type": "ScreenShader", "start": -1, "length": 1}]},
        {"name": "BeforeContact", "events": [{"type": "ScreenShader", "start": 0, "length": 1}]},
        {"name": "Hit", "events": []}
    ])"));
    const TestLogCapture log;
    const std::vector<NS::ActorActionInfo> actions = NS::ReadActorActions("PlayerActor", actorFile);
    ASSERT_EQ(actions.size(), 2u);
    EXPECT_EQ(actions[0].name, "BeforeContact");
    EXPECT_TRUE(actions[0].events.empty());
    EXPECT_EQ(actions[1].name, "Hit");
    EXPECT_EQ(log.ErrorCount(), 2);
}

// 読めた動作を直して書き戻しても、読めなかった動作と名前の重なった動作は .actor の同じ位置に元の字面のまま残る
TEST(ActorActionInfo, WritingBackKeepsTheActionsThatWereNotRead)
{
    const nlohmann::json original = nlohmann::json::parse(R"([
        {"name": "BeforeContact", "events": []},
        {"name": "Broken", "events": [{"type": "ScreenShader", "start": -1, "length": 1}]},
        {"name": "BeforeContact", "events": [{"type": "ScreenShader", "start": 0, "length": 1}]},
        {"name": "Hit", "events": []}
    ])");
    nlohmann::json actorFile = CodeValuesActorFile("PlayerActor");
    NS::SetActorFileActions(actorFile, original);
    const TestLogCapture log;
    std::vector<NS::ActorActionInfo> actions = NS::ReadActorActions("PlayerActor", actorFile);
    ASSERT_EQ(actions.size(), 2u);
    actions[1].events.push_back(NS::ActorActionEvent{.item = NS::ActionScreenShaderInfo{}, .start = 2, .length = 3});
    NS::WriteActorActions(actorFile, actions);
    const nlohmann::json* list = NS::ActorFileActions(actorFile);
    ASSERT_NE(list, nullptr);
    ASSERT_EQ(list->size(), 4u);
    EXPECT_EQ((*list)[0], original[0]);
    EXPECT_EQ((*list)[1], original[1]);
    EXPECT_EQ((*list)[2], original[2]);
    EXPECT_EQ((*list)[3]["name"], "Hit");
    ASSERT_EQ((*list)[3]["events"].size(), 1u);
    EXPECT_EQ((*list)[3]["events"][0]["start"], 2);
}

// 動作の長さは、始まりと長さを足すと int を越える事象でも負に回らない
TEST(ActorActionInfo, TheLengthDoesNotWrapPastInt)
{
    NS::ActorActionInfo action;
    action.events.push_back(
        NS::ActorActionEvent{.item = NS::ActionScreenShaderInfo{}, .start = std::numeric_limits<int>::max(), .length = 1});
    EXPECT_EQ(NS::ActionLength(action), std::numeric_limits<int>::max());
}

// 動作が 1 つも無い時は鍵を書かない。束と動作を持たない .actor の形を変えない
TEST(ActorActionInfo, NoActionsWriteNoKey)
{
    nlohmann::json actorFile = CodeValuesActorFile("PlayerActor");
    NS::WriteActorActions(actorFile, {MakeBeforeContactAction()});
    ASSERT_NE(NS::ActorFileActions(actorFile), nullptr);
    NS::WriteActorActions(actorFile, {});
    EXPECT_EQ(actorFile, CodeValuesActorFile("PlayerActor"));
}

// 動作の部品。状態に入る時に名前で動作を始め、状態の歩かアニメーションの時刻を時計にして、始まった項目を持ち主が自分の部品へ頼む

namespace
{
    class ActionProbeActor;

    // 何もしない最初の状態
    class ActionIdleState final : public NS::StateOf<ActionIdleState, ActionProbeActor>
    {
    public:
        void OnStep(ActionProbeActor* owner, float) override
        {
            NS_ASSERT(Game, owner != nullptr, "状態の持ち主が無い");
            (void)owner;
        }
    };

    // 入る時に持ち主の actionName の動作を始める状態
    class ActionRunState final : public NS::StateOf<ActionRunState, ActionProbeActor>
    {
    public:
        void OnEnter(ActionProbeActor* owner) override;
        void OnStep(ActionProbeActor* owner, float) override;
    };

    // 体と攻撃のセンサー・動作の部品と、2 つの状態を持つアクター
    class ActionProbeActor final : public NS::EntityActor
    {
    public:
        NS_REFLECT_NONE(ActionProbeActor, NS::EntityActor)

        std::string actionName;
        bool started = false;
        std::vector<bool> endSeen; // 動作の状態の OnStep ごとに、IsStateEnd が答えた値
        bool startOnEnter = true;  // 偽なら、動作の状態に入っても動作を始めない
        bool startByName = false;

    protected:
        void OnInit() override
        {
            CreateClassObj(m_hitSensors);
            m_bodySensor =
                m_hitSensors->AddShape(this, "Body", GL::Level::SensorKind::Unset, NS::HitSensorShape::Sphere);
            m_attackSensor =
                m_hitSensors->AddShape(this, "Attack", GL::Level::SensorKind::Unset, NS::HitSensorShape::Sphere);
            NS::Cast<NS::ShapeHitSensor>(m_bodySensor)->SetSphere(0.5f);
            NS::Cast<NS::ShapeHitSensor>(m_attackSensor)->SetSphere(0.8f);
            CreateClassObj(m_actorAction);
            NS::StateMachineOf<ActionProbeActor>* machine = nullptr;
            (void)BuildStateMachine<ActionProbeActor, ActionIdleState, ActionRunState>(this, machine);
        }

    private:
        NS::HitSensor* m_bodySensor = nullptr;
        NS::HitSensor* m_attackSensor = nullptr;
    };

    void ActionRunState::OnEnter(ActionProbeActor* owner)
    {
        NS_ASSERT(Game, owner != nullptr, "状態の持ち主が無い");
        if (!owner->startOnEnter)
        {
            return;
        }
        owner->started = owner->startByName ? owner->StartAction(owner->actionName) :
                                              owner->StartStateAction(owner->actionName);
    }

    void ActionRunState::OnStep(ActionProbeActor* owner, float)
    {
        NS_ASSERT(Game, owner != nullptr, "状態の持ち主が無い");
        owner->endSeen.push_back(NS::IsStateEnd(owner));
    }
} // namespace

NS_PLACEABLE(ActionProbeActor, "試しの動作")

namespace
{
    constexpr const char* k_ActionProbeName = "ActionProbeActor";

    // 名前 name の効果音を鳴らす項目。音の装置を持たない試しの場では鳴らず、始まった事だけが残る
    NS::ActorActionEvent SoundEvent(std::string name, int start)
    {
        NS::ActionSoundInfo item;
        item.sound = NS::AssetManager::Get().LoadSound(name);
        return NS::ActorActionEvent{.item = item, .start = start, .length = 1};
    }

    // actions を書いた .actor を敷いて、原点にアクターを置いた場面
    struct ActionScene
    {
        NS::Scene scene;
        ActionProbeActor* self = nullptr;
        std::vector<std::string> started; // 始まった効果音の項目の名前。始まった順
        // 前の Step で読んだ動作とフレーム。ヒットストップの間は Advance が呼ばれず、StartedEvents
        // が前のフレームのまま残る
        const NS::ActorActionInfo* readAction = nullptr;
        int readFrame = -1;

        explicit ActionScene(const std::vector<NS::ActorActionInfo>& actions)
        {
            nlohmann::json actorFile = CodeValuesActorFile(k_ActionProbeName);
            NS::WriteActorActions(actorFile, actions);
            const ScopedActorFile scoped(k_ActionProbeName, std::move(actorFile));
            self = SpawnFromActorFile<ActionProbeActor>(scene, "ActionProbeActor", "Self");
        }

        // self の状態を動作の状態へ移す予約をする。次の Step の頭で入る
        void Enter(std::string name)
        {
            self->actionName = std::move(name);
            (void)self->GetStateMachine()->Change(NS::StateIdOf<ActionRunState>());
        }

        // 1 フレーム進め、その歩に始まった効果音の項目の名前を started へ足す
        void Step()
        {
            scene.OnUpdate();
            const NS::ActorAction& actions = *self->ActorActionClassObj();
            const NS::ActorActionInfo* action = actions.CurrentAction();
            if (action == nullptr || (action == readAction && actions.Frame() == readFrame))
            {
                return;
            }
            readAction = action;
            readFrame = actions.Frame();
            for (const std::size_t index : actions.StartedEvents())
            {
                if (const NS::ActionSoundInfo* sound = action->events[index].item.As<NS::ActionSoundInfo>())
                {
                    if (sound->sound != nullptr)
                    {
                        started.push_back(sound->sound->Path());
                    }
                    else
                    {
                        started.emplace_back();
                    }
                }
            }
        }

        [[nodiscard]] const std::vector<std::string>& Started() const noexcept { return started; }
    };

    using Names = std::vector<std::string>;
    using Indices = std::vector<std::size_t>;
} // namespace

// 事象は状態に入ってからの歩で起き、同じ歩の事象は並びの順に起きる。始まった事象は記録から読める
TEST(ActorAction, CuesAdvanceAndStopByName)
{
    ActionScene probes({
        {.name = "First", .events = {{TestActionItemInfo{.amount = 2.0f}, 0, 1},
                                      {TestActionItemInfo{.amount = 100.0f}, 3, 1}},
         .kind = NS::ActionKind::Cue},
        {.name = "Second", .events = {{TestActionItemInfo{.amount = 3.0f}, 2, 1}}, .kind = NS::ActionKind::Cue},
    });
    ASSERT_NE(probes.self, nullptr);
    ASSERT_TRUE(probes.self->StartCue("First"));
    EXPECT_FLOAT_EQ(probes.self->TransformObj().Position().x, 2.0f);
    ASSERT_TRUE(probes.self->StartCue("Second", {.origin = NS::Vector3{10.0f, 0.0f, 0.0f}, .scale = 2.0f}));
    probes.self->StopCue("First");
    probes.Step();
    EXPECT_FLOAT_EQ(probes.self->TransformObj().Position().x, 2.0f);
    probes.Step();
    EXPECT_FLOAT_EQ(probes.self->TransformObj().Position().x, 16.0f);
    probes.Step();
    EXPECT_FLOAT_EQ(probes.self->TransformObj().Position().x, 16.0f);
}

TEST(ActorAction, ActionsAndCuesUseSeparateStartAndStopCalls)
{
    ActionScene probes({
        {.name = "Move", .length = 1, .events = {{TestActionItemInfo{.amount = 2.0f}, 0, 1}}},
        {.name = "Landing", .events = {{TestActionItemInfo{.amount = 3.0f}, 0, 4}}, .kind = NS::ActionKind::Cue},
    });
    ASSERT_NE(probes.self, nullptr);
    const NS::ActorAction& actions = *probes.self->ActorActionClassObj();
    probes.Enter("Move");
    probes.Step();
    ASSERT_TRUE(probes.self->started);
    ASSERT_TRUE(NS::IsStateEnd(probes.self));
    ASSERT_TRUE(probes.self->StartCue("Landing"));
    EXPECT_FALSE(probes.self->StartCue("Move"));
    EXPECT_FALSE(probes.self->StartAction("Landing"));
    EXPECT_FALSE(probes.self->StartStateAction("Landing"));
    EXPECT_TRUE(NS::IsStateEnd(probes.self));

    probes.self->StopAction("Landing");
    probes.self->StopCue("Move");
    EXPECT_EQ(actions.CurrentName(), "Move");
    EXPECT_TRUE(actions.IsCuePlaying("Landing"));
    probes.self->StopAction("Move");
    EXPECT_FALSE(actions.IsRunning());
    EXPECT_TRUE(actions.IsCuePlaying("Landing"));
    probes.self->StopCue("Landing");
    EXPECT_FALSE(actions.IsCuePlaying("Landing"));
}

TEST(ActorAction, EventsStartOnTheStateStepsInFileOrder)
{
    NS::ActorActionInfo action;
    action.name = "Run";
    action.events = {SoundEvent("A", 0), SoundEvent("Z", 2), SoundEvent("Y", 2), SoundEvent("D", 4)};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    const NS::ActorAction& actions = *probes.self->ActorActionClassObj();
    probes.Enter("Run");

    const Names expected[] = {{"A"}, {"A"}, {"A", "Z", "Y"}, {"A", "Z", "Y"}, {"A", "Z", "Y", "D"}};
    const Indices started[] = {{0}, {}, {1, 2}, {}, {3}};
    for (int frame = 0; frame < 5; ++frame)
    {
        SCOPED_TRACE(frame);
        probes.Step();
        EXPECT_EQ(probes.Started(), expected[frame]);
        EXPECT_EQ(actions.StartedEvents(), started[frame]);
        EXPECT_EQ(actions.Frame(), frame);
    }
    EXPECT_TRUE(probes.self->started);
    EXPECT_EQ(actions.CurrentName(), "Run");
}

// 状態に結ばずに始めた動作は、フレーム 0 の後に結んだクリップの時刻で進む。1 回に 2 フレーム以上進むと、
// 飛んだフレームの事象も起こす
TEST(ActorAction, AnActionWithoutAStateFollowsTheBoundClipTime)
{
    NS::ActorActionInfo action;
    action.name = "Wave";
    action.events = {SoundEvent("A", 0), SoundEvent("B", 1), SoundEvent("C", 2), SoundEvent("D", 4)};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    NS::ActorAction& actions = *probes.self->ActorActionClassObj();
    const float step = NS::OS::FrameTimer::FixedDelta();
    const NS::Anim::AnimClip clip = ClipOf(step * 30.0f);
    ASSERT_TRUE(actions.Start("Wave"));

    actions.Advance(NS::ActionClock{});
    EXPECT_EQ(actions.StartedEvents(), Indices{0});
    actions.BindClip(NS::ActionClock{.clip = &clip});
    // クリップの時刻が進まなければ、事象は起きない
    actions.Advance(NS::ActionClock{.clip = &clip});
    EXPECT_TRUE(actions.StartedEvents().empty());
    actions.Advance(NS::ActionClock{.clip = &clip, .clipTime = step * 2.5f});
    EXPECT_EQ(actions.StartedEvents(), (Indices{1, 2}));
    EXPECT_EQ(actions.Frame(), 2);
    actions.Advance(NS::ActionClock{.clip = &clip, .clipTime = step * 4.5f});
    EXPECT_EQ(actions.StartedEvents(), Indices{3});
}

// クリップの時刻を 1 フレームずつ足しても、float の誤差で事象が次のフレームへずれない
TEST(ActorAction, TheClipTimeAddsUpOneFrameAtATime)
{
    NS::ActorActionInfo action;
    action.name = "Wave";
    for (int frame = 0; frame < 60; ++frame)
    {
        action.events.push_back(SoundEvent("F", frame));
    }
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    NS::ActorAction& actions = *probes.self->ActorActionClassObj();
    const float step = NS::OS::FrameTimer::FixedDelta();
    const NS::Anim::AnimClip clip = ClipOf(step * 120.0f);
    ASSERT_TRUE(actions.Start("Wave"));
    actions.Advance(NS::ActionClock{});
    actions.BindClip(NS::ActionClock{.clip = &clip});
    float time = 0.0f;
    for (int frame = 1; frame < 60; ++frame)
    {
        time += step;
        actions.Advance(NS::ActionClock{.clip = &clip, .clipTime = time});
        ASSERT_EQ(actions.Frame(), frame);
        ASSERT_EQ(actions.StartedEvents(), Indices{static_cast<std::size_t>(frame)});
    }
}

// 結んだクリップが 1 周すると、フレーム 0 から事象をもう一度起こす
TEST(ActorAction, ALoopOfTheBoundClipStartsTheEventsAgain)
{
    NS::ActorActionInfo action;
    action.name = "Step";
    action.events = {SoundEvent("A", 0), SoundEvent("B", 1)};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    NS::ActorAction& actions = *probes.self->ActorActionClassObj();
    const float step = NS::OS::FrameTimer::FixedDelta();
    const NS::Anim::AnimClip clip = ClipOf(step * 3.0f);
    ASSERT_TRUE(actions.Start("Step"));
    actions.Advance(NS::ActionClock{});
    actions.BindClip(NS::ActionClock{.clip = &clip});
    actions.Advance(NS::ActionClock{.clip = &clip, .clipTime = step * 1.5f});
    EXPECT_EQ(actions.StartedEvents(), Indices{1});

    actions.Advance(NS::ActionClock{.clip = &clip, .clipTime = step * 0.2f, .clipLoops = 1});
    EXPECT_EQ(actions.StartedEvents(), Indices{0});
    EXPECT_EQ(actions.Frame(), 0);
    actions.Advance(NS::ActionClock{.clip = &clip, .clipTime = step * 1.2f, .clipLoops = 1});
    EXPECT_EQ(actions.StartedEvents(), Indices{1});
}

// 結んだクリップが別のクリップへ替わると動作は止まる。クリップが無いまま結んだ動作と、長さが 0 のクリップに
// 結んだ動作はフレーム 0 のまま
TEST(ActorAction, AnotherClipStopsABoundActionAndNoClipUsesFixedFrames)
{
    NS::ActorActionInfo action;
    action.name = "Step";
    action.events = {SoundEvent("A", 0), SoundEvent("B", 1)};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    NS::ActorAction& actions = *probes.self->ActorActionClassObj();
    const float step = NS::OS::FrameTimer::FixedDelta();
    const NS::Anim::AnimClip bound = ClipOf(step * 30.0f);
    const NS::Anim::AnimClip other = ClipOf(step * 30.0f);
    const NS::Anim::AnimClip empty = ClipOf(0.0f);

    ASSERT_TRUE(actions.Start("Step"));
    actions.Advance(NS::ActionClock{});
    actions.BindClip(NS::ActionClock{.clip = &bound});
    actions.Advance(NS::ActionClock{.clip = &other, .clipTime = step * 5.0f, .clipLoops = 2});
    EXPECT_TRUE(actions.StartedEvents().empty());
    EXPECT_FALSE(actions.IsRunning());

    for (const NS::Anim::AnimClip* clip : {static_cast<const NS::Anim::AnimClip*>(nullptr), &empty})
    {
        ASSERT_TRUE(actions.Start("Step"));
        actions.Advance(NS::ActionClock{});
        actions.BindClip(NS::ActionClock{.clip = clip});
        actions.Advance(NS::ActionClock{.clip = clip, .clipTime = step * 5.0f, .clipLoops = 1});
        EXPECT_EQ(actions.StartedEvents(), Indices{1});
        EXPECT_EQ(actions.Frame(), 1);
        EXPECT_TRUE(actions.IsRunning());
    }
}

// 流れていたクリップの途中で結ぶと、結んだ時刻から数える。前のフレームの事象をまとめて起こさない
TEST(ActorAction, BindingMidClipCountsFromTheBoundTime)
{
    NS::ActorActionInfo action;
    action.name = "Step";
    for (int frame = 0; frame < 8; ++frame)
    {
        action.events.push_back(SoundEvent("F", frame));
    }
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    NS::ActorAction& actions = *probes.self->ActorActionClassObj();
    const float step = NS::OS::FrameTimer::FixedDelta();
    const NS::Anim::AnimClip clip = ClipOf(step * 30.0f);
    ASSERT_TRUE(actions.Start("Step"));
    actions.Advance(NS::ActionClock{});
    actions.BindClip(NS::ActionClock{.clip = &clip, .clipTime = step * 5.5f});
    actions.Advance(NS::ActionClock{.clip = &clip, .clipTime = step * 6.2f});
    EXPECT_EQ(actions.StartedEvents(), Indices{6});
}

// 1 周の間に Advance が来ずにクリップの終わりを越えても、前の周の残りのフレームを起こしてからフレーム 0 へ戻る
TEST(ActorAction, ALoopRunsTheRestOfThePreviousLapFirst)
{
    NS::ActorActionInfo action;
    action.name = "Step";
    action.events = {SoundEvent("A", 0), SoundEvent("B", 1), SoundEvent("C", 2)};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    NS::ActorAction& actions = *probes.self->ActorActionClassObj();
    const float step = NS::OS::FrameTimer::FixedDelta();
    const NS::Anim::AnimClip clip = ClipOf(step * 3.0f);
    ASSERT_TRUE(actions.Start("Step"));
    actions.Advance(NS::ActionClock{});
    actions.BindClip(NS::ActionClock{.clip = &clip});
    actions.Advance(NS::ActionClock{.clip = &clip, .clipTime = step * 1.2f});
    EXPECT_EQ(actions.StartedEvents(), Indices{1});
    actions.Advance(NS::ActionClock{.clip = &clip, .clipTime = step * 0.5f, .clipLoops = 1});
    EXPECT_EQ(actions.StartedEvents(), (Indices{2, 0}));
}

// 1 回の Advance の間に 2 周以上したら、過ぎた周の事象も起こす
TEST(ActorAction, SkippedLapsRunTheirEventsToo)
{
    NS::ActorActionInfo action;
    action.name = "Step";
    action.events = {SoundEvent("A", 0), SoundEvent("B", 1)};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    NS::ActorAction& actions = *probes.self->ActorActionClassObj();
    const float step = NS::OS::FrameTimer::FixedDelta();
    const NS::Anim::AnimClip clip = ClipOf(step * 2.0f);
    ASSERT_TRUE(actions.Start("Step"));
    actions.Advance(NS::ActionClock{});
    actions.BindClip(NS::ActionClock{.clip = &clip});
    actions.Advance(NS::ActionClock{.clip = &clip, .clipTime = step * 0.5f, .clipLoops = 3});
    // 0 周目の残り (1)、1 周目と 2 周目 (0・1 を 2 回)、3 周目の頭 (0)
    EXPECT_EQ(actions.StartedEvents(), (Indices{1, 0, 1, 0, 1, 0}));
}

TEST(ActorAction, AnUnboundActionIgnoresTheTimingOfAnotherClip)
{
    NS::ActorActionInfo action;
    action.name = "Step";
    action.events = {SoundEvent("A", 0), SoundEvent("B", 1)};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    NS::ActorAction& actions = *probes.self->ActorActionClassObj();
    const float step = NS::OS::FrameTimer::FixedDelta();
    const NS::Anim::AnimClip clip = ClipOf(step * 30.0f);
    ASSERT_TRUE(actions.Start("Step"));
    actions.Advance(NS::ActionClock{});
    actions.BindClip(NS::ActionClock{});
    actions.Advance(NS::ActionClock{.clip = &clip, .clipTime = step * 2.0f, .clipLoops = 1});
    EXPECT_EQ(actions.StartedEvents(), Indices{1});
    EXPECT_TRUE(actions.IsRunning());
    EXPECT_EQ(actions.Frame(), 1);
}

// 同じクリップが頭から流れ直すと (ループの回数が減ると)、フレーム 0 から起こし直す
TEST(ActorAction, TheSameClipRestartedStartsTheEventsAgain)
{
    NS::ActorActionInfo action;
    action.name = "Step";
    action.events = {SoundEvent("A", 0), SoundEvent("B", 1), SoundEvent("C", 5)};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    NS::ActorAction& actions = *probes.self->ActorActionClassObj();
    const float step = NS::OS::FrameTimer::FixedDelta();
    const NS::Anim::AnimClip clip = ClipOf(step * 10.0f);
    ASSERT_TRUE(actions.Start("Step"));
    actions.Advance(NS::ActionClock{});
    actions.BindClip(NS::ActionClock{.clip = &clip, .clipLoops = 2});
    actions.Advance(NS::ActionClock{.clip = &clip, .clipTime = step * 5.5f, .clipLoops = 2});
    EXPECT_EQ(actions.StartedEvents(), (Indices{1, 2}));
    actions.Advance(NS::ActionClock{.clip = &clip, .clipTime = step * 1.5f});
    EXPECT_EQ(actions.StartedEvents(), (Indices{0, 1}));
}

// アニメーションはクリップが 1 周するたびにループの回数を足し、別のクリップを流すと 0 に戻す
TEST(ActorAction, TheAnimationCountsTheLoopsOfItsClip)
{
    const float step = NS::OS::FrameTimer::FixedDelta();
    const NS::Anim::AnimClip first = ClipOf(step * 3.0f);
    const NS::Anim::AnimClip second = ClipOf(step * 3.0f);
    NS::Model model;
    NS::Animation animation;
    animation.Play(&first);
    for (int frame = 0; frame < 7; ++frame)
    {
        animation.Update(&model, step);
    }
    EXPECT_EQ(animation.LoopCount(), 2u);
    animation.Play(&first);
    EXPECT_EQ(animation.LoopCount(), 2u);
    animation.Play(&second);
    EXPECT_EQ(animation.LoopCount(), 0u);
}

// 名前で始めた動作は、始めた呼び出しの中でフレーム 0 の事象を起こす。
// 次の Update まで待つと、クリップの切り替えが 1 フレーム遅れる
TEST(ActorAction, StartingByNameRunsTheFirstFrameAtOnce)
{
    NS::ActorActionInfo action;
    action.name = "Wave";
    action.events = {SoundEvent("A", 0), SoundEvent("B", 1)};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    ASSERT_TRUE(probes.self->StartAction("Wave"));
    const NS::ActorAction& actions = *probes.self->ActorActionClassObj();
    EXPECT_EQ(actions.Frame(), 0);
    EXPECT_EQ(actions.StartedEvents(), Indices{0});
}

TEST(ActorAction, StartingWithoutAClipDuringUpdateRunsDelayedItemsOnLaterSteps)
{
    const NS::ActorActionInfo action{.name = "Jump", .events = {{TestFlashItem(0.6f, 6), 1, 6}}};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    probes.self->startByName = true;
    probes.Enter("Jump");
    probes.Step();
    EXPECT_EQ(probes.self->ActorActionClassObj()->Frame(), 0);
    EXPECT_EQ(probes.scene.GetSceneRenderer()->ActiveScreenFrames(), 0);
    probes.Step();
    EXPECT_EQ(probes.self->ActorActionClassObj()->Frame(), 1);
    EXPECT_GT(probes.scene.GetSceneRenderer()->ActiveScreenFrames(), 0);
}

// 始まった項目は持ち主の SceneActor が自分の場面へ頼む。画面の光の項目は、場面の画面の光を始める
TEST(ActorAction, TheOwnerRunsTheStartedItems)
{
    const auto screen = TestFlashItem(0.6f, 6);
    NS::ActorActionInfo action;
    action.name = "Run";
    action.events = {{screen, 1, 6}};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    probes.Enter("Run");
    probes.Step();
    EXPECT_EQ(probes.scene.GetSceneRenderer()->ActiveScreenFrames(), 0);
    probes.Step();
    EXPECT_GT(probes.scene.GetSceneRenderer()->ActiveScreenFrames(), 0);
}

TEST(ActorAction, CameraCurvesComposeAndStoppingOneActionPreservesTheOther)
{
    NS::ActionCameraInfo camera;
    camera.fovOffset.keys[0] = {0.0f, 5.0f};
    camera.fovOffset.keys[1] = {2.0f, 9.0f};
    camera.fovOffset.count = 2;
    camera.positionRight.keys[0] = {0.0f, 1.0f};
    camera.positionRight.count = 1;
    NS::ActorActionInfo push;
    push.name = "Push";
    push.kind = NS::ActionKind::Cue;
    push.events = {{camera, 0, 4}};
    camera.fovOffset.keys[0].y = 3.0f;
    camera.fovOffset.count = 1;
    camera.positionRight.count = 0;
    NS::ActorActionInfo zoom;
    zoom.name = "Zoom";
    zoom.kind = NS::ActionKind::Cue;
    zoom.events = {{camera, 0, 8}};

    ActionScene probes({push, zoom});
    ASSERT_NE(probes.self, nullptr);
    ASSERT_NE(PlaceViewCamera(probes.scene, {0.0f, 0.0f, -5.0f}, {}), nullptr);
    probes.Step();
    NS::CameraManager& manager = *probes.scene.GetCameraManager();
    const std::optional<NS::CameraPose> base = manager.ComposePose(1.0f);
    ASSERT_TRUE(base);
    ASSERT_TRUE(probes.self->StartCue("Push", {.scale = 2.0f}));
    ASSERT_TRUE(probes.self->StartCue("Zoom"));
    const std::optional<NS::CameraPose> initial = manager.ComposePose(1.0f);
    ASSERT_TRUE(initial);
    EXPECT_NEAR(initial->fovY.value, base->fovY.value + NS::DegreesToRadians(13.0f), 0.0001f);
    EXPECT_NEAR(std::abs(initial->position.x - base->position.x), 2.0f, 0.0001f);
    probes.Step();
    const std::optional<NS::CameraPose> advanced = manager.ComposePose(1.0f);
    ASSERT_TRUE(advanced);
    EXPECT_NEAR(advanced->fovY.value, base->fovY.value + NS::DegreesToRadians(17.0f), 0.0001f);
    probes.self->StopCue("Push");
    const std::optional<NS::CameraPose> remaining = manager.ComposePose(1.0f);
    ASSERT_TRUE(remaining);
    EXPECT_NEAR(remaining->fovY.value, base->fovY.value + NS::DegreesToRadians(3.0f), 0.0001f);
    EXPECT_NEAR(remaining->position.x, base->position.x, 0.0001f);
}

// 止めの間は状態の歩が進まないので、動作の時計も進まない
TEST(ActorAction, TheClockHoldsDuringTheHitStop)
{
    NS::ActorActionInfo action;
    action.name = "Run";
    action.events = {SoundEvent("A", 0), SoundEvent("B", 1)};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    probes.Enter("Run");
    probes.Step();
    ASSERT_EQ(probes.Started(), Names{"A"});
    probes.self->RequestHitStop(3);
    for (int frame = 0; frame < 3; ++frame)
    {
        SCOPED_TRACE(frame);
        probes.Step();
        EXPECT_EQ(probes.Started(), Names{"A"});
        EXPECT_EQ(probes.self->ActorActionClassObj()->Frame(), 0);
    }
    probes.Step();
    EXPECT_EQ(probes.Started(), (Names{"A", "B"}));
}

// 状態が移ると、前の動作の残りの事象は起きない
TEST(ActorAction, LeavingTheStateDropsTheRestOfTheAction)
{
    NS::ActorActionInfo action;
    action.name = "Run";
    action.events = {SoundEvent("A", 0), SoundEvent("B", 3)};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    probes.Enter("Run");
    probes.Step();
    probes.Step();
    (void)probes.self->GetStateMachine()->Change(NS::StateIdOf<ActionIdleState>());
    for (int frame = 0; frame < 4; ++frame)
    {
        SCOPED_TRACE(frame);
        probes.Step();
        EXPECT_EQ(probes.Started(), Names{"A"});
        EXPECT_FALSE(probes.self->ActorActionClassObj()->IsRunning());
    }
}

// センサーの入り切りは始まりの歩に効き、終わりの歩に戻る。途中で状態を出ても戻る
TEST(ActorAction, SensorSwitchesHoldForTheirLength)
{
    NS::ActorActionInfo flicker;
    flicker.name = "Flicker";
    flicker.sensors = {{.sensor = "Body", .valid = false, .start = 1, .length = 2}};
    NS::ActorActionInfo hold;
    hold.name = "Hold";
    hold.sensors = {{.sensor = "Attack", .valid = false, .start = 0, .length = 10}};
    ActionScene probes({flicker, hold});
    ASSERT_NE(probes.self, nullptr);
    const NS::HitSensor& body = *probes.self->HitSensorsClassObj()->Find("Body");
    const NS::HitSensor& attack = *probes.self->HitSensorsClassObj()->Find("Attack");

    probes.Enter("Flicker");
    const bool bodyValid[] = {true, false, false, true, true};
    for (int frame = 0; frame < 5; ++frame)
    {
        SCOPED_TRACE(frame);
        probes.Step();
        EXPECT_EQ(body.IsValid(), bodyValid[frame]);
        EXPECT_TRUE(attack.IsValid());
    }

    (void)probes.self->GetStateMachine()->Change(NS::StateIdOf<ActionIdleState>());
    probes.Step();
    probes.Enter("Hold");
    probes.Step();
    EXPECT_FALSE(attack.IsValid());
    EXPECT_TRUE(body.IsValid());
    (void)probes.self->GetStateMachine()->Change(NS::StateIdOf<ActionIdleState>());
    probes.Step();
    EXPECT_TRUE(attack.IsValid());

    // 状態の中で動作を止めても、入り切りの途中のセンサーはその場で戻る
    probes.Enter("Hold");
    probes.Step();
    ASSERT_FALSE(attack.IsValid());
    probes.self->StopAction();
    EXPECT_TRUE(attack.IsValid());
}

TEST(ActorAction, IndependentSensorSwitchesRestoreTheOtherActionAndTheOriginalState)
{
    NS::ActorActionInfo bound;
    bound.name = "Bound";
    bound.sensors = {{.sensor = "Body", .valid = true, .start = 0, .length = 10}};
    NS::ActorActionInfo mute;
    mute.name = "Mute";
    mute.kind = NS::ActionKind::Cue;
    mute.sensors = {{.sensor = "Body", .valid = false, .start = 0, .length = 10}};
    NS::ActorActionInfo enable;
    enable.name = "Enable";
    enable.kind = NS::ActionKind::Cue;
    enable.sensors = {{.sensor = "Body", .valid = true, .start = 0, .length = 10}};
    NS::ActorActionInfo delayed;
    delayed.name = "Delayed";
    delayed.kind = NS::ActionKind::Cue;
    delayed.sensors = {{.sensor = "Body", .valid = true, .start = 1, .length = 2}};

    ActionScene probes({bound, mute, enable, delayed});
    ASSERT_NE(probes.self, nullptr);
    NS::HitSensor& body = *probes.self->HitSensorsClassObj()->Find("Body");
    body.Invalidate();
    probes.Enter("Bound");
    probes.Step();
    ASSERT_TRUE(body.IsValid());
    ASSERT_TRUE(probes.self->StartCue("Mute"));
    ASSERT_FALSE(body.IsValid());
    ASSERT_TRUE(probes.self->StartCue("Enable"));
    ASSERT_TRUE(body.IsValid());
    probes.self->StopCue("Mute");
    EXPECT_TRUE(body.IsValid());
    probes.self->StopCue("Enable");
    EXPECT_TRUE(body.IsValid());
    probes.self->StopAction();
    EXPECT_FALSE(body.IsValid());

    ASSERT_TRUE(probes.self->StartCue("Delayed"));
    EXPECT_FALSE(body.IsValid());
    probes.Step();
    EXPECT_TRUE(body.IsValid());
    probes.Step();
    EXPECT_TRUE(body.IsValid());
    probes.Step();
    EXPECT_FALSE(body.IsValid());
}

// 持ち主に無い名前の入り切りは、WARN を出してどのセンサーも切り替えない
TEST(ActorAction, SensorSwitchOfAMissingNameChangesNothing)
{
    NS::ActorActionInfo missing;
    missing.name = "Missing";
    missing.sensors = {{.sensor = "Tail", .valid = false, .start = 0, .length = 10}};
    ActionScene probes({missing});
    ASSERT_NE(probes.self, nullptr);
    const NS::HitSensor& body = *probes.self->HitSensorsClassObj()->Find("Body");
    const NS::HitSensor& attack = *probes.self->HitSensorsClassObj()->Find("Attack");

    const TestLogCapture log;
    probes.Enter("Missing");
    probes.Step();
    EXPECT_TRUE(body.IsValid());
    EXPECT_TRUE(attack.IsValid());
    EXPECT_EQ(log.WarningCount(), 1);
}

// 名前の無い動作は始めず、知らせる
TEST(ActorAction, AMissingActionIsNotStarted)
{
    ActionScene probes({});
    ASSERT_NE(probes.self, nullptr);
    const TestLogCapture log;
    probes.Enter("Nothing");
    probes.Step();
    EXPECT_FALSE(probes.self->started);
    EXPECT_FALSE(probes.self->ActorActionClassObj()->IsRunning());
    EXPECT_EQ(log.WarningCount(), 1);
}

// 状態の OnStep が動作の長さの回数だけ走ると、次の OnStep から状態の終わりと答える
TEST(ActorAction, TheStateEndsWhenItsStepsReachTheActionLength)
{
    NS::ActorActionInfo action;
    action.name = "Run";
    action.length = 3;
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    probes.Enter("Run");
    for (int frame = 0; frame < 5; ++frame)
    {
        probes.Step();
    }
    EXPECT_EQ(probes.self->endSeen, (std::vector<bool>{false, false, false, true, true}));
}

// 長さを決めていない動作・始まらなかった動作・動作の無いアクター・移る予約の後は、状態の終わりと答えない
TEST(ActorAction, TheStateDoesNotEndWithoutTheBoundActionLength)
{
    NS::EntityActor plain;
    EXPECT_FALSE(NS::IsStateEnd(&plain));

    NS::ActorActionInfo unset;
    unset.name = "Unset";
    NS::ActorActionInfo run;
    run.name = "Run";
    run.length = 1;
    ActionScene probes({unset, run});
    ASSERT_NE(probes.self, nullptr);
    probes.Enter("Unset");
    for (int frame = 0; frame < 3; ++frame)
    {
        probes.Step();
    }
    EXPECT_EQ(probes.self->endSeen, (std::vector<bool>{false, false, false}));

    (void)probes.self->GetStateMachine()->Change(NS::StateIdOf<ActionIdleState>());
    probes.Step();
    probes.self->endSeen.clear();
    {
        const TestLogCapture log;
        probes.Enter("Nothing");
        for (int frame = 0; frame < 3; ++frame)
        {
            probes.Step();
        }
    }
    EXPECT_EQ(probes.self->endSeen, (std::vector<bool>{false, false, false}));

    (void)probes.self->GetStateMachine()->Change(NS::StateIdOf<ActionIdleState>());
    probes.Step();
    probes.Enter("Run");
    probes.Step();
    probes.Step();
    ASSERT_TRUE(NS::IsStateEnd(probes.self));
    // 移る予約の間は、移る先の状態を前の状態に結んだ動作の長さで答えない
    (void)probes.self->GetStateMachine()->Change(NS::StateIdOf<ActionIdleState>());
    EXPECT_FALSE(NS::IsStateEnd(probes.self));
}

// 途中で動作が止まっても (Stop・読み直し)、状態は動作を始めた時の長さで終わる
TEST(ActorAction, TheStateEndsEvenIfTheActionStopsMidway)
{
    NS::ActorActionInfo run;
    run.name = "Run";
    run.length = 3;
    ActionScene probes({run});
    ASSERT_NE(probes.self, nullptr);
    probes.Enter("Run");
    probes.Step();
    probes.self->StopAction();
    for (int frame = 0; frame < 3; ++frame)
    {
        probes.Step();
    }
    EXPECT_EQ(probes.self->endSeen, (std::vector<bool>{false, false, false, true}));

    (void)probes.self->GetStateMachine()->Change(NS::StateIdOf<ActionIdleState>());
    probes.Step();
    probes.self->endSeen.clear();
    probes.Enter("Run");
    probes.Step();
    probes.self->ReloadActions();
    for (int frame = 0; frame < 3; ++frame)
    {
        probes.Step();
    }
    EXPECT_EQ(probes.self->endSeen, (std::vector<bool>{false, false, false, true}));
}

// 動作を始めずに同じ状態へ入り直すと、前に入った時の動作の長さでは終わらない
TEST(ActorAction, ReenteringWithoutStartDoesNotUseThePreviousLength)
{
    NS::ActorActionInfo run;
    run.name = "Run";
    run.length = 2;
    ActionScene probes({run});
    ASSERT_NE(probes.self, nullptr);
    probes.Enter("Run");
    for (int frame = 0; frame < 3; ++frame)
    {
        probes.Step();
    }
    ASSERT_EQ(probes.self->endSeen, (std::vector<bool>{false, false, true}));

    probes.self->StopAction();
    (void)probes.self->GetStateMachine()->Change(NS::StateIdOf<ActionIdleState>());
    probes.Step();
    probes.self->endSeen.clear();
    probes.self->startOnEnter = false;
    probes.Enter("Run");
    for (int frame = 0; frame < 4; ++frame)
    {
        probes.Step();
    }
    EXPECT_EQ(probes.self->endSeen, (std::vector<bool>{false, false, false, false}));
}

// 予約し直した先が動作を始めた状態と同じでも、移る予約の間は状態の終わりと答えない
TEST(ActorAction, TheStateDoesNotEndWhileReservedBackIntoTheSameState)
{
    NS::ActorActionInfo run;
    run.name = "Run";
    run.length = 1;
    ActionScene probes({run});
    ASSERT_NE(probes.self, nullptr);
    probes.Enter("Run");
    probes.Step();
    ASSERT_TRUE(probes.self->ActorActionClassObj()->IsRunning());
    (void)probes.self->GetStateMachine()->Change(NS::StateIdOf<ActionIdleState>());
    (void)probes.self->GetStateMachine()->Change(NS::StateIdOf<ActionRunState>());
    EXPECT_FALSE(NS::IsStateEnd(probes.self));
}

// 動作の並びを直接渡すと、渡した並びに替わり、走っている動作は止まる
TEST(ActorAction, SetActionsReplacesTheListAndStopsTheRunningAction)
{
    NS::ActorActionInfo run;
    run.name = "Run";
    run.events = {SoundEvent("A", 0)};
    NS::ActorActionInfo wave;
    wave.name = "Wave";
    ActionScene probes({run});
    ASSERT_NE(probes.self, nullptr);
    probes.Enter("Run");
    probes.Step();
    NS::ActorAction* actions = probes.self->ActorActionClassObj();
    ASSERT_TRUE(actions->IsRunning());

    actions->SetActions({wave});
    EXPECT_FALSE(actions->IsRunning());
    ASSERT_EQ(actions->Actions().size(), 1u);
    EXPECT_EQ(actions->Actions()[0].name, "Wave");
    EXPECT_EQ(actions->FindAction("Run"), nullptr);
}

// 読み直しは、.actor の文書の並びをそのまま入れる
TEST(ActorAction, ReloadActionsReadsTheSameListAsTheActorFile)
{
    NS::ActorActionInfo run;
    run.name = "Run";
    run.events = {SoundEvent("A", 0), SoundEvent("B", 3)};
    NS::ActorActionInfo wave;
    wave.name = "Wave";
    wave.length = 12;
    nlohmann::json actorFile = CodeValuesActorFile(k_ActionProbeName);
    NS::WriteActorActions(actorFile, {run, wave});
    const ScopedActorFile scoped(k_ActionProbeName, std::move(actorFile));
    NS::Scene scene;
    ActionProbeActor* self = SpawnFromActorFile<ActionProbeActor>(scene, "ActionProbeActor", "Self");
    ASSERT_NE(self, nullptr);
    NS::ActorAction* actions = self->ActorActionClassObj();
    actions->SetActions({});
    ASSERT_TRUE(actions->Actions().empty());

    self->ReloadActions();
    ASSERT_EQ(actions->Actions().size(), 2u);
    EXPECT_EQ(actions->Actions()[0].name, "Run");
    EXPECT_EQ(actions->Actions()[0].events.size(), 2u);
    EXPECT_EQ(actions->Actions()[0].events[1].start, 3);
    EXPECT_EQ(actions->Actions()[1].name, "Wave");
    EXPECT_EQ(actions->Actions()[1].length, 12);
}

// 名前の動作のフレームを指して、そのフレームに始まる事象とセンサーの入り切りだけを頼める。
// 動作は始まらず、時計も進まない。エディタの下見が、止めた主役へ帯のフレームを渡すのに使う
TEST(ActorAction, RunActionEventsAtRunsTheItemsOfThatFrameWithoutStartingTheAction)
{
    const auto screen = TestFlashItem(0.6f, 6);
    NS::ActorActionInfo action;
    action.name = "Run";
    action.events = {{screen, 2, 6}};
    action.sensors = {{.sensor = "Body", .valid = false, .start = 1, .length = 2}};
    ActionScene probes({action});
    ASSERT_NE(probes.self, nullptr);
    const NS::HitSensor& body = *probes.self->HitSensorsClassObj()->Find("Body");
    const NS::ActorAction& actions = *probes.self->ActorActionClassObj();

    EXPECT_TRUE(probes.self->RunActionEventsAt("Run", 0));
    EXPECT_TRUE(body.IsValid());
    EXPECT_EQ(probes.scene.GetSceneRenderer()->ActiveScreenFrames(), 0);

    EXPECT_TRUE(probes.self->RunActionEventsAt("Run", 1));
    EXPECT_FALSE(body.IsValid());
    EXPECT_EQ(probes.scene.GetSceneRenderer()->ActiveScreenFrames(), 0);

    EXPECT_TRUE(probes.self->RunActionEventsAt("Run", 2));
    EXPECT_FALSE(body.IsValid());
    EXPECT_GT(probes.scene.GetSceneRenderer()->ActiveScreenFrames(), 0);

    EXPECT_TRUE(probes.self->RunActionEventsAt("Run", 3));
    EXPECT_TRUE(body.IsValid()) << "始まり + 長さのフレームに逆へ戻す";

    EXPECT_FALSE(actions.IsRunning());
    EXPECT_EQ(actions.Frame(), -1);
    EXPECT_FALSE(probes.self->RunActionEventsAt("Nothing", 0));
}
