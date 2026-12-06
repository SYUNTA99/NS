#include "Game/Screen/ScreenExit.h"

#include "Game/Game.h"
#include "NSlib/CoreObject/Scene/Scene.h"

void ScreenExit::Update(NS::Scene& scene,
                        bool decidePressed,
                        const ScreenExitRequest& request,
                        std::string_view owner)
{
    if (m_framesSinceDecide >= 0)
    {
        ++m_framesSinceDecide;
    }
    switch (m_stage)
    {
    case Stage::Waiting:
    {
        // 前の画面で押した勢いで進まないよう、明けきってから決定を受ける。
        // ScreenFade::BeginOut は明けている間は何もしないので、受けると黒にならないまま待ち続ける
        if (!decidePressed || scene.Fade().IsFading() || scene.Fade().IsBlack())
        {
            return;
        }
        const Game* game = Game::Get();
        if (game == nullptr || !game->CanRequestScene())
        {
            NS_LOG_WARN(Game, "{}: エディタの Game はシーンを切り替えないので、決定を受けない", owner);
            m_stage = Stage::Refused;
            return;
        }
        m_framesSinceDecide = 0;
        if (request.decideFrames > 0)
        {
            m_stage = Stage::Deciding;
            return;
        }
        BeginFadeOut(scene, request);
        return;
    }
    case Stage::Deciding:
        // 決定の返事を見せる間は暗転を始めない
        if (m_framesSinceDecide >= request.decideFrames)
        {
            BeginFadeOut(scene, request);
        }
        return;
    case Stage::FadingOut:
    {
        if (!scene.Fade().IsBlack())
        {
            return;
        }
        Game* game = Game::Get();
        // 次のシーンは、このシーンを覆った形で明ける
        if (game != nullptr &&
            game->RequestScene(std::string{request.nextScene}, request.fadeInSeconds, scene.Fade().Shape()))
        {
            m_stage = Stage::Requested;
            return;
        }
        // 予約を断られた時の WARNING は Game が出すので、ここでは明けて決定を待つ段へ戻すだけ
        scene.Fade().BeginIn(request.fadeInSeconds);
        Reset();
        return;
    }
    case Stage::Requested:
        // 読めた時は、頼んだフレームの後に Game がこのシーンを捨てるので、ここへは来ない
        scene.Fade().BeginIn(request.fadeInSeconds);
        Reset();
        return;
    case Stage::Refused:
        return;
    }
}

void ScreenExit::BeginFadeOut(NS::Scene& scene, const ScreenExitRequest& request) noexcept
{
    scene.Fade().BeginOut(request.fadeOutSeconds, request.shape);
    m_stage = Stage::FadingOut;
}
