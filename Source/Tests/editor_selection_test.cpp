#include "Editor/EditorActors.h"
#include "Editor/ActionTimelinePanel.h"
#include "Editor/GizmoEditor.h"
#include "Editor/GridMath.h"
#include "Editor/InspectorPanel.h"
#include "Editor/EditorController.h"
#include "Editor/PanelIds.h"
#include "Editor/PlacementCatalog.h"
#include "Editor/QuitModal.h"
#include "Game/Scene/GameScene.h"
#include "Game/Camera/FollowCameraActor.h"
#include "Game/Stage/GoalActor.h"
#include "NSlib/App/Application.h"
#include "NSlib/App/Layer.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/ActorList.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/Asset/MaterialFile.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/SubObjEntry.h"
#include "NSlib/CoreObject/Reflection/ReflectedSubObjs.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneCamera.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/Input.h"
#include "NSlib/Core/Windows/Mouse.h"
#include "NSlib/Core/Windows/StringUtils.h"
#include "Tests/TestActorFile.h"
#include "Tests/TestEditorEdits.h"
#include "Tests/TestSceneSetup.h"
#include "Tests/TestCheckLayer.h"
#include "Tests/TestHeadlessImGui.h"
#include "Tests/TestHiddenApp.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

using NS::Ed::EditorController;

namespace
{
    std::optional<NS::Vector2> FindMoveHandle(const NS::SceneActor* target,
                                              const NS::Matrix& viewProjection,
                                              const NS::Ed::ViewRect& view)
    {
        NS_ASSERT(Game, target != nullptr, "FindMoveHandle: 渡したアクターか部品が無い");
        const NS::AffineDecomposition world = NS::DecomposeAffine(target->Transform().WorldMatrix());
        for (int y = 0; y < view.height; ++y)
        {
            for (int x = 0; x < view.width; ++x)
            {
                const NS::Vector2 point{static_cast<float>(x), static_cast<float>(y)};
                if (NS::Ed::GizmoEditor::ToolHandlePick(world.translation,
                                                            world.rotation,
                                                            NS::Ed::GizmoTool::Move,
                                                            point,
                                                            viewProjection,
                                                            NS::Ed::ViewRectSize(view)) !=
                    NS::Ed::GizmoAxis::None)
                {
                    return point;
                }
            }
        }
        return std::nullopt;
    }

    void DragHandle(EditorController& editor, NS::OS::Mouse& mouse, NS::Vector2 handle)
    {
        mouse.OnMove(static_cast<int>(handle.x), static_cast<int>(handle.y));
        mouse.OnButtonDown(NS::OS::MouseButton::Left);
        editor.Tick();
        NS::OS::Input::Get().Update();
        mouse.OnMove(static_cast<int>(handle.x) + 30, static_cast<int>(handle.y) + 20);
        for (int frame = 0; frame < 4; ++frame)
        {
            editor.Tick();
            NS::OS::Input::Get().Update();
        }
        mouse.OnButtonUp(NS::OS::MouseButton::Left);
        editor.Tick();
        NS::OS::Input::Get().Update();
    }

    // テスト用の組は RTTI を持たないので、リフレクションの型で確かめてから下の型へ直す
    FollowCameraActor* AsFollowCamera(NS::SceneActor* actor)
    {
        if (actor == nullptr || actor->GetReflection() != FollowCameraActor::StaticReflection())
        {
            return nullptr;
        }
        return static_cast<FollowCameraActor*>(actor);
    }
}

// 自機もほかのアクターと同じく、選んで複製・削除でき、削除は取り消しで戻る
TEST(EditorSelection, ThePlayerIsDuplicatedAndDeletedLikeOtherActors)
{
    GameScene scene;
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "PlayerActor", 2, NS::Vector3{0.0f, 1.0f, 0.0f});
    AddActorJson(doc, "GoalActor", 3, NS::Vector3{4.0f, 0.0f, 0.0f});
    scene.ResetFromJson(doc);
    EditorController editor(scene);
    ASSERT_EQ(scene.Actors().ActorCount(), 2u);

    editor.SelectActorById(2);
    NS::uint64 version = editor.Editor().EditVersion();
    editor.DuplicateSelectedActor();
    EXPECT_EQ(scene.Actors().ActorCount(), 3u);
    EXPECT_EQ(editor.Editor().EditVersion(), version + 1);
    const NS::uint32 copy = editor.SelectedActorId();
    ASSERT_NE(copy, 2u);
    ASSERT_NE(scene.Actors().FindByActorId(copy), nullptr);
    EXPECT_EQ(scene.Actors().FindByActorId(copy)->ClassName(), scene.Actors().FindByActorId(2)->ClassName());

    editor.SelectActorById(2);
    version = editor.Editor().EditVersion();
    editor.DeleteSelectedActor();
    EXPECT_EQ(scene.Actors().FindByActorId(2), nullptr);
    EXPECT_EQ(scene.Actors().ActorCount(), 2u);
    EXPECT_EQ(editor.Editor().EditVersion(), version + 1);

    ASSERT_TRUE(editor.Editor().Undo().Undo());
    EXPECT_NE(scene.Actors().FindByActorId(2), nullptr);
    EXPECT_EQ(scene.Actors().ActorCount(), 3u);
}

TEST(EditorSelection, EscapeClearsTheSelection)
{
    NS::Application app(HiddenAppDesc("選択の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([&app] {
        NS::Scene scene;
        EditorController editor(scene);
        const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
        ASSERT_TRUE(item.has_value());
        editor.PlaceItem(*item);
        ASSERT_NE(editor.SelectedActorId(), NS::k_NoActorId);
        NS::OS::Keyboard& keyboard = app.Input().Keyboard();
        keyboard.ClearState();
        editor.Tick();

        keyboard.OnKeyDown(NS::OS::Key::Escape);
        editor.Tick();
        NS::OS::Input::Get().Update();
        keyboard.OnKeyUp(NS::OS::Key::Escape);
        editor.Tick();
        EXPECT_EQ(editor.SelectedActorId(), NS::k_NoActorId);
        EXPECT_TRUE(editor.SelectedActorIds().empty());
    }));
    EXPECT_EQ(app.Run(), 0);
}

// プレイ中はシーンに置いたアクターを消さず、ギズモの姿勢の確定でもシーンを未保存にしない
TEST(EditorSelection, PlayDoesNotEditTheLevel)
{
    NS::Application app(HiddenAppDesc("プレイ中の編集の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        GameScene scene;
        EditorController editor(scene);
        const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
        ASSERT_TRUE(item.has_value());
        editor.PlaceItem(*item);
        const NS::uint32 id = editor.SelectedActorId();
        const NS::uint64 versionBefore = editor.Editor().EditVersion();

        editor.EnterPlay();
        editor.DeleteSelectedActor();
        EXPECT_NE(scene.Actors().FindByActorId(id), nullptr);
        editor.BeginTransformEdit();
        WritePoseField(editor, scene.Actors().FindByActorId(id), NS::k_PositionFieldName, NS::Vector3{5.0f, 0.0f, 0.0f});
        editor.CommitTransformEdit();
        EXPECT_EQ(editor.Editor().EditVersion(), versionBefore);
        editor.EnterEdit();
    }));
    EXPECT_EQ(app.Run(), 0);
}

// プレイ中に動かした位置・回転・スケールは、やり直しで戻る先の凍結にも届く
TEST(EditorSelection, PlayTransformEditReachesTheBaseline)
{
    NS::Application app(HiddenAppDesc("プレイ中の変形の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        GameScene scene;
        EditorController editor(scene);
        const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
        ASSERT_TRUE(item.has_value());
        editor.PlaceItem(*item);
        const NS::uint32 id = editor.SelectedActorId();

        editor.EnterPlay();
        const NS::Quaternion rotation = NS::Quaternion::CreateFromYawPitchRoll(0.5f, 0.0f, 0.0f);
        NS::SceneActor& actor = *scene.Actors().FindByActorId(id);
        WritePoseField(editor, &actor, NS::k_PositionFieldName, NS::Vector3{5.0f, 1.0f, 2.0f});
        WritePoseField(editor, &actor, NS::k_RotationFieldName, rotation);
        WritePoseField(editor, &actor, NS::k_ScaleFieldName, NS::Vector3{2.0f, 2.0f, 2.0f});

        const nlohmann::json& baseline = editor.PlayBaseline();
        const std::size_t index = NS::FindActorIndexById(baseline, id);
        ASSERT_NE(index, NS::k_NoActorIndex);
        const nlohmann::json& object = NS::SceneJsonActors(baseline)[index];
        EXPECT_FLOAT_EQ(NS::Ed::ActorJsonPosition(object).x, 5.0f);
        EXPECT_FLOAT_EQ(NS::Ed::ActorJsonRotation(object).y, rotation.y);
        EXPECT_FLOAT_EQ(NS::Ed::ActorJsonScale(object).x, 2.0f);
        editor.EnterEdit();
    }));
    EXPECT_EQ(app.Run(), 0);
}

