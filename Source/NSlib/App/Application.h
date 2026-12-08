#pragma once

#include "NSlib/App/Layers.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/D3D11/D3DDevice.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/Core/Windows/Window.h"

#include <chrono>
#include <functional>
#include <memory>

namespace NS
{
    class Layer;
    class Input;
}

namespace NS
{
    class AssetManager;
    class AssetManagerScope;

    namespace Audio
    {
        class AudioDevice;
    }
}

namespace NS
{

    //! 画面のクリア色などは D3DDeviceDesc 側で設定する
    struct ApplicationDesc
    {
        WindowDesc window{};
        D3DDeviceDesc device{};
        float fixedDelta = FrameTimer::DEFAULT_FIXED_DELTA;
        bool enableAudio = false;
    };

    class Application : public NonCopyable
    {
    public:
        explicit Application(const ApplicationDesc& desc);
        ~Application();

        [[nodiscard]] bool IsValid() const noexcept;

        void AddLayer(std::unique_ptr<Layer> layer);

        void AddOverlay(std::unique_ptr<Layer> overlay);

        int Run();

        [[nodiscard]] NS::Window& Window() noexcept;
        [[nodiscard]] const NS::Window& Window() const noexcept;
        [[nodiscard]] D3DDevice& Device() noexcept;
        [[nodiscard]] const D3DDevice& Device() const noexcept;
        [[nodiscard]] NS::Input& Input() noexcept;
        [[nodiscard]] const NS::Input& Input() const noexcept;

        [[nodiscard]] AssetManager& Assets() noexcept;
        [[nodiscard]] const AssetManager& Assets() const noexcept;

        [[nodiscard]] Audio::AudioDevice* AudioDevice() const noexcept;

        void SetCursorCaptured(bool captured) noexcept;

        [[nodiscard]] static Application* Get() noexcept;

        static void Quit() noexcept;

        void SetQuitGuard(std::function<bool()> guard) noexcept;

    private:
        void Init();
        void MainLoop();
        void Shutdown();
        [[nodiscard]] bool WantExit() noexcept;

        std::unique_ptr<NS::Window> m_window;
        std::unique_ptr<D3DDevice> m_device;
        // 音のアセットが装置から作った声を持つので、m_assets より先に書いて後に壊す
        std::unique_ptr<Audio::AudioDevice> m_audio;
        bool m_enableAudio = false;
        // D3DDevice より先にアセットを解放するため m_device の後に宣言する
        std::unique_ptr<AssetManager> m_assets;
        // m_assets より先に破棄してダングリング参照を防ぐ
        std::unique_ptr<AssetManagerScope> m_assetsScope;
        Layers m_layers;
        bool m_valid = false;
        bool m_quitRequested = false;

        std::function<bool()> m_quitGuard;

        bool m_shutdownCalled = false;
        bool m_attached = false;
        std::chrono::steady_clock::time_point m_lastStutterWarnAt{};

        static Application* s_instance;
    };

    [[nodiscard]] std::unique_ptr<Application> CreateApplication();

}
