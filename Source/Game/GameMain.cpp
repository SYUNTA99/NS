#include "Game/Game.h"
#include "Game/StandaloneLayer.h"
#include "NSlib/App/Application.h"

namespace NS
{

    std::unique_ptr<Application> CreateApplication()
    {
        ApplicationDesc desc{};
        desc.window.title = "Recoilot";
        desc.window.size = Size2D{1920, 1080};
        desc.enableAudio = true;
#ifdef NS_BUILD_DEBUG
        desc.device.enableDebugLayer = true;
#endif
        std::unique_ptr<Application> app = std::make_unique<Application>(desc);

        // 名前を読めない時は空の名前になり、Game が空のシーンで立ち上げる
        app->AddLayer(std::make_unique<::Game>(SceneManager::ReadStartSceneName().value_or(std::string{})));
        // プレイ中のカーソルと Esc は StandaloneLayer が持つ
        app->AddLayer(std::make_unique<::StandaloneLayer>());
        return app;
    }

}
