#include "Editor/EditorMode.h"
#include "Editor/ActionTimelinePanel.h"
#include "Editor/QuitModal.h"
#include "Editor/AssetsPanel.h"
#include "Editor/PanelIds.h"
#include "Editor/LevelFilePaths.h"
#include "Editor/EditorController.h"
#include "Editor/PlacementCatalog.h"
#include "Editor/Undo/CompositeCommand.h"
#include "NSlib/App/Application.h"
#include "NSlib/Core/Windows/Keyboard.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneCamera.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/StringUtils.h"
#include "Tests/TestCheckLayer.h"
#include "Tests/TestHeadlessImGui.h"
#include "Tests/TestHiddenApp.h"
#include "Tests/TestProjectFile.h"

#include <gtest/gtest.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

using NS::Ed::EditorController;

namespace
{
    // レベルの名前は Assets の下に限られるので、Assets の下にテストごとのフォルダを作り、終わったら消す
    class LevelOpenTest : public testing::Test
    {
    protected:
        void SetUp() override
        {
            m_folder = "EditorLevelOpenTest" +
                       std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
            m_directory = NS::OS::FileSystem::Combine(
                NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets"), m_folder);
            ASSERT_TRUE(NS::OS::FileSystem::CreateDirectories(m_directory));
        }

        void TearDown() override
        {
            std::error_code error;
            std::filesystem::remove_all(std::filesystem::path{NS::OS::StringUtils::WideFromUtf8(m_directory)}, error);
        }

        std::string WriteLevel(std::string_view fileName, std::string_view contents)
        {
            const std::string path = NS::OS::FileSystem::Combine(m_directory, std::string{fileName} + ".scene");
            const std::span<const std::byte> bytes{reinterpret_cast<const std::byte*>(contents.data()),
                                                   contents.size()};
            EXPECT_TRUE(NS::OS::FileSystem::WriteAllBytes(path, bytes));
            return m_folder + "/" + std::string{fileName};
        }

        std::string m_folder;
        std::string m_directory;
    };