// プレイを始めた時のシーンの JSON は、プレイに入る前に動かしたアクターの位置を持つ
TEST(EditorSelection, PlayBaselineHoldsThePositionBeforeEnterPlay)
{
    NS::Application app(HiddenAppDesc("プレイ開始の JSON の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        GameScene scene;
        EditorController editor(scene);
        const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
        ASSERT_TRUE(item.has_value());
        editor.PlaceItem(*item);
        const NS::uint32 id = editor.SelectedActorId();
        NS::SceneActor* prop = scene.Actors().FindByActorId(id);
        ASSERT_NE(prop, nullptr);
        editor.BeginTransformEdit();
        prop->Transform().SetPosition(NS::Vector3{3.0f, 0.0f, 7.0f});
        editor.CommitTransformEdit();

        editor.EnterPlay();
        const nlohmann::json& baseline = editor.PlayBaseline();
        const std::size_t index = NS::FindActorIndexById(baseline, id);
        ASSERT_NE(index, NS::k_NoActorIndex);
        const nlohmann::json& object = NS::SceneJsonActors(baseline)[index];
        EXPECT_FLOAT_EQ(NS::Ed::ActorJsonPosition(object).x, 3.0f);
        EXPECT_FLOAT_EQ(NS::Ed::ActorJsonPosition(object).z, 7.0f);
        editor.EnterEdit();
    }));
    EXPECT_EQ(app.Run(), 0);
}

// ギズモで変えた姿勢の項目だけが上書きの一覧に載り、保存したシーンに書かれる
TEST(EditorSelection, GizmoPoseEditBecomesASceneOverride)
{
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "GoalActor", 1);
    NS::Scene scene;
    scene.ResetFromJson(doc);
    EditorController editor(scene);
    editor.SelectActorById(1);
    NS::SceneActor* prop = scene.Actors().FindByActorId(1);
    ASSERT_NE(prop, nullptr);
    ASSERT_FALSE(prop->IsSceneOverride("Transform", NS::k_ScaleFieldName));

    // ギズモは掴んでいる間に実体の姿勢を直に書き、離した時に CommitTransformEdit で閉じる
    editor.BeginTransformEdit();
    prop->Transform().SetScale(NS::Vector3{2.0f, 2.0f, 2.0f});
    editor.CommitTransformEdit();
    EXPECT_TRUE(prop->IsSceneOverride("Transform", NS::k_ScaleFieldName));
    EXPECT_FALSE(prop->IsSceneOverride("Transform", NS::k_RotationFieldName));
    const nlohmann::json saved = scene.ToJson();
    const nlohmann::json& entry = NS::SceneJsonActors(saved)[NS::FindActorIndexById(saved, 1)];
    const nlohmann::json* transform = NS::SubObjFields(entry, "Transform");
    ASSERT_NE(transform, nullptr);
    EXPECT_FLOAT_EQ(NS::Ed::ActorJsonScale(entry).x, 2.0f);
    EXPECT_FALSE(NS::HasField(*transform, NS::k_RotationFieldName));
}

// プレイ中にインスペクタで変えたフィールドは、編集へ戻る時に残り、未保存のフラグが立つ
TEST(EditorSelection, PlayFieldEditIsKeptWhenReturningToEdit)
{
    NS::Application app(HiddenAppDesc("プレイ中の欄の記録の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        // 置く操作は未保存にするので、読み込んだだけの未保存でないシーンから始める
        nlohmann::json doc = NS::MakeSceneJson();
        AddActorJson(doc, "GoalActor", 1);
        GameScene scene;
        scene.ResetFromJson(doc);
        EditorController editor(scene);
        const NS::uint32 id = 1;
        ASSERT_NE(scene.Actors().FindByActorId(id), nullptr);
        ASSERT_FALSE(editor.Editor().HasUnsavedChanges());

        const auto colorOf = [&scene, id]() {
            const NS::SceneActor* actor = scene.Actors().FindByActorId(id);
            return NS::SerializeSubObjFields(actor->ModelSubObj())["基本色"];
        };
        const nlohmann::json colorBefore = colorOf();
        const NS::Vector3 positionBefore = scene.Actors().FindByActorId(id)->Transform().Position();
        NS::Ed::ActionTimelinePanel timeline;

        editor.EnterPlay();
        EXPECT_FALSE(NS::Ed::HasUnsavedWork(editor, timeline));
        editor.EnterEdit();
        EXPECT_FALSE(editor.Editor().HasUnsavedChanges());

        editor.EnterPlay();
        scene.Actors().FindByActorId(id)->Transform().SetPosition(NS::Vector3{7.0f, 3.0f, 1.0f});
        EXPECT_FALSE(NS::Ed::HasUnsavedWork(editor, timeline));
        editor.EnterEdit();
        EXPECT_FALSE(editor.Editor().HasUnsavedChanges());
        EXPECT_EQ(scene.Actors().FindByActorId(id)->Transform().Position(), positionBefore);

        editor.EnterPlay();
        NS::SceneActor* actor = scene.Actors().FindByActorId(id);
        ASSERT_NE(actor, nullptr);
        actor->ModelSubObj()->SetColorOverride(NS::Color{0.2f, 0.4f, 0.6f, 1.0f});
        const NS::SubObjInfo* modelRow = nullptr;
        NS::ForEachReflectedSubObj(actor, [&](const NS::SubObjInfo& row, const NS::Object* part) {
            if (part == actor->ModelSubObj())
            {
                modelRow = &row;
            }
        });
        ASSERT_NE(modelRow, nullptr);
        editor.NoteFieldEdit(actor, *modelRow, "基本色");
        EXPECT_TRUE(NS::Ed::HasUnsavedWork(editor, timeline));
        EXPECT_FALSE(NS::Ed::SaveAllForQuit(editor, timeline));
        const nlohmann::json colorEdited = colorOf();
        ASSERT_NE(colorEdited, colorBefore);
        editor.EnterEdit();

        EXPECT_EQ(colorOf(), colorEdited);
        EXPECT_TRUE(editor.Editor().HasUnsavedChanges());
    }));
    EXPECT_EQ(app.Run(), 0);
}

// プレイ中にフィールドを変えてから手で元の値へ戻しても、編集モードと同じく未保存のまま残る
TEST(EditorSelection, PlayFieldEditRevertedByHandStaysUnsaved)
{
    NS::Application app(HiddenAppDesc("プレイ中に戻した欄の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        nlohmann::json doc = NS::MakeSceneJson();
        AddActorJson(doc, "GoalActor", 1);
        NS::ActorJsonSubObjs(NS::SceneJsonActors(doc)[0])["Model"]["基本色"] = {0.9f, 0.1f, 0.1f, 1.0f};
        GameScene scene;
        scene.ResetFromJson(doc);
        EditorController editor(scene);
        ASSERT_FALSE(editor.Editor().HasUnsavedChanges());

        editor.EnterPlay();
        NS::SceneActor* actor = scene.Actors().FindByActorId(1);
        ASSERT_NE(actor, nullptr);
        const NS::SubObjInfo* modelRow = nullptr;
        NS::ForEachReflectedSubObj(actor, [&](const NS::SubObjInfo& row, const NS::Object* part) {
            if (part == actor->ModelSubObj())
            {
                modelRow = &row;
            }
        });
        ASSERT_NE(modelRow, nullptr);
        ASSERT_TRUE(actor->IsSceneOverride(modelRow->key, "基本色"));
        const std::optional<NS::Color> original = actor->ModelSubObj()->ColorOverride();
        actor->ModelSubObj()->SetColorOverride(NS::Color{0.2f, 0.4f, 0.6f, 1.0f});
        editor.NoteFieldEdit(actor, *modelRow, "基本色");
        actor->ModelSubObj()->SetColorOverride(original);
        editor.NoteFieldEdit(actor, *modelRow, "基本色");
        editor.EnterEdit();

        EXPECT_TRUE(editor.Editor().HasUnsavedChanges());
    }));
    EXPECT_EQ(app.Run(), 0);
}

