#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace NS
{
    namespace Gfx
    {
        class D3DDevice;
    }
}

namespace NS
{
    namespace Audio
    {
        class AudioDevice;
    }
}

namespace NS
{

    class Scene;

    //! シーン一つを所有し、アプリケーションの更新・描画・終了を転送する
    class SceneManager : public NonCopyable
    {
    public:
        SceneManager();
        ~SceneManager();

        void SetDevice(Gfx::D3DDevice* device) noexcept;
        void SetAudioDevice(Audio::AudioDevice* device) noexcept;

        //! 名前のシーンを読み、TScene を立てて StartPlay まで済ませる
        template <typename TScene> TScene* LoadScene(std::string_view name)
        {
            std::optional<nlohmann::json> data = ReadSceneFile(name);
            if (!data)
            {
                return nullptr;
            }
            UnloadScene();
            return &static_cast<TScene&>(StartScene(std::make_unique<TScene>(), std::move(*data)));
        }

        //! 何も置かない TScene を立てて StartPlay まで済ませる
        template <typename TScene> TScene& LoadEmptyScene()
        {
            UnloadScene();
            return static_cast<TScene&>(StartScene(std::make_unique<TScene>(), MakeSceneJson()));
        }

        //! 現 scene を破棄して scene 無し状態にする
        void UnloadScene();

        [[nodiscard]] Scene* Current() noexcept;
        [[nodiscard]] const Scene* Current() const noexcept;

        void Update();
        void Render();

        //! Assets/Project.json の startScene を返す。読めない時は ERROR を出して nullopt を返す
        [[nodiscard]] static std::optional<std::string> ReadStartSceneName();

    private:
        [[nodiscard]] static std::optional<nlohmann::json> ReadSceneFile(std::string_view name);

        Scene& StartScene(std::unique_ptr<Scene> scene, nlohmann::json data);

        std::unique_ptr<Scene> m_current;
        Gfx::D3DDevice* m_device = nullptr;
        Audio::AudioDevice* m_audioDevice = nullptr;
    };

}
