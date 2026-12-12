#include "Game/Game.h"

#include "Game/Scene/GameScene.h"
#include "NSlib/App/Application.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Windows/FileSystem.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/D3D11/D3DShader.h"

Game* Game::s_instance = nullptr;

Game::Game(std::string_view startSceneName, StartScene startScene)
    : NS::Layer("Game"), m_startSceneName(startSceneName), m_startScene(startScene)
{
    s_instance = this;
    // 物ごとの見た目とシーンの値の使い方の口のファイルを Game の物から先に読ませる
    NS::SetShaderIncludeDirectories(
        {NS::FileSystem::Combine(NS::FileSystem::ContentRoot(), "Shaders/Game")});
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
            m_currentSceneName = m_startSceneName;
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
    // シーンの更新の途中で読むと動いているシーンを壊すので、更新が戻った後に読む
    LoadRequestedScene();
}

bool Game::RequestScene(std::string name, float fadeInSeconds, const NS::FadeShape& shape)
{
    if (!CanRequestScene())
    {
        NS_LOG_WARN("エディタの Game はシーン {} へ切り替えない", name);
        return false;
    }
    if (name.empty())
    {
        NS_LOG_WARN("切り替えるシーンの名前が空");
        return false;
    }
    if (m_requestedScene.has_value())
    {
        NS_LOG_WARN("予約 {} が先にあるので {} を受けない", *m_requestedScene, name);
        return false;
    }
    if (!NS::IsNonNegativeFinite(fadeInSeconds))
    {
        NS_LOG_WARN("明ける秒 {} が使えない。明けずに見せる", fadeInSeconds);
        fadeInSeconds = 0.0f;
    }
    m_requestedScene = std::move(name);
    m_requestedFadeInSeconds = fadeInSeconds;
    m_requestedFadeShape = shape;
    return true;
}

void Game::LoadRequestedScene()
{
    if (!m_requestedScene.has_value())
    {
        return;
    }
    const std::string name = std::move(*m_requestedScene);
    m_requestedScene.reset();
    GameScene* scene = m_scenes.LoadScene<GameScene>(name);
    if (scene == nullptr)
    {
        NS_LOG_ERROR("シーン {} を読めない。今のシーンのまま", name);
        return;
    }
    m_currentSceneName = name;
    // 前のシーンは黒で終わるので、新しいシーンも黒から明けて急に絵が出ないようにする。
    // 前のシーンを覆った形で黒にすると、BeginIn がその形で同じ向きへ抜ける
    scene->Fade().BeginOut(0.0f, m_requestedFadeShape);
    scene->Fade().BeginIn(m_requestedFadeInSeconds);
}

void Game::OnRender()
{
    m_scenes.Render();
}

NS::Scene* Game::CurrentScene() noexcept { return m_scenes.Current(); }