// ドラッグでマテリアルを付けても色の上書きは変えない
TEST(EditorSelection, ApplyingAMaterialKeepsTheColorOverride)
{
    NS::Application app(HiddenAppDesc("マテリアルと色の上書きの試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([&app] {
        NS::Scene scene;
        scene.SetSimulationEnabled(false);
        EditorController editor(scene);
        const std::string stone = "Assets/Materials/stone.mat";
        const std::string stonePath = NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), stone);
        const NS::Vector3 stoneColor = app.Assets().LoadMaterial(stone)->BaseColor().ToVector3();
        ASSERT_EQ(stoneColor, (NS::Vector3{0.6f, 0.6f, 0.65f}));

        editor.PlaceItem(*NS::Ed::FindPlacementItem(NS::Ed::k_PartsCubeLabel));
        NS::Model* overridden = editor.SelectedActor()->ModelSubObj();
        overridden->SetColorOverride(NS::Color{0.1f, 0.2f, 0.3f});
        ASSERT_TRUE(editor.ApplyMaterialToSelected(stonePath));
        ASSERT_TRUE(overridden->ColorOverride().has_value());
        EXPECT_EQ(overridden->ColorOverride()->ToVector3(), (NS::Vector3{0.1f, 0.2f, 0.3f}));
        EXPECT_EQ(overridden->DrawColor().ToVector3(), (NS::Vector3{0.1f, 0.2f, 0.3f}));

        editor.PlaceItem(*NS::Ed::FindPlacementItem(NS::Ed::k_PartsCubeLabel));
        NS::Model* empty = editor.SelectedActor()->ModelSubObj();
        empty->SetColorOverride(std::nullopt);
        ASSERT_TRUE(editor.ApplyMaterialToSelected(stonePath));
        EXPECT_FALSE(empty->ColorOverride().has_value());
        EXPECT_EQ(empty->DrawColor().ToVector3(), stoneColor);
    }));
    EXPECT_EQ(app.Run(), 0);
}

// マテリアルを付けると未保存になり、書き出して読み直しても付けたマテリアルのまま
TEST(EditorSelection, AppliedMaterialIsSavedAndMarksTheSceneUnsaved)
{
    NS::Application app(HiddenAppDesc("マテリアルの保存の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        NS::Scene source;
        source.SetSimulationEnabled(false);
        NS::uint32 id = NS::k_NoActorId;
        {
            EditorController placing(source);
            placing.PlaceItem(*NS::Ed::FindPlacementItem(NS::Ed::k_PartsCubeLabel));
            id = placing.SelectedActorId();
        }
        ASSERT_NE(id, NS::k_NoActorId);
        NS::Scene scene;
        scene.SetSimulationEnabled(false);
        scene.ResetFromJson(source.ToJson());
        EditorController editor(scene);
        editor.SelectActorById(id);
        ASSERT_FALSE(editor.Editor().HasUnsavedChanges());

        const std::string stone = "Assets/Materials/stone.mat";
        const std::string stonePath = NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), stone);
        ASSERT_TRUE(editor.ApplyMaterialToSelected(stonePath));
        EXPECT_TRUE(editor.Editor().HasUnsavedChanges());

        NS::Scene reloaded;
        reloaded.SetSimulationEnabled(false);
        reloaded.ResetFromJson(scene.ToJson());
        const NS::SceneActor* loaded = reloaded.Actors().FindByActorId(id);
        ASSERT_NE(loaded, nullptr);
        ASSERT_NE(loaded->ModelSubObj(), nullptr);
        EXPECT_EQ(loaded->ModelSubObj()->MaterialRef(), stone);

        const NS::uint64 versionBefore = editor.Editor().EditVersion();
        ASSERT_TRUE(editor.ApplyMaterialToSelected(stonePath));
        EXPECT_EQ(editor.Editor().EditVersion(), versionBefore);
    }));
    EXPECT_EQ(app.Run(), 0);
}

