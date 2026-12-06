#include "NSlib/CoreObject/Scene/SceneManager.h"
#include "Tests/TestLogCapture.h"
#include "Tests/TestProjectFile.h"

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <string_view>

// 起動シーンの名前を Assets/Project.json から読み、読めない時は理由を ERROR に出す事を縛る

TEST(SceneManagerStartScene, ReadsTheNameFromTheProjectFile)
{
    const TestProjectFile project{R"({"startScene": "other_scene"})"};
    const TestLogCapture log;
    EXPECT_EQ(NS::SceneManager::ReadStartSceneName(), std::optional<std::string>{"other_scene"});
    EXPECT_EQ(log.ErrorCount(), 0);
}

TEST(SceneManagerStartScene, MissingProjectFileIsAnError)
{
    const TestProjectFile project{std::nullopt};
    const TestLogCapture log;
    EXPECT_FALSE(NS::SceneManager::ReadStartSceneName().has_value());
    EXPECT_GT(log.ErrorCount(), 0);
}

TEST(SceneManagerStartScene, BrokenProjectFileIsAnError)
{
    for (const std::string_view content :
         {"{ broken", "[]", "{}", R"({"startScene": 3})", R"({"startScene": ""})", R"({"startScene": "../x"})"})
    {
        const TestProjectFile project{content};
        const TestLogCapture log;
        EXPECT_FALSE(NS::SceneManager::ReadStartSceneName().has_value()) << content;
        EXPECT_EQ(log.ErrorCount(), 1) << content;
    }
}
