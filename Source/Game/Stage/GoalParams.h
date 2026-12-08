#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/Gfx/Render/ScreenFade.h"

#include <string>

class GoalParams : public NS::Object
{
public:
    [[nodiscard]] float FadeOutSeconds() const noexcept
    {
        if (!NS::IsNonNegativeFinite(m_fadeOutSeconds))
        {
            return 0.0f;
        }
        return m_fadeOutSeconds;
    }

    [[nodiscard]] float FadeInSeconds() const noexcept
    {
        if (!NS::IsNonNegativeFinite(m_fadeInSeconds))
        {
            return 0.0f;
        }
        return m_fadeInSeconds;
    }

    //! ゴールの暗転が黒になった後に読むシーンの名前
    [[nodiscard]] const std::string& ResultScene() const noexcept { return m_resultScene; }

    //! クリアの暗転の形。リザルトも同じ形で同じ向きへ抜ける
    [[nodiscard]] NS::Gfx::FadeShape WipeShape() const noexcept
    {
        return NS::Gfx::FadeShape{NS::Gfx::FadeShapeKind::Wipe, m_wipeAngleDegrees, m_wipeSoftness};
    }

    NS_REFLECT_CLASS(GoalParams, NS::Object)

private:
    NS_FIELD(float, m_fadeOutSeconds, "クリアの暗転秒") = 0.4f;
    NS_FIELD(float, m_fadeInSeconds, "クリアの明転秒") = 0.4f;
    NS_FIELD(std::string, m_resultScene, "リザルトのシーン") = "result";
    // 角度は度で、0 で左から右へ進み、正の値で上側が先に進む。ぼかしの幅は画面の幅に対する割合。
    // タイトルとリザルトの決定のワイプと既定の値をそろえ、3 つの遷移を同じ向きへ流す
    NS_FIELD(float, m_wipeAngleDegrees, "ワイプの角度") = 20.0f;
    NS_FIELD(float, m_wipeSoftness, "ワイプのぼかしの幅") = 0.08f;
};