// 追従カメラの位置は自機と角度と距離で決まるので、ギズモで動かしても角度と距離は変わらず、位置は元へ戻る
TEST(EditorSelection, DraggingTheFollowCameraKeepsItsAngleAndDistance)
{
    NS::Application app(HiddenAppDesc("追従カメラの引きの試し", {320, 200}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([&app] {
        NS::Scene scene;
        EditorController editor(scene);
        editor.Setup({});
        const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("FollowCameraActor");
        ASSERT_TRUE(item.has_value());
        editor.PlaceItem(*item);
        const NS::Ed::ViewRect view{.x = 0, .y = 0, .width = 320, .height = 200};
        editor.SetGameView(view.x, view.y, view.width, view.height, true);
        NS::OS::Mouse& mouse = app.Input().Mouse();
        const int startX = mouse.GetX();
        const int startY = mouse.GetY();
        app.Input().Keyboard().ClearState();
        mouse.ClearState();
        editor.Tick();
        editor.FocusSelectedInView();
        editor.Tick();

        const NS::SceneActor* camera = editor.SelectedActor();
        ASSERT_NE(camera, nullptr);
        const std::optional<NS::Vector2> handle =
            FindMoveHandle(camera, scene.GetCameraManager()->ViewProjection(), view);
        ASSERT_TRUE(handle.has_value());

        FollowCameraActor* follow = AsFollowCamera(editor.SelectedActor());
        ASSERT_NE(follow, nullptr);
        const NS::Vector3 before = camera->Transform().Position();
        const float yaw = follow->Vcam().InitialYaw();
        const float pitch = follow->Vcam().InitialPitch();
        const float distance = follow->Vcam().Distance();
        DragHandle(editor, mouse, *handle);
        EXPECT_FLOAT_EQ(follow->Vcam().InitialYaw(), yaw);
        EXPECT_FLOAT_EQ(follow->Vcam().InitialPitch(), pitch);
        EXPECT_FLOAT_EQ(follow->Vcam().Distance(), distance);
        editor.Tick();
        EXPECT_EQ(editor.SelectedActor()->Transform().Position(), before);

        mouse.OnMove(startX, startY);
        mouse.ClearState();
        mouse.Update();
    }));
    EXPECT_EQ(app.Run(), 0);
}

TEST(EditorSelection, DraggingMultipleSelectedActorsMovesEachOnce)
{
    NS::Application app(HiddenAppDesc("複数選択の移動の試し", {320, 200}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([&app] {
        NS::Scene scene;
        EditorController editor(scene);
        editor.Setup({});
        const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
        ASSERT_TRUE(item.has_value());
        editor.PlaceItem(*item);
        const NS::uint32 otherId = editor.SelectedActorId();
        editor.PlaceItem(*item);
        const NS::uint32 actorId = editor.SelectedActorId();
        editor.SelectActors({otherId, actorId}, actorId);
        const NS::Ed::ViewRect view{.x = 0, .y = 0, .width = 320, .height = 200};
        editor.SetGameView(view.x, view.y, view.width, view.height, true);
        NS::OS::Mouse& mouse = app.Input().Mouse();
        const int startX = mouse.GetX();
        const int startY = mouse.GetY();
        app.Input().Keyboard().ClearState();
        mouse.ClearState();
        editor.Tick();
        editor.FocusSelectedInView();
        editor.Tick();

        const auto worldPosition = [&scene](NS::uint32 id) {
            return scene.Actors().FindByActorId(id)->Transform().WorldMatrix().Translation();
        };
        const NS::SceneActor* actor = scene.Actors().FindByActorId(actorId);
        ASSERT_NE(actor, nullptr);
        const std::optional<NS::Vector2> handle =
            FindMoveHandle(actor, scene.GetCameraManager()->ViewProjection(), view);
        ASSERT_TRUE(handle.has_value());

        const NS::Vector3 otherBefore = worldPosition(otherId);
        const NS::Vector3 actorBefore = worldPosition(actorId);
        DragHandle(editor, mouse, *handle);
        EXPECT_NE(worldPosition(actorId), actorBefore);
        EXPECT_NE(worldPosition(otherId), otherBefore);
        EXPECT_LT(((worldPosition(otherId) - otherBefore) - (worldPosition(actorId) - actorBefore)).Length(), 0.001f);

        mouse.OnMove(startX, startY);
        mouse.ClearState();
        mouse.Update();
    }));
    EXPECT_EQ(app.Run(), 0);
}

TEST(EditorSelection, GizmoMovesAnIndependentOffsetActor)
{
    NS::Application app(HiddenAppDesc("独立した個体のギズモの試し", {320, 200}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([&app] {
        NS::Scene scene;
        EditorController editor(scene);
        editor.Setup({});
        const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
        ASSERT_TRUE(item.has_value());
        editor.PlaceItem(*item);
        const NS::uint32 actorId = editor.SelectedActorId();
        const NS::Vector3 placed = scene.Actors().FindByActorId(actorId)->Transform().Position();
        WritePoseField(editor,
                       scene.Actors().FindByActorId(actorId),
                       NS::k_PositionFieldName,
                       NS::Vector3{placed + NS::Vector3{3.0f, 0.0f, 0.0f}});
        const NS::Ed::ViewRect view{.x = 0, .y = 0, .width = 320, .height = 200};
        editor.SetGameView(view.x, view.y, view.width, view.height, true);
        NS::OS::Mouse& mouse = app.Input().Mouse();
        const int startX = mouse.GetX();
        const int startY = mouse.GetY();
        app.Input().Keyboard().ClearState();
        mouse.ClearState();
        editor.Tick();
        editor.FocusSelectedInView();
        editor.Tick();

        const NS::SceneActor* actor = scene.Actors().FindByActorId(actorId);
        ASSERT_NE(actor, nullptr);
        ASSERT_EQ(actor->Transform().Position(), actor->Transform().WorldMatrix().Translation());
        const std::optional<NS::Vector2> handle =
            FindMoveHandle(actor, scene.GetCameraManager()->ViewProjection(), view);
        ASSERT_TRUE(handle.has_value());

        const NS::Vector3 before = actor->Transform().WorldMatrix().Translation();
        DragHandle(editor, mouse, *handle);
        const NS::Vector3 after = scene.Actors().FindByActorId(actorId)->Transform().WorldMatrix().Translation();
        EXPECT_NE(after, before);

        mouse.OnMove(startX, startY);
        mouse.ClearState();
        mouse.Update();
    }));
    EXPECT_EQ(app.Run(), 0);
}

// 名前を打つ途中で選択を変えても、打った名前は打ち始めた物へ入る
TEST(EditorSelection, RenameGoesToTheActorBeingTyped)
{
    ImGuiContext* gui = CreateHeadlessImGui(ImVec2{800.0f, 600.0f});
    ImGuiIO& io = ImGui::GetIO();

    NS::Scene scene;
    EditorController editor(scene);
    const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
    ASSERT_TRUE(item.has_value());
    editor.PlaceItem(*item);
    const NS::uint32 first = editor.SelectedActorId();
    editor.PlaceItem(*item);
    const NS::uint32 second = editor.SelectedActorId();
    ASSERT_NE(first, second);
    const std::string secondName = NS::Ed::ActorDisplayName(scene.Actors().FindByActorId(second));
    editor.SelectActorById(first);

    NS::Ed::InspectorPanel inspector;
    const auto frame = [&] {
        ImGui::NewFrame();
        inspector.Render(editor);
        ImGui::EndFrame();
    };
    frame();
    ImGuiWindow* window = ImGui::FindWindowByName(NS::Ed::k_PanelInspector);
    ASSERT_NE(window, nullptr);
    ImGui::ActivateItemByID(window->GetID("##actorName"));
    frame();
    frame();
    io.AddInputCharactersUTF8("Typed");
    frame();

    editor.SelectActorById(second);
    ImGui::NewFrame();
    ImGui::ClearActiveID();
    inspector.Render(editor);
    ImGui::EndFrame();

    EXPECT_NE(std::string{NS::Ed::ActorDisplayName(scene.Actors().FindByActorId(first))}.find("Typed"),
              std::string::npos);
    EXPECT_EQ(NS::Ed::ActorDisplayName(scene.Actors().FindByActorId(second)), secondName);
    ImGui::DestroyContext(gui);
}

namespace
{
    void RenderInspectorFrame(NS::Ed::InspectorPanel& inspector, EditorController& editor)
    {
        ImGui::NewFrame();
        inspector.Render(editor);
        ImGui::EndFrame();
    }

    std::string ReadInspectorNameField(NS::Ed::InspectorPanel& inspector, EditorController& editor)
    {
        ImGuiWindow* window = ImGui::FindWindowByName(NS::Ed::k_PanelInspector);
        if (window == nullptr)
        {
            return {};
        }
        const ImGuiID nameId = window->GetID("##actorName");
        ImGui::ActivateItemByID(nameId);
        RenderInspectorFrame(inspector, editor);
        RenderInspectorFrame(inspector, editor);
        std::string text;
        if (ImGuiInputTextState* state = ImGui::GetInputTextState(nameId))
        {
            text = state->TextToRevertTo.Data;
        }
        ImGui::NewFrame();
        ImGui::ClearActiveID();
        inspector.Render(editor);
        ImGui::EndFrame();
        return text;
    }
}

// 一覧の経路で改名すると、インスペクタの名前入力欄は実体の今の名前を出す
TEST(EditorSelection, InspectorNameFieldFollowsRename)
{
    ImGuiContext* gui = CreateHeadlessImGui(ImVec2{800.0f, 600.0f});

    NS::Scene scene;
    EditorController editor(scene);
    const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
    ASSERT_TRUE(item.has_value());
    editor.PlaceItem(*item);
    const NS::uint32 id = editor.SelectedActorId();
    const std::string before = NS::Ed::ActorDisplayName(scene.Actors().FindByActorId(id));

    NS::Ed::InspectorPanel inspector;
    RenderInspectorFrame(inspector, editor);
    ASSERT_EQ(ReadInspectorNameField(inspector, editor), before);

    editor.RenameActor(id, "Renamed");
    RenderInspectorFrame(inspector, editor);
    EXPECT_EQ(ReadInspectorNameField(inspector, editor), "Renamed");
    ImGui::DestroyContext(gui);
}

// 参照先の候補は置いた物の並びのまま、その並びの番号で並ぶ
TEST(EditorSelection, ReferenceOptionsFollowThePlacedActors)
{
    NS::Scene scene;
    (void)SpawnFromActorFile<GoalActor>(scene, "GoalActor", "a");
    (void)SpawnFromActorFile<GoalActor>(scene, "GoalActor", "b");
    (void)SpawnFromActorFile<GoalActor>(scene, "GoalActor", "c");

    const std::vector<NS::SceneActor*> placed = NS::Ed::PlacedActors(scene.Actors());
    ASSERT_EQ(placed.size(), 3u);
    const std::vector<NS::Ed::ActorRefOption> options = NS::Ed::MakeActorRefOptions(scene.Actors());
    ASSERT_EQ(options.size(), placed.size());
    for (std::size_t i = 0; i < placed.size(); ++i)
    {
        EXPECT_EQ(options[i].id, placed[i]->Id());
        EXPECT_EQ(options[i].label.rfind("[" + std::to_string(i) + "] ", 0), 0u) << options[i].label;
    }
}

TEST(EditorSelection, InspectorAxisInputsWriteOnlyThatAxis)
{
    ImGuiContext* gui = CreateHeadlessImGui(ImVec2{800.0f, 700.0f}, HeadlessImGuiInput::Instant);
    ImGuiIO& io = ImGui::GetIO();

    NS::Scene scene;
    EditorController editor(scene);
    editor.PlaceItem(*NS::Ed::FindPlacementItem("GoalActor"));
    const NS::uint32 id = editor.SelectedActorId();
    const NS::Vector3 beforePosition = editor.SelectedActor()->Transform().Position();
    const NS::Vector3 beforeScale = editor.SelectedActor()->Transform().Scale();
    NS::Ed::InspectorPanel inspector;
    const auto frame = [&] {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2{0.0f, 0.0f});
        ImGui::SetNextWindowSize(ImVec2{472.0f, 650.0f});
        inspector.Render(editor);
        ImGui::EndFrame();
    };
    frame();
    frame();
    const NS::uint64 versionBefore = editor.Editor().EditVersion();
    // 姿勢はサブオブジェクトの一覧の Transform の行で描く
    const char* rows[] = {NS::k_PositionFieldName, NS::k_RotationFieldName, NS::k_ScaleFieldName};
    const char* values[] = {"12.5", "30", "2.5"};
    const NS::ReflectionInfo* transformInfo = NS::Transform::StaticReflection();
    for (int row = 0; row < 3; ++row)
    {
        int fieldIndex = -1;
        for (std::size_t i = 0; i < transformInfo->fieldCount; ++i)
        {
            if (std::string_view{rows[row]} == transformInfo->fields[i].name)
            {
                fieldIndex = static_cast<int>(i);
            }
        }
        ImGuiWindow* window = ImGui::FindWindowByName(NS::Ed::k_PanelInspector);
        ImGuiID inputId = ImHashStr("Transform", 0, window->ID);
        inputId = ImHashStr("##fields", 0, inputId);
        inputId = ImHashData(&fieldIndex, sizeof(fieldIndex), inputId);
        inputId = ImHashStr("Y", 0, inputId);
        inputId = ImHashStr("##value", 0, inputId);
        ImGui::ActivateItemByID(inputId);
        GImGui->NavNextActivateFlags = ImGuiActivateFlags_PreferInput;
        frame();
        EXPECT_EQ(GImGui->ActiveId, inputId);
        io.AddInputCharactersUTF8(values[row]);
        frame();
        io.AddKeyEvent(ImGuiKey_Enter, true);
        frame();
        io.AddKeyEvent(ImGuiKey_Enter, false);
        frame();
    }
    const NS::Transform& edited = scene.Actors().FindByActorId(id)->Transform();
    EXPECT_GT(editor.Editor().EditVersion(), versionBefore);
    EXPECT_FLOAT_EQ(edited.Position().x, beforePosition.x);
    EXPECT_FLOAT_EQ(edited.Position().y, 12.5f);
    EXPECT_FLOAT_EQ(edited.Position().z, beforePosition.z);
    EXPECT_NEAR(NS::QuaternionToEulerDegrees(edited.Rotation()).y, 30.0f, 0.001f);
    EXPECT_FLOAT_EQ(edited.Scale().x, beforeScale.x);
    EXPECT_FLOAT_EQ(edited.Scale().y, 2.5f);
    EXPECT_FLOAT_EQ(edited.Scale().z, beforeScale.z);
    ImGui::DestroyContext(gui);
}

TEST(EditorSelection, AssetAndActorSelectionsExcludeEachOther)
{
    NS::Scene scene;
    EditorController editor(scene);
    const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
    ASSERT_TRUE(item.has_value());
    editor.PlaceItem(*item);
    const NS::uint32 placed = editor.SelectedActorId();
    ASSERT_NE(placed, NS::k_NoActorId);

    editor.SelectAsset(NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets/Materials/stone.mat"));
    EXPECT_EQ(editor.SelectedActorId(), NS::k_NoActorId);
    EXPECT_TRUE(editor.SelectedActorIds().empty());
    EXPECT_EQ(editor.SelectedAssetPath(), "Assets/Materials/stone.mat");
    EXPECT_NE(NS::Cast<NS::Material>(editor.SelectedAsset()), nullptr);

    editor.SelectActorById(placed);
    EXPECT_TRUE(editor.SelectedAssetPath().empty());
    EXPECT_EQ(editor.SelectedAsset(), nullptr);
}

// 素材の値を変えた後は、どの経路で素材の選択が外れても .mat に新しい値が書かれている
TEST(EditorSelection, ClearingTheAssetSelectionWritesTheEditedMaterial)
{
    NS::Application app(HiddenAppDesc("素材の選択を外す試し", {320, 200}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([&app] {
        // 選ぶ素材は ContentRoot の下に限られるので、Assets の下にテスト用のフォルダを作り、終わったら消す
        const std::string folder =
            "EditorAssetSelectTest" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        const std::string directory = NS::OS::FileSystem::Combine(
            NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets"), folder);
        ASSERT_TRUE(NS::OS::FileSystem::CreateDirectories(directory));
        const std::string stone =
            NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets/Materials/stone.mat");
        const std::optional<std::string> stoneText = NS::OS::FileSystem::ReadAllText(stone);
        ASSERT_TRUE(stoneText.has_value());

        NS::Scene scene;
        EditorController editor(scene);
        editor.Setup({});
        const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
        ASSERT_TRUE(item.has_value());
        editor.PlaceItem(*item);
        const NS::uint32 actorId = editor.SelectedActorId();
        ASSERT_NE(actorId, NS::k_NoActorId);
        const NS::Ed::ViewRect view{.x = 0, .y = 0, .width = 320, .height = 200};
        editor.SetGameView(view.x, view.y, view.width, view.height, true);
        NS::OS::Mouse& mouse = app.Input().Mouse();
        const int startX = mouse.GetX();
        const int startY = mouse.GetY();
        app.Input().Keyboard().ClearState();
        mouse.ClearState();
        editor.Tick();
        editor.FocusSelectedInView();
        editor.Tick();

        struct ClearPath
        {
            const char* name;
            std::function<void()> clear;
        };
        const std::vector<ClearPath> paths{
            {"アクターの選択", [&editor, actorId] { editor.SelectActorById(actorId); }},
            {"ギズモの選択",
             [&editor, &mouse, &view] {
                 // 選んだアクターは画面の中心に居るので、中心のクリックでギズモが拾う
                 mouse.OnMove(view.width / 2, view.height / 2);
                 mouse.OnButtonDown(NS::OS::MouseButton::Left);
                 editor.Tick();
                 NS::OS::Input::Get().Update();
                 mouse.OnButtonUp(NS::OS::MouseButton::Left);
                 editor.Tick();
                 NS::OS::Input::Get().Update();
                 EXPECT_NE(editor.SelectedActorId(), NS::k_NoActorId);
             }},
            {"置く", [&editor, item] { editor.PlaceItem(*item); }},
            {"シーン設定", [&editor] { editor.SelectSceneSettings(); }},
            {"別の素材", [&editor, &stone] { editor.SelectAsset(stone); }},
        };
        std::size_t index = 0;
        for (const ClearPath& path : paths)
        {
            ++index;
            const std::string fileName = "edit_" + std::to_string(index) + ".mat";
            const std::string file = NS::OS::FileSystem::Combine(directory, fileName);
            ASSERT_TRUE(NS::OS::FileSystem::WriteAllBytes(
                file, std::as_bytes(std::span<const char>{stoneText->data(), stoneText->size()})));
            editor.SelectAsset(file);
            ASSERT_EQ(editor.SelectedAssetPath(), "Assets/" + folder + "/" + fileName) << path.name;
            NS::Material* material = NS::Cast<NS::Material>(editor.SelectedAsset());
            ASSERT_NE(material, nullptr) << path.name;
            const NS::FieldDesc* blend = NS::FindField(material->GetReflection(), "混ぜ方");
            ASSERT_NE(blend, nullptr);
            const std::string additive = "Additive";
            ASSERT_EQ(blend->set(material, &additive), NS::FieldWriteResult::Written);
            editor.MarkAssetEdited();

            path.clear();

            EXPECT_NE(editor.SelectedAssetPath(), "Assets/" + folder + "/" + fileName) << path.name;
            const std::optional<std::string> text = NS::OS::FileSystem::ReadAllText(file);
            ASSERT_TRUE(text.has_value()) << path.name;
            NS::MaterialFileDesc written{};
            std::string error;
            ASSERT_TRUE(NS::ParseMaterialJson(*text, written, error)) << path.name << error;
            EXPECT_EQ(written.blend, NS::Gfx::BlendMode::Additive) << path.name;
        }

        std::error_code error;
        std::filesystem::remove_all(std::filesystem::path{NS::OS::StringUtils::WideFromUtf8(directory)}, error);
        mouse.OnMove(startX, startY);
        mouse.ClearState();
        mouse.Update();
    }));
    EXPECT_EQ(app.Run(), 0);
}

// 置く・筆で空いた升に置く・複製は、どれも作って未保存にする
TEST(EditorCreate, EveryCreatePathMarksTheSceneUnsavedAndPlayCreatesNothing)
{
    NS::Application app(HiddenAppDesc("作る道の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        GameScene scene;
        EditorController editor(scene);
        editor.Setup({});
        const std::optional<NS::Ed::PlacementItem> prop = NS::Ed::FindPlacementItem("GoalActor");
        const std::optional<NS::Ed::PlacementItem> camera = NS::Ed::FindPlacementItem("FollowCameraActor");
        ASSERT_TRUE(prop.has_value());
        ASSERT_TRUE(camera.has_value());

        std::size_t objectsBefore = scene.Actors().ActorCount();
        editor.PlaceItem(*prop);
        const NS::uint32 placed = editor.SelectedActorId();
        EXPECT_NE(scene.Actors().FindByActorId(placed), nullptr);
        EXPECT_EQ(scene.Actors().ActorCount(), objectsBefore + 1);
        EXPECT_TRUE(editor.Editor().HasUnsavedChanges());

        const NS::uint32 kept = placed;

        // 複製: コピーした物どうしの参照はコピーした先を指し、コピーした物を選ぶ
        editor.PlaceItem(*camera);
        const NS::uint32 follower = editor.SelectedActorId();
        FollowCameraActor* followActor = AsFollowCamera(scene.Actors().FindByActorId(follower));
        ASSERT_NE(followActor, nullptr);
        ASSERT_EQ(NS::ApplyJsonFields(&followActor->Vcam(), nlohmann::json{{"追従対象", {{"ref", kept}}}}), 0u);
        editor.SelectActors({kept, follower}, follower);
        objectsBefore = scene.Actors().ActorCount();
        editor.DuplicateSelectedActor();
        EXPECT_EQ(scene.Actors().ActorCount(), objectsBefore + 2);
        EXPECT_TRUE(editor.Editor().HasUnsavedChanges());
        const std::vector<NS::uint32> copies = editor.SelectedActorIds();
        ASSERT_EQ(copies.size(), 2u);
        EXPECT_NE(copies[0], kept);
        EXPECT_NE(copies[1], follower);
        const FollowCameraActor* followCopy = AsFollowCamera(scene.Actors().FindByActorId(copies[1]));
        ASSERT_NE(followCopy, nullptr);
        EXPECT_EQ(followCopy->Vcam().TargetRef().id, copies[0]);

        editor.SelectActors({kept}, kept);
        editor.EnterPlay();
        objectsBefore = scene.Actors().ActorCount();
        editor.PlaceItem(*prop);
        editor.DuplicateSelectedActor();
        EXPECT_EQ(scene.Actors().ActorCount(), objectsBefore);
        editor.EnterEdit();
    }));
    EXPECT_EQ(app.Run(), 0);
}

TEST(EditorSelection, PlayEditsNeitherTheSceneNorTheActorFiles)
{
    NS::Application app(HiddenAppDesc("プレイ中に断る試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        const ScopedActorFileDirectory actorFiles("EditorPlayEdit");
        const std::optional<std::string> partsText = NS::OS::FileSystem::ReadAllText(
            NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets/Actors/MapPartsActor.actor"));
        ASSERT_TRUE(partsText.has_value());
        WriteActorFile(actorFiles.Path(), "MapPartsActor", *partsText);
        NS::ActorFileLibrary::Get().Reload();
        const auto actorFileTexts = [&actorFiles] {
            std::vector<std::string> texts;
            for (const std::string& path : NS::OS::FileSystem::ListFiles(actorFiles.Path(), ".actor"))
            {
                texts.push_back(path + "\n" + NS::OS::FileSystem::ReadAllText(path).value_or(""));
            }
            return texts;
        };
        // 開くレベルは Assets の下に限られるので、テスト用のフォルダを作り、終わったら消す
        const std::string folder =
            "EditorPlayEditTest" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        const std::string directory = NS::OS::FileSystem::Combine(
            NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets"), folder);
        ASSERT_TRUE(NS::OS::FileSystem::CreateDirectories(directory));
        const std::string levelText = NS::MakeSceneJson().dump();
        ASSERT_TRUE(NS::OS::FileSystem::WriteAllBytes(
            NS::OS::FileSystem::Combine(directory, "other.scene"),
            std::as_bytes(std::span<const char>{levelText.data(), levelText.size()})));

        GameScene scene;
        EditorController editor(scene);
        editor.Setup({});
        const std::optional<NS::Ed::PlacementItem> cube =
            NS::Ed::FindPlacementItem(NS::Ed::k_PartsCubeLabel);
        ASSERT_TRUE(cube.has_value());
        editor.PlaceItem(*cube);
        const NS::uint32 followerId = editor.SelectedActorId();
        editor.PlaceItem(*cube);
        const NS::uint32 sourceId = editor.SelectedActorId();
        editor.SelectActorById(sourceId);

        editor.EnterPlay();
        ASSERT_NE(scene.Actors().FindByActorId(sourceId), nullptr);
        ASSERT_NE(scene.Actors().FindByActorId(followerId), nullptr);
        const std::string stone =
            NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets/Materials/stone.mat");

        struct EditPath
        {
            const char* name;
            std::function<void()> edit;
        };
        const std::vector<EditPath> paths{
            {"マテリアルを付ける", [&editor, &stone] { EXPECT_FALSE(editor.ApplyMaterialToSelected(stone)); }},
            {"置く", [&editor, &cube] { editor.PlaceItem(*cube); }},
            {"複製", [&editor] { editor.DuplicateSelectedActor(); }},
            {"消す", [&editor] { editor.DeleteSelectedActor(); }},
            {"改名", [&editor, sourceId] { editor.RenameActor(sourceId, "改名した"); }},
            {"空の設定", [&editor] { EXPECT_FALSE(editor.SetSkyboxPath("Assets/Skybox/none.png")); }},
            {"レベルを開く",
             [&editor, &folder] { EXPECT_FALSE(editor.Editor().OpenLevel(folder + "/other")); }},
        };
        for (const EditPath& path : paths)
        {
            const nlohmann::json sceneBefore = scene.ToJson();
            const std::vector<std::string> actorFilesBefore = actorFileTexts();

            path.edit();

            EXPECT_EQ(scene.ToJson(), sceneBefore) << path.name;
            EXPECT_EQ(actorFileTexts(), actorFilesBefore) << path.name;
        }
        editor.EnterEdit();

        std::error_code error;
        std::filesystem::remove_all(std::filesystem::path{NS::OS::StringUtils::WideFromUtf8(directory)}, error);
    }));
    EXPECT_EQ(app.Run(), 0);
}

// ギズモの道具のキーは、渡された止めるかの答えだけで止まる
TEST(EditorSelection, EditShortcutsFollowTheBlockedAnswer)
{
    NS::Application app(HiddenAppDesc("ショートカットを止める試し", {320, 200}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([&app] {
        const NS::Ed::ViewRect view{.x = 0, .y = 0, .width = 320, .height = 200};
        NS::OS::Keyboard& keyboard = app.Input().Keyboard();
        NS::OS::Mouse& mouse = app.Input().Mouse();
        const int startX = mouse.GetX();
        const int startY = mouse.GetY();
        keyboard.ClearState();
        mouse.ClearState();

        // ギズモの道具のキーは、答えを Tick で受けるギズモを直に回して見る
        NS::ActorList actors;
        NS::Ed::GizmoEditor gizmo;
        gizmo.SetInput(&app.Input());
        gizmo.SetActive(true);
        ASSERT_NE(gizmo.Tool(), NS::Ed::GizmoTool::Rotate);

        for (const bool blocked : {true, false})
        {
            const NS::Ed::GizmoTool toolBefore = gizmo.Tool();
            keyboard.OnKeyDown(NS::OS::Key::E);
            gizmo.Tick(NS::Matrix::Identity, view, true, blocked, actors);
            keyboard.ClearState();
            NS::Ed::GizmoTool expectedTool = NS::Ed::GizmoTool::Rotate;
            if (blocked)
            {
                expectedTool = toolBefore;
            }
            EXPECT_EQ(gizmo.Tool(), expectedTool) << "ギズモの道具 止める=" << blocked;
        }

        mouse.OnMove(startX, startY);
        mouse.ClearState();
        mouse.Update();
        keyboard.ClearState();
    }));
    EXPECT_EQ(app.Run(), 0);
}

namespace
{
    std::vector<NS::uint32> PlaceGoals(EditorController& editor, int count)
    {
        const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
        std::vector<NS::uint32> ids;
        EXPECT_TRUE(item.has_value()) << "置く物の一覧に GoalActor が無い";
        if (!item.has_value())
        {
            return ids;
        }
        for (int i = 0; i < count; ++i)
        {
            editor.PlaceItem(*item);
            ids.push_back(editor.SelectedActorId());
        }
        return ids;
    }

    void SetParent(NS::Scene& scene, NS::uint32 child, NS::uint32 parent)
    {
        NS::SceneActor* actor = scene.Actors().FindByActorId(child);
        ASSERT_NE(actor, nullptr);
        ASSERT_TRUE(actor->SetParent(scene.Actors().FindByActorId(parent)));
    }
}

// 親のフィールドはファイルに相手の名前で書かれ、読み直すと同じ相手の id を指す
TEST(EditorParent, ParentFieldSurvivesSaveAndLoadByName)
{
    NS::Application app(HiddenAppDesc("親の保存の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        NS::Scene scene;
        EditorController editor(scene);
        const std::vector<NS::uint32> ids = PlaceGoals(editor, 2);
        SetParent(scene, ids[1], ids[0]);
        const std::string parentName = scene.Actors().FindByActorId(ids[0])->Name();

        const std::string text = NS::SerializeSceneToJson(scene.ToJson());
        const nlohmann::json file = nlohmann::json::parse(text);
        const std::size_t childIndex = NS::FindActorIndexById(file, ids[1]);
        ASSERT_LT(childIndex, NS::SceneJsonActors(file).size());
        const nlohmann::json* transform = NS::SubObjFields(NS::SceneJsonActors(file)[childIndex], "Transform");
        ASSERT_NE(transform, nullptr);
        ASSERT_TRUE(transform->contains(NS::k_ParentFieldName)) << text;
        EXPECT_EQ(transform->at(NS::k_ParentFieldName).at("ref"), parentName);

        nlohmann::json loaded;
        ASSERT_TRUE(NS::DeserializeSceneFromJson(loaded, text));
        scene.ResetFromJson(loaded);
        const NS::SceneActor* child = scene.Actors().FindByActorId(ids[1]);
        ASSERT_NE(child, nullptr);
        EXPECT_EQ(child->Transform().Parent().id, ids[0]);
    }));
    EXPECT_EQ(app.Run(), 0);
}

TEST(EditorParent, EmptyParentIsNotWritten)
{
    nlohmann::json document;
    const std::optional<std::string> path = NS::BuildLevelPath("Scenes/stages/apricot_ruins");
    ASSERT_TRUE(path.has_value());
    ASSERT_TRUE(NS::LoadSceneFromJsonFile(document, *path));

    NS::Application app(HiddenAppDesc("空の親の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([&] {
        NS::Scene scene;
        scene.ResetFromJson(document);
        const std::string after = NS::SerializeSceneToJson(scene.ToJson());
        EXPECT_EQ(after.find(std::string{"\""} + NS::k_ParentFieldName + "\""), std::string::npos);
    }));
    EXPECT_EQ(app.Run(), 0);
}

TEST(EditorParent, RotationTranslationAndInterpolationReachGrandchildren)
{
    NS::Application app(HiddenAppDesc("親子の座標の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        NS::Scene scene;
        EditorController editor(scene);
        const std::vector<NS::uint32> ids = PlaceGoals(editor, 3);
        auto& root = scene.Actors().FindByActorId(ids[0])->Transform();
        auto& child = scene.Actors().FindByActorId(ids[1])->Transform();
        auto& grandchild = scene.Actors().FindByActorId(ids[2])->Transform();
        root.SetPosition(NS::Vector3::Zero);
        SetParent(scene, ids[1], ids[0]);
        SetParent(scene, ids[2], ids[1]);
        child.SetLocalPosition(NS::Vector3::UnitZ);
        child.SetLocalRotation(NS::Quaternion::Identity);
        grandchild.SetLocalPosition(NS::Vector3::UnitZ);
        scene.Actors().SnapshotActors();

        const NS::Quaternion turn = NS::Quaternion::CreateFromAxisAngle(NS::Vector3::UnitY, 1.570796327f);
        root.SetPosition({2.0f, 0.0f, 0.0f});
        root.SetRotation(turn);
        root.SetScale({2.0f, 1.0f, 3.0f});
        EXPECT_LT((child.Position() - NS::Vector3{3.0f, 0.0f, 0.0f}).Length(), 0.0001f);
        EXPECT_LT((grandchild.Position() - NS::Vector3{4.0f, 0.0f, 0.0f}).Length(), 0.0001f);
        EXPECT_LT((NS::Vector3::Transform(NS::Vector3::UnitZ, child.Rotation()) -
                   NS::Vector3::UnitX).Length(), 0.0001f);
        const NS::Vector3 halfway = grandchild.InterpolatedWorldMatrix(0.5f).Translation();
        EXPECT_LT((halfway - NS::Vector3{2.414214f, 0.0f, 1.414214f}).Length(), 0.0001f);
    }));
    EXPECT_EQ(app.Run(), 0);
}

TEST(EditorParent, CannotParentToSelfOrDescendant)
{
    NS::Application app(HiddenAppDesc("付け替えの可否の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        NS::Scene scene;
        EditorController editor(scene);
        const std::vector<NS::uint32> ids = PlaceGoals(editor, 3);
        SetParent(scene, ids[1], ids[0]);
        SetParent(scene, ids[2], ids[1]);

        NS::SceneActor* root = scene.Actors().FindByActorId(ids[0]);
        NS::SceneActor* child = scene.Actors().FindByActorId(ids[1]);
        NS::SceneActor* grandchild = scene.Actors().FindByActorId(ids[2]);
        EXPECT_FALSE(root->SetParent(root));
        EXPECT_FALSE(root->SetParent(grandchild));
        NS::Scene otherScene;
        EditorController otherEditor(otherScene);
        const std::vector<NS::uint32> otherIds = PlaceGoals(otherEditor, 1);
        EXPECT_FALSE(root->SetParent(otherScene.Actors().FindByActorId(otherIds[0])));
        EXPECT_TRUE(grandchild->SetParent(root));
        EXPECT_TRUE(child->SetParent(nullptr));
    }));
    EXPECT_EQ(app.Run(), 0);
}

TEST(EditorParent, OldSceneKeepsWorldPosesWhenLoadedThenSavesLocalPoses)
{
    NS::Application app(HiddenAppDesc("旧シーンの親子座標の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        NS::Scene scene;
        EditorController editor(scene);
        const std::vector<NS::uint32> ids = PlaceGoals(editor, 3);
        const NS::Vector3 worldPositions[] = {{10.0f, 1.0f, 0.0f}, {11.0f, 1.0f, 0.0f}, {11.0f, 2.0f, 0.0f}};
        for (std::size_t i = 0; i < ids.size(); ++i)
        {
            NS::SceneActor* actor = scene.Actors().FindByActorId(ids[i]);
            actor->Transform().SetPosition(worldPositions[i]);
            actor->AddSceneOverride("Transform", NS::k_PositionFieldName);
        }
        NS::SceneActor* root = scene.Actors().FindByActorId(ids[0]);
        root->Transform().SetRotation(NS::Quaternion::CreateFromAxisAngle(NS::Vector3::UnitY, 1.570796327f));
        root->AddSceneOverride("Transform", NS::k_RotationFieldName);
        nlohmann::json legacy = scene.ToJson();
        legacy["version"] = 10;
        for (std::size_t i = 1; i < ids.size(); ++i)
        {
            nlohmann::json& entry = NS::SceneJsonActors(legacy)[NS::FindActorIndexById(legacy, ids[i])];
            NS::ActorJsonSubObjs(entry)["Transform"][NS::k_ParentFieldName] =
                NS::MakeRefValue(NS::ActorRef{ids[i - 1]});
        }
        nlohmann::json loaded;
        ASSERT_TRUE(NS::DeserializeSceneFromJson(loaded, NS::SerializeSceneToJson(legacy)));
        scene.ResetFromJson(std::move(loaded));
        for (std::size_t i = 0; i < ids.size(); ++i)
        {
            EXPECT_LT((scene.Actors().FindByActorId(ids[i])->Transform().Position() - worldPositions[i]).Length(),
                      0.0001f);
        }
        const NS::Transform& child = scene.Actors().FindByActorId(ids[1])->Transform();
        EXPECT_LT((child.LocalPosition() - NS::Vector3::UnitZ).Length(), 0.0001f);
        const nlohmann::json current = scene.ToJson();
        EXPECT_EQ(current.at("version"), 11);
        ASSERT_TRUE(NS::DeserializeSceneFromJson(loaded, NS::SerializeSceneToJson(current)));
        scene.ResetFromJson(std::move(loaded));
        EXPECT_LT((scene.Actors().FindByActorId(ids[2])->Transform().Position() - worldPositions[2]).Length(),
                  0.0001f);
    }));
    EXPECT_EQ(app.Run(), 0);
}

TEST(EditorParent, DeletingParentKeepsChildInPlaceAndUndoRestoresLink)
{
    NS::Application app(HiddenAppDesc("親の削除と取り消しの試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        NS::Scene scene;
        EditorController editor(scene);
        const std::vector<NS::uint32> ids = PlaceGoals(editor, 2);
        NS::SceneActor* parent = scene.Actors().FindByActorId(ids[0]);
        NS::SceneActor* child = scene.Actors().FindByActorId(ids[1]);
        parent->Transform().SetPosition({5.0f, 6.0f, 7.0f});
        ASSERT_TRUE(child->SetParent(parent));
        child->Transform().SetLocalPosition(NS::Vector3::UnitZ);
        const NS::Vector3 world = child->Transform().Position();

        editor.SelectActorById(parent->Id());
        editor.DeleteSelectedActor();
        EXPECT_EQ(child->ParentActor(), nullptr);
        EXPECT_EQ(child->Transform().Position(), world);
        ASSERT_TRUE(editor.Editor().PerformUndo());
        EXPECT_EQ(child->ParentActor(), parent);
        EXPECT_EQ(child->Transform().Position(), world);

        parent->Destroy();
        scene.OnUpdate();
        EXPECT_EQ(child->ParentActor(), nullptr);
        EXPECT_EQ(child->Transform().Position(), world);
    }));
    EXPECT_EQ(app.Run(), 0);
}