    int CountActorsOfClass(const nlohmann::json& scene, std::string_view className)
    {
        int count = 0;
        for (const nlohmann::json& object : NS::SceneJsonActors(scene))
        {
            if (NS::ActorFileLibrary::Get().ClassNameOf(NS::ActorJsonFile(object)) == className)
            {
                ++count;
            }
        }
        return count;
    }
}

TEST(EditorLevelOpen, StartLevelNameComesFromTheProjectFile)
{
    const TestProjectFile project{R"({"startScene": "other_scene"})"};
    EXPECT_EQ(NS::Ed::StartLevelName(), "Scenes/other_scene");
}

// 起動シーンの名前を読めない時に終了の保存をすると、元のファイルを潰さないよう退避の名前へ書く
TEST(EditorLevelOpen, QuitSaveGoesToTheRecoveryNameWhenTheStartSceneNameIsUnreadable)
{
    const TestProjectFile project{std::nullopt};
    NS::Ed::EditorMode editor;

    EXPECT_TRUE(NS::Ed::StartLevelName().empty());
    EXPECT_EQ(editor.QuitSaveLevelName(), "Scenes/recovered_level");
}

// 起動シーンの名前を読めなくても前回のシーンを開き、開けずに始めた時は後で名前を読めても起動シーンへ保存しない
TEST_F(LevelOpenTest, UnreadableStartSceneNameStillReopensTheSessionLevel)
{
    const std::string last = WriteLevel("last", NS::MakeSceneJson().dump());
    const std::string session = NS::OS::FileSystem::Combine(m_directory, "session.json");
    {
        NS::Ed::EditorMode editor;
        editor.SetLoadLevelFn([](nlohmann::json&&) {});
        editor.SetSessionPath(session);
        ASSERT_TRUE(editor.OpenLevel(last));
    }
    NS::Ed::EditorMode editor;
    editor.SetLoadLevelFn([](nlohmann::json&&) {});
    editor.SetSessionPath(session);
    EXPECT_TRUE(editor.OpenStartupLevel({}));
    EXPECT_EQ(editor.CurrentLevelName(), last);

    NS::Ed::EditorMode empty;
    EXPECT_FALSE(empty.OpenStartupLevel({}));
    EXPECT_EQ(empty.QuitSaveLevelName(), "Scenes/recovered_level");
}

// 名前の無いまま終了の保存をすると、起動シーンへ書き戻す
TEST(EditorLevelOpen, QuitSaveWithoutALevelNameTargetsTheStartScene)
{
    NS::Ed::EditorMode editor;

    EXPECT_EQ(editor.QuitSaveLevelName(), NS::Ed::StartLevelName());
}

TEST_F(LevelOpenTest, RestartReopensTheLastSuccessfullyOpenedSceneWithoutSavingEdits)
{
    const std::string first = WriteLevel("first", NS::MakeSceneJson().dump());
    const std::string last = WriteLevel("last", NS::MakeSceneJson().dump());
    const std::string session = NS::OS::FileSystem::Combine(m_directory, "session.json");
    {
        NS::Ed::EditorMode editor;
        editor.SetSessionPath(session);
        editor.SetLoadLevelFn([](nlohmann::json&&) {});
        ASSERT_TRUE(editor.OpenLevel(first));
        ASSERT_TRUE(editor.OpenLevel(last));
        editor.MarkEdited();
        ASSERT_TRUE(editor.HasUnsavedChanges());
    }
    NS::Ed::EditorMode restarted;
    restarted.SetSessionPath(session);
    restarted.SetLoadLevelFn([](nlohmann::json&&) {});
    ASSERT_TRUE(restarted.OpenStartupLevel(first));
    EXPECT_EQ(restarted.CurrentLevelName(), last);
    EXPECT_FALSE(restarted.HasUnsavedChanges());
    nlohmann::json document;
    ASSERT_TRUE(NS::LoadSceneFromJsonFile(document, *NS::BuildLevelPath(last)));
    EXPECT_TRUE(NS::SceneJsonActors(document).empty());
}

TEST_F(LevelOpenTest, FailedOpenDoesNotReplaceTheRememberedScene)
{
    const std::string fallback = WriteLevel("fallback", NS::MakeSceneJson().dump());
    const std::string last = WriteLevel("last", NS::MakeSceneJson().dump());
    const std::string broken = WriteLevel("broken", "{ broken");
    const std::string session = NS::OS::FileSystem::Combine(m_directory, "session.json");
    NS::Ed::EditorMode editor;
    editor.SetSessionPath(session);
    editor.SetLoadLevelFn([](nlohmann::json&&) {});
    ASSERT_TRUE(editor.OpenLevel(last));
    EXPECT_FALSE(editor.OpenLevel(broken));
    NS::Ed::EditorMode restarted;
    restarted.SetSessionPath(session);
    restarted.SetLoadLevelFn([](nlohmann::json&&) {});
    ASSERT_TRUE(restarted.OpenStartupLevel(fallback));
    EXPECT_EQ(restarted.CurrentLevelName(), last);
}

TEST_F(LevelOpenTest, DeletedOrInvalidRememberedSceneFallsBackWithoutReplacingIt)
{
    const std::string fallback = WriteLevel("fallback", NS::MakeSceneJson().dump());
    const std::string session = NS::OS::FileSystem::Combine(m_directory, "session.json");
    for (const std::string& text : {std::string{"{ broken"},
                                   nlohmann::json{{"level", m_folder + "/deleted"}}.dump(),
                                   nlohmann::json{{"level", "../outside"}}.dump(),
                                   nlohmann::json{{"level", 5}}.dump()})
    {
        ASSERT_TRUE(NS::OS::FileSystem::WriteAllBytes(session, std::as_bytes(std::span{text.data(), text.size()})));
        NS::Ed::EditorMode restarted;
        restarted.SetSessionPath(session);
        restarted.SetLoadLevelFn([](nlohmann::json&&) {});
        ASSERT_TRUE(restarted.OpenStartupLevel(fallback));
        EXPECT_EQ(restarted.CurrentLevelName(), fallback);
        EXPECT_FALSE(restarted.HasUnsavedChanges());
    }
}

TEST_F(LevelOpenTest, SavedSceneClosesWithoutConfirmation)
{
    const std::string name = WriteLevel("saved", NS::MakeSceneJson().dump());
    NS::Scene scene;
    EditorController editor(scene);
    editor.Editor().SetCaptureLevelFn([] { return NS::MakeSceneJson(); });
    ASSERT_TRUE(editor.Editor().OpenLevel(name));
    editor.Editor().MarkEdited();
    NS::Ed::ActionTimelinePanel timeline;
    NS::Ed::QuitModal quit;
    ASSERT_TRUE(NS::Ed::HasUnsavedWork(editor, timeline));
    EXPECT_FALSE(quit.RequestQuit(NS::Ed::HasUnsavedWork(editor, timeline)));
    ASSERT_TRUE(NS::Ed::SaveAllForQuit(editor, timeline));
    EXPECT_FALSE(NS::Ed::HasUnsavedWork(editor, timeline));
    EXPECT_TRUE(quit.RequestQuit(NS::Ed::HasUnsavedWork(editor, timeline)));
}

// 編集モードで Ctrl+S を押すと開いているレベルへ上書きし、未保存でなくなる
TEST_F(LevelOpenTest, CtrlSOverwritesTheOpenLevel)
{
    const std::string name = WriteLevel("ctrl_s", NS::MakeSceneJson().dump());
    NS::Application app(HiddenAppDesc("Ctrl+S の保存の試し", {320, 200}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([&app, &name] {
        NS::Scene scene;
        EditorController editor(scene);
        editor.Setup({});
        ASSERT_TRUE(editor.Editor().OpenLevel(name));
        const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
        ASSERT_TRUE(item.has_value());
        editor.PlaceItem(*item);
        ASSERT_TRUE(editor.Editor().HasUnsavedChanges());

        NS::OS::Keyboard& keyboard = app.Input().Keyboard();
        keyboard.ClearState();
        editor.Tick();
        const auto pressCtrlS = [&keyboard, &editor] {
            keyboard.OnKeyDown(NS::OS::Key::Ctrl);
            keyboard.OnKeyDown(NS::OS::Key::S);
            editor.Tick();
            NS::OS::Input::Get().Update();
            keyboard.OnKeyUp(NS::OS::Key::S);
            keyboard.OnKeyUp(NS::OS::Key::Ctrl);
            editor.Tick();
        };

        editor.SetEditShortcutsBlocked(true);
        pressCtrlS();
        EXPECT_TRUE(editor.Editor().HasUnsavedChanges());

        editor.SetEditShortcutsBlocked(false);
        pressCtrlS();
        keyboard.ClearState();

        EXPECT_FALSE(editor.Editor().HasUnsavedChanges());
        const std::optional<std::string> path = NS::BuildLevelPath(name);
        ASSERT_TRUE(path.has_value());
        nlohmann::json saved;
        ASSERT_TRUE(NS::LoadSceneFromJsonFile(saved, *path));
        EXPECT_EQ(CountActorsOfClass(saved, "GoalActor"), 1);
    }));
    EXPECT_EQ(app.Run(), 0);
}

TEST_F(LevelOpenTest, SaveAsUpdatesTheSceneRememberedForRestart)
{
    const std::string first = WriteLevel("first", NS::MakeSceneJson().dump());
    const std::string saved = m_folder + "/saved";
    const std::string session = NS::OS::FileSystem::Combine(m_directory, "session.json");
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1200.0f, 900.0f}, HeadlessImGuiInput::Instant), &ImGui::DestroyContext);
    ImGuiIO& io = ImGui::GetIO();
    NS::Ed::EditorMode editor;
    editor.SetSessionPath(session);
    editor.SetLoadLevelFn([](nlohmann::json&&) {});
    editor.SetCaptureLevelFn([] { return NS::MakeSceneJson(); });
    ASSERT_TRUE(editor.OpenLevel(first));
    editor.OpenSaveModal();
    const auto frame = [&editor, &context](const char* activate = nullptr, bool input = false) {
        ImGui::NewFrame();
        if (activate != nullptr)
        {
            ImGuiWindow* modal = ImGui::GetTopMostPopupModal();
            ASSERT_NE(modal, nullptr);
            context->NavActivateId = modal->GetID(activate);
            context->NavActivateDownId = context->NavActivateId;
            context->NavActivateFlags = ImGuiActivateFlags_None;
            if (input)
            {
                context->NavActivateFlags = ImGuiActivateFlags_PreferInput;
            }
        }
        editor.RenderFileBrowser();
        ImGui::EndFrame();
    };
    frame();
    frame();
    frame("##name", true);
    io.AddKeyEvent(ImGuiMod_Ctrl, true);
    io.AddKeyEvent(ImGuiKey_A, true);
    frame();
    io.AddKeyEvent(ImGuiKey_A, false);
    io.AddKeyEvent(ImGuiMod_Ctrl, false);
    frame();
    io.AddInputCharactersUTF8(saved.c_str());
    frame();
    frame("Save");
    ASSERT_EQ(editor.CurrentLevelName(), saved);
    NS::Ed::EditorMode restarted;
    restarted.SetSessionPath(session);
    restarted.SetLoadLevelFn([](nlohmann::json&&) {});
    ASSERT_TRUE(restarted.OpenStartupLevel(first));
    EXPECT_EQ(restarted.CurrentLevelName(), saved);
}

