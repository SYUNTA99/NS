#pragma once

#include "Game/Scene/CourseRecord.h"
#include "NSlib/App/Layer.h"
#include "NSlib/CoreObject/Scene/SceneManager.h"
#include "NSlib/Gfx/Render/ScreenFade.h"

#include <optional>
#include <string>
#include <string_view>

namespace NS
{
    class Scene;
}

class Game : public NS::Layer
{
public:
    enum class StartScene
    {
        Load,
        Empty,
    };

    explicit Game(std::string_view startSceneName, StartScene startScene = StartScene::Load);
    ~Game() override;

    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;
    Game(Game&&) = delete;
    Game& operator=(Game&&) = delete;

    void OnAttach() override;
    void OnDetach() override;
    void OnUpdate() override;
    void OnRender() override;

    [[nodiscard]] NS::Scene* CurrentScene() noexcept;

    //! エディタが作る Game (StartScene::Empty) は、エディタが持つシーンを差し替えないよう予約を受けない
    [[nodiscard]] bool CanRequestScene() const noexcept { return m_startScene == StartScene::Load; }

    //! 名前のシーンを予約し、OnUpdate でシーンの更新が戻った後に読んで、黒から fadeInSeconds 秒で明ける。
    //! 明ける形は shape で、前のシーンを覆った形を渡すと同じ向きへ抜ける。受けない時は WARNING を出して false
    bool RequestScene(std::string name, float fadeInSeconds, const NS::Gfx::FadeShape& shape = NS::Gfx::FadeShape{});

    [[nodiscard]] const std::optional<std::string>& RequestedScene() const noexcept { return m_requestedScene; }

    void SetLastRecord(const CourseRecord& record) noexcept { m_lastRecord = record; }
    [[nodiscard]] const CourseRecord& LastRecord() const noexcept { return m_lastRecord; }

    [[nodiscard]] static Game* Get() noexcept { return s_instance; }

private:
    void LoadRequestedScene();

    std::string m_startSceneName;
    StartScene m_startScene = StartScene::Load;

    NS::SceneManager m_scenes;
    std::optional<std::string> m_requestedScene;
    float m_requestedFadeInSeconds = 0.0f;
    // シーンの暗転はシーンごとに持つので、前のシーンを覆った形を新しいシーンへ渡すまで持つ
    NS::Gfx::FadeShape m_requestedFadeShape;
    // 読んだシーンが替わっても残すので、シーンを持つ Game が持つ
    CourseRecord m_lastRecord;

    static Game* s_instance;
};