namespace
{
    NS::Vector3 WorldPosition(NS::Scene& scene, NS::uint32 id)
    {
        return scene.Actors().FindByActorId(id)->Transform().WorldMatrix().Translation();
    }

    // 主対象 primary を選び直し、ギズモの移動の取っ手を 1 回ドラッグする
    void DragPrimary(NS::Application& app,
                     NS::Scene& scene,
                     EditorController& editor,
                     std::vector<NS::uint32> selection,
                     NS::uint32 primary)
    {
        editor.SelectActors(std::move(selection), primary);
        const NS::Ed::ViewRect view{.x = 0, .y = 0, .width = 320, .height = 200};
        editor.SetGameView(view.x, view.y, view.width, view.height, true);
        NS::OS::Mouse& mouse = app.Input().Mouse();
        const int startX = mouse.GetX();
        const int startY = mouse.GetY();
        app.Input().Keyboard().ClearState();
        mouse.ClearState();
        editor.Tick();
        editor.FocusSelectedInView();
        editor.Tick();
        const std::optional<NS::Vector2> handle = FindMoveHandle(
            scene.Actors().FindByActorId(primary), scene.GetCameraManager()->ViewProjection(), view);
        ASSERT_TRUE(handle.has_value());
        DragHandle(editor, mouse, *handle);
        mouse.OnMove(startX, startY);
        mouse.ClearState();
        mouse.Update();
    }
}

