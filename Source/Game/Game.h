#pragma once

#include "NSlib/App/Layer.h"
#include "NSlib/CoreObject/Scene/SceneManager.h"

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

    explicit Game(std::string_view startSceneName = StartSceneName(), StartScene startScene = StartScene::Load);
    ~Game() override;

    [[nodiscard]] static std::string_view StartSceneName() noexcept { return "new_scene"; }

    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;
    Game(Game&&) = delete;
    Game& operator=(Game&&) = delete;

    void OnAttach() override;
    void OnDetach() override;
    void OnUpdate() override;
    void OnRender() override;

    [[nodiscard]] NS::Scene* CurrentScene() noexcept;

    [[nodiscard]] static Game* Get() noexcept { return s_instance; }

private:
    std::string m_startSceneName;
    StartScene m_startScene = StartScene::Load;

    NS::SceneManager m_scenes;

    static Game* s_instance;
};
