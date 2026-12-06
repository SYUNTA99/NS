#pragma once

#include "NSlib/Core/Types.h"
#include "NSlib/Gfx/Render/ScreenFade.h"

#include <string>
#include <string_view>

namespace NS
{
    class Scene;
}

//! 決定を受けた後の暗転と、次のシーンの頼み方。画面のアクターが自分の Params から作って毎固定フレーム渡す
struct ScreenExitRequest
{
    std::string_view nextScene;
    float fadeOutSeconds = 0.0f;
    float fadeInSeconds = 0.0f;
    //! 覆う時の形。次のシーンも Game がこの形で明ける
    NS::Gfx::FadeShape shape;
    //! 決定を受けてから暗転を始めるまでの固定フレーム数。0 なら決定を受けた固定フレームで始める
    int decideFrames = 0;
};

//! 画面のアクターが決定を受けてから、決まったフレーム数を待って暗転し、黒になった時に Game へ次のシーンを 1 回だけ頼むまでの段
class ScreenExit
{
public:
    //! プレイの始まりに、決定を待つ段へ戻す
    void Reset() noexcept
    {
        m_stage = Stage::Waiting;
        m_framesSinceDecide = -1;
    }

    //! 固定フレームごとに 1 回呼ぶ。明けている間と黒の間の決定は受けない。
    //! 頼んだ後もこのシーンが更新された時は読めなかった時なので、明けて決定を待つ段へ戻る
    void Update(NS::Scene& scene, bool decidePressed, const ScreenExitRequest& request, std::string_view owner);

    //! 決定を受けた固定フレームを 0 として数えた経過のフレーム数。決定を受けていない間は -1
    [[nodiscard]] int FramesSinceDecide() const noexcept { return m_framesSinceDecide; }

private:
    enum class Stage : NS::uint8
    {
        Waiting,
        Deciding,
        FadingOut,
        Requested,
        // エディタの Game は切り替えないので、WARNING を 1 回出した後は決定を受けない
        Refused,
    };

    //! 暗転を始め、黒を待つ段へ進める
    void BeginFadeOut(NS::Scene& scene, const ScreenExitRequest& request) noexcept;

    Stage m_stage = Stage::Waiting;
    int m_framesSinceDecide = -1;
};