// 親を 1 体だけ選んでギズモで動かすと、子と孫が同じだけ動く
TEST(EditorParent, GizmoMovesDescendantsWithTheParent)
{
    NS::Application app(HiddenAppDesc("親のギズモの試し", {320, 200}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([&app] {
        NS::Scene scene;
        EditorController editor(scene);
        editor.Setup({});
        const std::vector<NS::uint32> ids = PlaceGoals(editor, 3);
        SetParent(scene, ids[1], ids[0]);
        SetParent(scene, ids[2], ids[1]);
        const NS::Vector3 parentBefore = WorldPosition(scene, ids[0]);
        const NS::Vector3 childBefore = WorldPosition(scene, ids[1]);
        const NS::Vector3 grandchildBefore = WorldPosition(scene, ids[2]);

        DragPrimary(app, scene, editor, {ids[0]}, ids[0]);
        const NS::Vector3 moved = WorldPosition(scene, ids[0]) - parentBefore;
        EXPECT_GT(moved.Length(), 0.001f);
        EXPECT_LT(((WorldPosition(scene, ids[1]) - childBefore) - moved).Length(), 0.001f);
        EXPECT_LT(((WorldPosition(scene, ids[2]) - grandchildBefore) - moved).Length(), 0.001f);
    }));
    EXPECT_EQ(app.Run(), 0);
}

// 親と子を両方選んで動かしても、子は 1 回分だけ動く
TEST(EditorParent, SelectingParentAndChildMovesTheChildOnce)
{
    NS::Application app(HiddenAppDesc("親と子を選んだギズモの試し", {320, 200}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([&app] {
        NS::Scene scene;
        EditorController editor(scene);
        editor.Setup({});
        const std::vector<NS::uint32> ids = PlaceGoals(editor, 2);
        SetParent(scene, ids[1], ids[0]);
        const NS::Vector3 parentBefore = WorldPosition(scene, ids[0]);
        const NS::Vector3 childBefore = WorldPosition(scene, ids[1]);

        DragPrimary(app, scene, editor, {ids[1], ids[0]}, ids[0]);
        const NS::Vector3 moved = WorldPosition(scene, ids[0]) - parentBefore;
        EXPECT_GT(moved.Length(), 0.001f);
        EXPECT_LT(((WorldPosition(scene, ids[1]) - childBefore) - moved).Length(), 0.001f);
    }));
    EXPECT_EQ(app.Run(), 0);
}

// 付け替えは世界座標を変えず、保存して読み直しても残る
TEST(EditorParent, ReparentKeepsWorldAndSurvivesSaving)
{
    NS::Application app(HiddenAppDesc("付け替えの試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        GameScene scene;
        EditorController editor(scene);
        const std::vector<NS::uint32> ids = PlaceGoals(editor, 3);
        const NS::Vector3 childBefore = WorldPosition(scene, ids[1]);

        EXPECT_TRUE(editor.ReparentActor(ids[1], ids[0]));
        EXPECT_EQ(scene.Actors().FindByActorId(ids[1])->Transform().Parent().id, ids[0]);
        EXPECT_LT((WorldPosition(scene, ids[1]) - childBefore).Length(), 0.001f);

        EXPECT_FALSE(editor.ReparentActor(ids[0], ids[1]));
        EXPECT_EQ(scene.Actors().FindByActorId(ids[0])->Transform().Parent().id, NS::k_NoActorId);

        nlohmann::json loaded;
        ASSERT_TRUE(NS::DeserializeSceneFromJson(loaded, NS::SerializeSceneToJson(scene.ToJson())));
        const std::size_t index = NS::FindActorIndexById(loaded, ids[1]);
        ASSERT_LT(index, NS::SceneJsonActors(loaded).size());
        const nlohmann::json* transform = NS::SubObjFields(NS::SceneJsonActors(loaded)[index], "Transform");
        ASSERT_NE(transform, nullptr);
        EXPECT_EQ(NS::FieldActorRef(*transform, NS::k_ParentFieldName).id, ids[0]);

        ASSERT_TRUE(editor.Editor().PerformUndo());
        EXPECT_EQ(scene.Actors().FindByActorId(ids[1])->ParentActor(), nullptr);
        EXPECT_LT((WorldPosition(scene, ids[1]) - childBefore).Length(), 0.001f);
        ASSERT_TRUE(editor.Editor().PerformRedo());
        EXPECT_EQ(scene.Actors().FindByActorId(ids[1])->Transform().Parent().id, ids[0]);

        editor.EnterPlay();
        EXPECT_FALSE(editor.ReparentActor(ids[2], ids[0]));
        EXPECT_EQ(scene.Actors().FindByActorId(ids[2])->Transform().Parent().id, NS::k_NoActorId);
        editor.EnterEdit();
    }));
    EXPECT_EQ(app.Run(), 0);
}

// インスペクターで親の位置を書くと、子が同じだけ動く
TEST(EditorParent, InspectorPoseEditMovesDescendants)
{
    NS::Application app(HiddenAppDesc("インスペクターの親の試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        NS::Scene scene;
        EditorController editor(scene);
        const std::vector<NS::uint32> ids = PlaceGoals(editor, 3);
        SetParent(scene, ids[1], ids[0]);
        editor.SelectActors({ids[2], ids[0]}, ids[0]);
        const NS::Vector3 parentBefore = WorldPosition(scene, ids[0]);
        const NS::Vector3 childBefore = WorldPosition(scene, ids[1]);
        const NS::Vector3 otherBefore = WorldPosition(scene, ids[2]);
        const NS::Vector3 offset{0.0f, 2.0f, 0.0f};

        editor.BeginSubObjEdit();
        NS::SceneActor* parent = scene.Actors().FindByActorId(ids[0]);
        WritePoseField(editor, parent, NS::k_PositionFieldName, NS::Vector3{parentBefore + offset});
        editor.FinishFieldWrite(parent, NS::FieldType::Vector3);
        editor.CommitSubObjEdit();

        EXPECT_LT((WorldPosition(scene, ids[1]) - (childBefore + offset)).Length(), 0.001f);
        EXPECT_LT((WorldPosition(scene, ids[2]) - otherBefore).Length(), 0.001f);
    }));
    EXPECT_EQ(app.Run(), 0);
}

