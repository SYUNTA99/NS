#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/Gfx/Render/ScreenFade.h"

#include <algorithm>
#include <string>

//! タイトルの画面に並べる画像と、決定で進むコースのシーン。位置と大きさは高さ 1080 の基準の画面の単位
class TitleMenuParams : public NS::Object
{
public:
    [[nodiscard]] const std::string& BackgroundImage() const noexcept { return m_backgroundImage; }

    [[nodiscard]] const std::string& LogoImage() const noexcept { return m_logoImage; }
    [[nodiscard]] const NS::Vector2& LogoAnchor() const noexcept { return m_logoAnchor; }
    [[nodiscard]] const NS::Vector2& LogoOffset() const noexcept { return m_logoOffset; }
    [[nodiscard]] const NS::Vector2& LogoSize() const noexcept { return m_logoSize; }

    [[nodiscard]] const std::string& PromptImage() const noexcept { return m_promptImage; }
    [[nodiscard]] const NS::Vector2& PromptAnchor() const noexcept { return m_promptAnchor; }
    [[nodiscard]] const NS::Vector2& PromptOffset() const noexcept { return m_promptOffset; }
    [[nodiscard]] const NS::Vector2& PromptSize() const noexcept { return m_promptSize; }
    [[nodiscard]] int BlinkFrames() const noexcept { return std::max(m_blinkFrames, 0); }
    [[nodiscard]] float BlinkMinAlpha() const noexcept { return m_blinkMinAlpha; }

    //! 決定を押した固定フレームに鳴らす音
    [[nodiscard]] const NS::Sound* DecideSound() const noexcept { return m_decideSound; }
    [[nodiscard]] float DecideVolume() const noexcept { return m_decideVolume; }
    //! 決定を押してから暗転を始めるまで、決定の案内を光らせて弾ませる固定フレーム数
    [[nodiscard]] int DecideFrames() const noexcept { return std::max(m_decideFrames, 0); }
    //! 決定を押した固定フレームの決定の案内の大きさの倍率。決定の光るフレーム数で元の大きさへ戻る
    [[nodiscard]] float DecideScale() const noexcept { return m_decideScale; }

    [[nodiscard]] const std::string& CourseScene() const noexcept { return m_courseScene; }

    //! 決定の暗転の形。コースも同じ形で同じ向きへ抜ける
    [[nodiscard]] NS::Gfx::FadeShape WipeShape() const noexcept
    {
        return NS::Gfx::FadeShape{NS::Gfx::FadeShapeKind::Wipe, m_wipeAngleDegrees, m_wipeSoftness};
    }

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

    NS_REFLECT_CLASS(TitleMenuParams, NS::Object)

private:
    // 空なら背景の画像を描かず、シーンの 3D が見える
    NS_FIELD(std::string, m_backgroundImage, "背景の画像");
    NS_FIELD(std::string, m_logoImage, "ロゴの画像") = "Assets/Textures/ui/title_logo.png";
    // 基準点は画面の割合で、画像の同じ割合の点を基準点から位置の分ずらした所に置く
    NS_FIELD(NS::Vector2, m_logoAnchor, "ロゴの基準点"){0.0f, 0.0f};
    NS_FIELD(NS::Vector2, m_logoOffset, "ロゴの位置"){110.0f, 90.0f};
    NS_FIELD(NS::Vector2, m_logoSize, "ロゴの大きさ"){860.0f, 220.0f};
    NS_FIELD(std::string, m_promptImage, "決定の案内の画像") = "Assets/Textures/ui/press_start.png";
    NS_FIELD(NS::Vector2, m_promptAnchor, "決定の案内の基準点"){0.5f, 1.0f};
    NS_FIELD(NS::Vector2, m_promptOffset, "決定の案内の位置"){0.0f, -108.0f};
    NS_FIELD(NS::Vector2, m_promptSize, "決定の案内の大きさ"){499.0f, 75.0f};
    NS_FIELD(int, m_blinkFrames, "明滅の周期フレーム数") = 96;
    NS_FIELD(float, m_blinkMinAlpha, "明滅の最も薄い不透明度") = 0.25f;
    NS_FIELD(NS::Sound*, m_decideSound, "決定の音") = nullptr;
    NS_FIELD(float, m_decideVolume, "決定の音の音量", NS::FieldRange::Unit()) = 0.7f;
    NS_FIELD(int, m_decideFrames, "決定の光るフレーム数") = 12;
    NS_FIELD(float, m_decideScale, "決定の弾む大きさの倍率") = 1.25f;
    NS_FIELD(std::string, m_courseScene, "コースのシーン") = "Scenes/stages/apricot_ruins";
    // 角度は度で、0 で左から右へ進み、正の値で上側が先に進む。ぼかしの幅は画面の幅に対する割合。
    // リザルトとゴールのワイプと既定の値をそろえ、3 つの遷移を同じ向きへ流す
    NS_FIELD(float, m_wipeAngleDegrees, "ワイプの角度") = 20.0f;
    NS_FIELD(float, m_wipeSoftness, "ワイプのぼかしの幅") = 0.08f;
    NS_FIELD(float, m_fadeOutSeconds, "決定の暗転秒") = 0.5f;
    NS_FIELD(float, m_fadeInSeconds, "コースの明転秒") = 0.35f;
};
