#include "Game/Game.h"

#include "Game/Scene/GameScene.h"
#include "NSlib/App/Application.h"
#include "NSlib/Core/Windows/FileSystem.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/Gfx/D3DShader.h"

Game* Game::s_instance = nullptr;

Game::Game(std::string_view startSceneName, StartScene startScene)
    : NS::Layer("Game"), m_startSceneName(startSceneName), m_startScene(startScene)
{
    s_instance = this;
    // 物ごとの見た目とシーンの値の使い方の口のファイルを Game の物から先に読ませる
    NS::Gfx::SetShaderIncludeDirectories(
        {NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Shaders/Game")});
}

Game::~Game()
{
    if (s_instance == this)
    {
        s_instance = nullptr;
    }
}

void Game::OnAttach()
{
    NS::Application* app = NS::Application::Get();
    if (app == nullptr)
    {
        NS_LOG_ERROR("Application を取れない");
        return;
    }

    // LoadScene で立てるシーンへ引き継ぐので、LoadScene より前に呼ぶ
    m_scenes.SetDevice(&app->Device());
    m_scenes.SetAudioDevice(app->AudioDevice());

    if (m_startScene == StartScene::Load)
    {
        if (m_scenes.LoadScene<GameScene>(m_startSceneName) != nullptr)
        {
            return;
        }
        NS_LOG_ERROR("起動シーン {} を読めない。空のシーンで始める", m_startSceneName);
    }
    (void)m_scenes.LoadEmptyScene<GameScene>();
}

void Game::OnDetach()
{
    m_scenes.UnloadScene();
}

void Game::OnUpdate()
{
    m_scenes.Update();
}

void Game::OnRender()
{
    m_scenes.Render();
}

NS::Scene* Game::CurrentScene() noexcept { return m_scenes.Current(); }