// Assets の外・拡張子の違い・使えない文字は名前にしない
TEST(EditorLevelOpen, LevelNameOfScenePathRejectsPathsOutsideAssetsOrNotScenes)
{
    EXPECT_EQ(NS::LevelNameOfScenePath("Assets/Scenes/a.SCENE"), "Scenes/a");
    EXPECT_EQ(NS::LevelNameOfScenePath("Scenes/a.scene"), "");
    EXPECT_EQ(NS::LevelNameOfScenePath("Assets/Scenes/a.mat"), "");
    EXPECT_EQ(NS::LevelNameOfScenePath("Assets/Scenes/a"), "");
    EXPECT_EQ(NS::LevelNameOfScenePath("Assets/../a.scene"), "");
}

// 自機の居ないレベルを開くと、自機と落下死の範囲を 1 体ずつ補い、名前を保存し、前の履歴を捨てて未保存でない
TEST_F(LevelOpenTest, OpenLevelLoadsTheFileAsWrittenAndStartsCleanHistory)
{
    const std::string name = WriteLevel("empty", NS::MakeSceneJson().dump());

    NS::Ed::EditorMode editor;
    nlohmann::json loaded;
    editor.SetLoadLevelFn([&loaded](nlohmann::json&& fresh) { loaded = std::move(fresh); });
    editor.Undo().Record(
        std::make_unique<NS::Ed::CompositeCommand>(std::vector<std::unique_ptr<NS::Ed::ICommand>>{}));
    editor.MarkEdited();
    ASSERT_TRUE(editor.HasUnsavedChanges());

    ASSERT_TRUE(editor.OpenLevel(name));

    EXPECT_EQ(CountActorsOfClass(loaded, "PlayerActor"), 0);
    EXPECT_EQ(CountActorsOfClass(loaded, "DeathZoneActor"), 0);
    EXPECT_EQ(editor.CurrentLevelName(), name);
    EXPECT_EQ(editor.Undo().UndoSize(), 0u);
    EXPECT_FALSE(editor.HasUnsavedChanges());
}

