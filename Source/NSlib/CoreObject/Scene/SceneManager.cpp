#include "NSlib/CoreObject/Scene/SceneManager.h"

#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Windows/Filesystem.h"

#include <string>
#include <utility>

namespace NS
{

    SceneManager::SceneManager() = default;

    SceneManager::~SceneManager()
    {
        UnloadScene();
    }

    void SceneManager::SetDevice(Gfx::D3DDevice* device) noexcept { m_device = device; }

    void SceneManager::SetAudioDevice(Audio::AudioDevice* device) noexcept
    {
        m_audioDevice = device;
    }

    std::optional<nlohmann::json> SceneManager::ReadSceneFile(std::string_view name)
    {
        const std::optional<std::string> path = BuildLevelPath(name);
        if (!path)
        {
            NS_LOG_ERROR(Scene, "LoadScene: シーンの名前が使えない: {}", name);
            return std::nullopt;
        }
        nlohmann::json data;
        if (!LoadSceneFromJsonFile(data, *path))
        {
            return std::nullopt;
        }
        return data;
    }

    std::optional<std::string> SceneManager::ReadStartSceneName()
    {
        const std::string path = OS::FileSystem::Combine(OS::FileSystem::ContentRoot(), "Assets/Project.json");
        const std::optional<std::string> text = OS::FileSystem::ReadAllText(path);
        if (!text)
        {
            NS_LOG_ERROR(Scene, "起動シーンの名前を読めない: {} を開けない", path);
            return std::nullopt;
        }
        const nlohmann::json project = nlohmann::json::parse(*text, nullptr, false);
        if (!project.is_object() || !project.contains("startScene") || !project["startScene"].is_string() ||
            SanitizeLevelPath(project["startScene"].get_ref<const std::string&>()).empty())
        {
            NS_LOG_ERROR(Scene, "起動シーンの名前を読めない: {} にシーンの名前に使える startScene が無い", path);
            return std::nullopt;
        }
        return project["startScene"].get<std::string>();
    }

    Scene& SceneManager::StartScene(std::unique_ptr<Scene> scene, nlohmann::json data)
    {
        m_current = std::move(scene);
        m_current->GetSceneRenderer()->SetDevice(m_device);
        m_current->SetAudioDevice(m_audioDevice);

        m_current->ResetFromJson(std::move(data));
        m_current->StartPlay();
        return *m_current;
    }

    void SceneManager::UnloadScene()
    {
        if (!m_current)
        {
            return;
        }
        m_current->OnShutdown();
        m_current.reset();
    }

    Scene* SceneManager::Current() noexcept { return m_current.get(); }

    const Scene* SceneManager::Current() const noexcept { return m_current.get(); }

    void SceneManager::Update()
    {
        if (m_current)
        {
            m_current->OnUpdate();
        }
    }

    void SceneManager::Render()
    {
        if (m_current)
        {
            m_current->OnRender();
        }
    }

}