// 1 回の編集の中で親を動かしてから元の位置へ戻すと、子も元の位置へ戻る
TEST(EditorParent, ParentBackAtStartPutsChildrenBack)
{
    NS::Application app(HiddenAppDesc("親を戻す試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([] {
        NS::Scene scene;
        EditorController editor(scene);
        const std::vector<NS::uint32> ids = PlaceGoals(editor, 2);
        SetParent(scene, ids[1], ids[0]);
        editor.SelectActorById(ids[0]);
        const NS::Vector3 parentBefore = scene.Actors().FindByActorId(ids[0])->Transform().Position();
        const NS::Vector3 childBefore = scene.Actors().FindByActorId(ids[1])->Transform().Position();

        editor.BeginSubObjEdit();
        NS::SceneActor* parent = scene.Actors().FindByActorId(ids[0]);
        WritePoseField(editor, parent, NS::k_PositionFieldName, NS::Vector3{parentBefore + NS::Vector3{9.0f, 0.0f, 0.0f}});
        editor.FinishFieldWrite(parent, NS::FieldType::Vector3);
        WritePoseField(editor, parent, NS::k_PositionFieldName, parentBefore);
        editor.FinishFieldWrite(parent, NS::FieldType::Vector3);
        editor.CommitSubObjEdit();

        EXPECT_EQ(scene.Actors().FindByActorId(ids[1])->Transform().Position(), childBefore);
    }));
    EXPECT_EQ(app.Run(), 0);
}