// 実在するのに読めないレベルを名前の無いまま開くと失敗し、終了の保存は元のファイルを潰さず退避の名前へ書く
TEST_F(LevelOpenTest, OpenLevelOfABrokenFileFailsAndQuitSaveGoesToTheRecoveryName)
{
    const std::string name = WriteLevel("broken", "{ broken");

    NS::Ed::EditorMode editor;
    bool loadCalled = false;
    editor.SetLoadLevelFn([&loadCalled](nlohmann::json&&) { loadCalled = true; });

    EXPECT_FALSE(editor.OpenLevel(name));

    EXPECT_FALSE(loadCalled);
    EXPECT_TRUE(editor.CurrentLevelName().empty());
    EXPECT_EQ(editor.QuitSaveLevelName(), "Scenes/recovered_level");
}

TEST_F(LevelOpenTest, CreateLevelWritesAnEmptySceneWithoutChangingTheCurrentEdits)
{
    const std::string current = WriteLevel("current", NS::MakeSceneJson().dump());
    NS::Ed::EditorMode editor;
    editor.SetLoadLevelFn([](nlohmann::json&&) {});
    ASSERT_TRUE(editor.OpenLevel(current));
    editor.MarkEdited();
    const std::string created = m_folder + "/nested/New Scene";

    ASSERT_EQ(editor.CreateLevel(created), NS::Ed::CreateLevelResult::Created);

    EXPECT_EQ(editor.CurrentLevelName(), current);
    EXPECT_TRUE(editor.HasUnsavedChanges());
    const std::optional<std::string> path = NS::BuildLevelPath(created);
    ASSERT_TRUE(path.has_value());
    nlohmann::json document;
    ASSERT_TRUE(NS::LoadSceneFromJsonFile(document, *path));
    EXPECT_TRUE(NS::SceneJsonActors(document).empty());
    EXPECT_TRUE(editor.OpenLevel(created));
    EXPECT_EQ(editor.CurrentLevelName(), created);
}

TEST_F(LevelOpenTest, CreateLevelRejectsExistingInvalidAndPlayModeTargets)
{
    const std::string existing = WriteLevel("existing", "do not replace");
    const std::optional<std::string> path = NS::BuildLevelPath(existing);
    ASSERT_TRUE(path.has_value());
    NS::Ed::EditorMode editor;

    EXPECT_EQ(editor.CreateLevel(existing), NS::Ed::CreateLevelResult::AlreadyExists);
    const std::optional<std::string> contents = NS::OS::FileSystem::ReadAllText(*path);
    ASSERT_TRUE(contents.has_value());
    EXPECT_EQ(*contents, "do not replace");
    EXPECT_EQ(editor.CreateLevel(m_folder + "/../escaped"), NS::Ed::CreateLevelResult::BadPath);
    EXPECT_EQ(editor.CreateLevel(""), NS::Ed::CreateLevelResult::BadPath);
    editor.SetSceneEditableFn([] { return false; });
    const std::string blocked = m_folder + "/blocked";
    EXPECT_EQ(editor.CreateLevel(blocked), NS::Ed::CreateLevelResult::NotEditable);
    EXPECT_FALSE(NS::OS::FileSystem::Exists(*NS::BuildLevelPath(blocked)));
}

TEST_F(LevelOpenTest, ControllerLoadsSceneAndImmediatelyFocusesItsActors)
{
    NS::Scene scene;
    EditorController editor(scene);
    const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("GoalActor");
    ASSERT_TRUE(item.has_value());
    editor.PlaceItem(*item);
    ASSERT_NE(editor.SelectedActorId(), NS::k_NoActorId);
    nlohmann::json document = scene.ToJson();
    ASSERT_FALSE(NS::SceneJsonActors(document).empty());
    NS::SceneJsonActors(document).erase(NS::SceneJsonActors(document).begin() + 1,
                                       NS::SceneJsonActors(document).end());
    NS::Ed::SetActorJsonPosition(NS::SceneJsonActors(document).front(), {300.0f, 20.0f, -200.0f});
    const std::string name = WriteLevel("distant", document.dump());

    ASSERT_TRUE(editor.Editor().OpenLevel(name));

    EXPECT_EQ(editor.SelectedActorId(), NS::k_NoActorId);
    EXPECT_EQ(editor.Editor().CurrentLevelName(), name);
    EXPECT_FALSE(editor.Editor().HasUnsavedChanges());
    EXPECT_NEAR(scene.MainCamera()->Target().x, 300.0f, 0.001f);
    EXPECT_NEAR(scene.MainCamera()->Target().y, 20.0f, 0.001f);
    EXPECT_NEAR(scene.MainCamera()->Target().z, -200.0f, 0.001f);
    EXPECT_NEAR((scene.MainCamera()->Position() - scene.MainCamera()->Target()).Length(), 5.0f, 0.001f);
    EXPECT_GT(scene.MainCamera()->Position().y, scene.MainCamera()->Target().y);

    const std::string broken = WriteLevel("bad", "{ broken");
    EXPECT_FALSE(editor.Editor().OpenLevel(broken));
    EXPECT_EQ(editor.Editor().CurrentLevelName(), name);
    EXPECT_NEAR(scene.MainCamera()->Target().x, 300.0f, 0.001f);
}