// 改名・ギズモで動かす・親の付け替えは、どれも読み込んだだけのシーンを未保存にする
TEST(EditorUnsaved, RenameGizmoAndReparentMarkTheSceneUnsaved)
{
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "GoalActor", 1);
    AddActorJson(doc, "GoalActor", 2);
    struct Edit
    {
        const char* name;
        std::function<void(EditorController&, NS::Scene&)> run;
    };
    const std::vector<Edit> edits{
        {"改名", [](EditorController& editor, NS::Scene&) { editor.RenameActor(1, "改名した"); }},
        {"ギズモ",
         [](EditorController& editor, NS::Scene& scene) {
             editor.SelectActorById(1);
             editor.BeginTransformEdit();
             scene.Actors().FindByActorId(1)->Transform().SetPosition(NS::Vector3{4.0f, 0.0f, 0.0f});
             editor.CommitTransformEdit();
         }},
        {"親の付け替え",
         [](EditorController& editor, NS::Scene&) { EXPECT_TRUE(editor.ReparentActor(2, 1)); }},
    };
    for (const Edit& edit : edits)
    {
        NS::Scene scene;
        scene.ResetFromJson(doc);
        EditorController editor(scene);
        ASSERT_FALSE(editor.Editor().HasUnsavedChanges()) << edit.name;
        edit.run(editor, scene);
        EXPECT_TRUE(editor.Editor().HasUnsavedChanges()) << edit.name;
    }
}