TEST_F(LevelOpenTest, ClickingSceneInAssetsLoadsItAndFocusesSceneTab)
{
    const std::string name = WriteLevel("clicked", NS::MakeSceneJson().dump());
    NS::Scene scene;
    EditorController editor(scene);
    NS::Ed::AssetsPanel assets;
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1200.0f, 900.0f}), &ImGui::DestroyContext);
    ImGuiIO& io = ImGui::GetIO();
    ImVec2 click{};
    ImVec2 folderClick{};
    std::string assetToClick = "clicked.scene";
    bool sceneFocused = false;
    const auto frame = [&] {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos({700.0f, 0.0f});
        ImGui::SetNextWindowSize({400.0f, 700.0f});
        ImGui::Begin(NS::Ed::k_PanelScene);
        sceneFocused = ImGui::IsWindowFocused();
        ImGui::End();
        ImGui::SetNextWindowPos({0.0f, 0.0f});
        ImGui::SetNextWindowSize({600.0f, 850.0f});
        ImGui::Begin(NS::Ed::k_PanelAssets);
        int index = 0;
        for (const std::string& directory : NS::OS::FileSystem::ListDirectories(
                 NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets")))
        {
            const std::string label = NS::OS::FileSystem::FileName(directory);
            ImGui::GetStateStorage()->SetInt(ImGui::GetID(label.c_str()), label == m_folder);
            if (label == m_folder)
            {
                const ImVec2 origin = ImGui::GetCursorScreenPos();
                folderClick = {origin.x + 60.0f,
                               origin.y + (static_cast<float>(index) + 0.5f) * ImGui::GetTextLineHeightWithSpacing()};
                click = {origin.x + 60.0f,
                         origin.y + (static_cast<float>(index) + 1.5f) * ImGui::GetTextLineHeightWithSpacing()};
                int fileIndex = 0;
                for (const std::string& file : NS::OS::FileSystem::ListFiles(m_directory))
                {
                    if (NS::OS::FileSystem::FileName(file) == assetToClick)
                    {
                        click.y += static_cast<float>(fileIndex) * ImGui::GetTextLineHeightWithSpacing();
                        break;
                    }
                    ++fileIndex;
                }
            }
            ++index;
        }
        ImGui::End();
        assets.Render(editor);
        ImGui::EndFrame();
    };
    frame();
    frame();
    io.AddMousePosEvent(click.x, click.y);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    frame();
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    frame();
    frame();
    EXPECT_EQ(editor.Editor().CurrentLevelName(), name);
    EXPECT_TRUE(sceneFocused);

    const auto openCreateMenu = [&] {
        io.AddMousePosEvent(folderClick.x, folderClick.y);
        io.AddMouseButtonEvent(ImGuiMouseButton_Right, true);
        frame();
        io.AddMouseButtonEvent(ImGuiMouseButton_Right, false);
        frame();
        ASSERT_FALSE(GImGui->OpenPopupStack.empty());
        ImGuiWindow* const menu = GImGui->OpenPopupStack.back().Window;
        ASSERT_NE(menu, nullptr);
        frame();
        io.AddMousePosEvent(menu->Pos.x + menu->Size.x * 0.5f,
                            menu->DC.CursorStartPos.y + ImGui::GetTextLineHeight() * 0.5f);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        frame();
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        frame();
        frame();
        ASSERT_FALSE(GImGui->OpenPopupStack.empty());
        ASSERT_NE(GImGui->OpenPopupStack.back().Window, nullptr);
        ASSERT_STREQ(GImGui->OpenPopupStack.back().Window->Name, "シーンを作成");
        frame();
    };
    ASSERT_NO_FATAL_FAILURE(openCreateMenu());
    io.AddKeyEvent(ImGuiKey_Enter, true);
    frame();
    io.AddKeyEvent(ImGuiKey_Enter, false);
    frame();
    const std::string created = m_folder + "/New Scene";
    const std::optional<std::string> createdPath = NS::BuildLevelPath(created);
    ASSERT_TRUE(createdPath.has_value());
    ASSERT_TRUE(NS::OS::FileSystem::Exists(*createdPath));
    EXPECT_EQ(editor.Editor().CurrentLevelName(), name);
    assetToClick = "New Scene.scene";
    frame();
    io.AddMousePosEvent(click.x, click.y);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    frame();
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    frame();
    EXPECT_EQ(editor.Editor().CurrentLevelName(), created);

    ASSERT_NO_FATAL_FAILURE(openCreateMenu());
    io.AddKeyEvent(ImGuiMod_Ctrl, true);
    io.AddKeyEvent(ImGuiKey_A, true);
    frame();
    io.AddKeyEvent(ImGuiKey_A, false);
    io.AddKeyEvent(ImGuiMod_Ctrl, false);
    frame();
    io.AddInputCharactersUTF8("nested/New Scene");
    frame();
    io.AddKeyEvent(ImGuiKey_Enter, true);
    frame();
    io.AddKeyEvent(ImGuiKey_Enter, false);
    frame();
    io.AddMousePosEvent(folderClick.x + ImGui::GetStyle().IndentSpacing,
                        folderClick.y + ImGui::GetTextLineHeightWithSpacing() * 2.0f);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    frame();
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    frame();
    EXPECT_EQ(editor.Editor().CurrentLevelName(), m_folder + "/nested/New Scene");
}
