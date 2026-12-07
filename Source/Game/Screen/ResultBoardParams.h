#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/Gfx/Render/ScreenFade.h"

#include <algorithm>
#include <string>

//! リザルトの画面に並べる画像と数字の置き方と、決定で戻るシーン。位置と大きさは高さ 1080 の基準の画面の単位
class ResultBoardParams : public NS::Object
{
public:
    //! 演出のフレーム数の上限 (60 fps で 10 分)。4 つを足しても int に収まる
    static constexpr int MAX_FRAMES = 36000;

    [[nodiscard]] const std::string& BackgroundImage() const noexcept { return m_backgroundImage; }

    [[nodiscard]] const std::string& ClearImage() const noexcept { return m_clearImage; }
    [[nodiscard]] const NS::Vector2& ClearAnchor() const noexcept { return m_clearAnchor; }
    [[nodiscard]] const NS::Vector2& ClearOffset() const noexcept { return m_clearOffset; }
    [[nodiscard]] const NS::Vector2& ClearSize() const noexcept { return m_clearSize; }
    //! クリアの文字が出始めの倍率から元の大きさへ戻るまでの固定フレーム数
    [[nodiscard]] int ClearBounceFrames() const noexcept { return std::clamp(m_clearBounceFrames, 0, MAX_FRAMES); }
    [[nodiscard]] float ClearStartScale() const noexcept { return m_clearStartScale; }
    //! クリアの文字が出た固定フレームに鳴らす音
    [[nodiscard]] const NS::Sound* ClearSound() const noexcept { return m_clearSound; }
    [[nodiscard]] float ClearVolume() const noexcept { return m_clearVolume; }

    //! クリアの文字が弾み終えてから、時間が 0 から記録の値に届くまでの固定フレーム数
    [[nodiscard]] int CountFrames() const noexcept { return std::clamp(m_countFrames, 0, MAX_FRAMES); }
    //! 数え上げの間に刻みの音を鳴らす間隔の固定フレーム数。0 以下なら 1
    [[nodiscard]] int TickFrames() const noexcept { return std::max(m_tickFrames, 1); }
    [[nodiscard]] const NS::Sound* TickSound() const noexcept { return m_tickSound; }
    [[nodiscard]] float TickVolume() const noexcept { return m_tickVolume; }
    //! 時間が記録の値に届いてからミスの回数を出すまでの固定フレーム数
    [[nodiscard]] int MissDelayFrames() const noexcept { return std::clamp(m_missDelayFrames, 0, MAX_FRAMES); }
    //! ミスの回数を出してから決定の案内を出すまでの固定フレーム数
    [[nodiscard]] int PromptDelayFrames() const noexcept { return std::clamp(m_promptDelayFrames, 0, MAX_FRAMES); }

    [[nodiscard]] const std::string& TimeLabelImage() const noexcept { return m_timeLabelImage; }
    [[nodiscard]] const NS::Vector2& TimeLabelOffset() const noexcept { return m_timeLabelOffset; }
    [[nodiscard]] const NS::Vector2& TimeLabelSize() const noexcept { return m_timeLabelSize; }
    [[nodiscard]] const NS::Vector2& TimeDigitsOffset() const noexcept { return m_timeDigitsOffset; }

    [[nodiscard]] const std::string& MissLabelImage() const noexcept { return m_missLabelImage; }
    [[nodiscard]] const NS::Vector2& MissLabelOffset() const noexcept { return m_missLabelOffset; }
    [[nodiscard]] const NS::Vector2& MissLabelSize() const noexcept { return m_missLabelSize; }
    [[nodiscard]] const NS::Vector2& MissDigitsOffset() const noexcept { return m_missDigitsOffset; }

    [[nodiscard]] const std::string& DigitsImage() const noexcept { return m_digitsImage; }
    [[nodiscard]] const NS::Vector2& RecordAnchor() const noexcept { return m_recordAnchor; }
    [[nodiscard]] const NS::Vector2& DigitSize() const noexcept { return m_digitSize; }
    [[nodiscard]] float DigitAdvance() const noexcept { return m_digitAdvance; }

    [[nodiscard]] const std::string& PromptImage() const noexcept { return m_promptImage; }
    [[nodiscard]] const NS::Vector2& PromptAnchor() const noexcept { return m_promptAnchor; }
    [[nodiscard]] const NS::Vector2& PromptOffset() const noexcept { return m_promptOffset; }
    [[nodiscard]] const NS::Vector2& PromptSize() const noexcept { return m_promptSize; }
    [[nodiscard]] int BlinkFrames() const noexcept { return std::max(m_blinkFrames, 0); }
    [[nodiscard]] float BlinkMinAlpha() const noexcept { return m_blinkMinAlpha; }

    [[nodiscard]] const std::string& TitleScene() const noexcept { return m_titleScene; }

    //! 決定の暗転の形。タイトルも同じ形で同じ向きへ抜ける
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

    NS_REFLECT_BEGIN(ResultBoardParams, NS::Object)
    NS_FIELD(m_backgroundImage, "背景の画像")
    NS_FIELD(m_clearImage, "クリアの画像")
    NS_FIELD(m_clearAnchor, "クリアの基準点")
    NS_FIELD(m_clearOffset, "クリアの位置")
    NS_FIELD(m_clearSize, "クリアの大きさ")
    NS_FIELD(m_clearBounceFrames, "クリアの文字の弾むフレーム数")
    NS_FIELD(m_clearStartScale, "クリアの文字の出始めの倍率")
    NS_FIELD(m_clearSound, "クリアの音")
    NS_FIELD(m_clearVolume, "クリアの音の音量", NS::FieldRange::Unit())
    NS_FIELD(m_timeLabelImage, "時間の見出しの画像")
    NS_FIELD(m_timeLabelOffset, "時間の見出しの位置")
    NS_FIELD(m_timeLabelSize, "時間の見出しの大きさ")
    NS_FIELD(m_timeDigitsOffset, "時間の数字の位置")
    NS_FIELD(m_missLabelImage, "ミスの見出しの画像")
    NS_FIELD(m_missLabelOffset, "ミスの見出しの位置")
    NS_FIELD(m_missLabelSize, "ミスの見出しの大きさ")
    NS_FIELD(m_missDigitsOffset, "ミスの数字の位置")
    NS_FIELD(m_digitsImage, "数字の画像")
    NS_FIELD(m_recordAnchor, "記録の基準点")
    NS_FIELD(m_digitSize, "数字の大きさ")
    NS_FIELD(m_digitAdvance, "数字の間隔")
    NS_FIELD(m_countFrames, "時間の数え上げのフレーム数")
    NS_FIELD(m_tickFrames, "数え上げの音を刻むフレーム数")
    NS_FIELD(m_tickSound, "数え上げの音")
    NS_FIELD(m_tickVolume, "数え上げの音の音量", NS::FieldRange::Unit())
    NS_FIELD(m_missDelayFrames, "ミスを出すまでの待ちのフレーム数")
    NS_FIELD(m_promptDelayFrames, "決定の案内を出すまでの待ちのフレーム数")
    NS_FIELD(m_promptImage, "決定の案内の画像")
    NS_FIELD(m_promptAnchor, "決定の案内の基準点")
    NS_FIELD(m_promptOffset, "決定の案内の位置")
    NS_FIELD(m_promptSize, "決定の案内の大きさ")
    NS_FIELD(m_blinkFrames, "明滅の周期フレーム数")
    NS_FIELD(m_blinkMinAlpha, "明滅の最も薄い不透明度")
    NS_FIELD(m_titleScene, "タイトルのシーン")
    NS_FIELD(m_wipeAngleDegrees, "ワイプの角度")
    NS_FIELD(m_wipeSoftness, "ワイプのぼかしの幅")
    NS_FIELD(m_fadeOutSeconds, "決定の暗転秒")
    NS_FIELD(m_fadeInSeconds, "タイトルの明転秒")
    NS_REFLECT_END()

private:
    // 空なら背景の画像を描かず、シーンの 3D が見える
    std::string m_backgroundImage;
    // 基準点は画面の割合で、画像の同じ割合の点を基準点から位置の分ずらした所に置く
    std::string m_clearImage = "Assets/Textures/ui/course_clear.png";
    NS::Vector2 m_clearAnchor{0.5f, 0.0f};
    NS::Vector2 m_clearOffset{0.0f, 250.0f};
    NS::Vector2 m_clearSize{1104.0f, 146.0f};
    int m_clearBounceFrames = 18;
    float m_clearStartScale = 1.6f;
    NS::Sound* m_clearSound = nullptr;
    float m_clearVolume = 0.8f;
    // 見出しと数字は記録の基準点に合わせて置き、数字は先頭の字の位置から数字の間隔ずつ右へ並べる
    std::string m_timeLabelImage = "Assets/Textures/ui/label_time.png";
    NS::Vector2 m_timeLabelOffset{-228.0f, 526.0f};
    NS::Vector2 m_timeLabelSize{225.0f, 85.0f};
    NS::Vector2 m_timeDigitsOffset{36.0f, 520.0f};
    std::string m_missLabelImage = "Assets/Textures/ui/label_miss.png";
    NS::Vector2 m_missLabelOffset{-234.0f, 674.0f};
    NS::Vector2 m_missLabelSize{211.0f, 87.0f};
    NS::Vector2 m_missDigitsOffset{36.0f, 670.0f};
    std::string m_digitsImage = "Assets/Textures/ui/digits.png";
    NS::Vector2 m_recordAnchor{0.5f, 0.0f};
    NS::Vector2 m_digitSize{72.0f, 96.0f};
    float m_digitAdvance = 72.0f;
    int m_countFrames = 60;
    int m_tickFrames = 4;
    NS::Sound* m_tickSound = nullptr;
    float m_tickVolume = 1.0f;
    int m_missDelayFrames = 15;
    int m_promptDelayFrames = 15;
    std::string m_promptImage = "Assets/Textures/ui/back_to_title.png";
    NS::Vector2 m_promptAnchor{0.5f, 1.0f};
    NS::Vector2 m_promptOffset{0.0f, -108.0f};
    NS::Vector2 m_promptSize{564.0f, 75.0f};
    int m_blinkFrames = 96;
    float m_blinkMinAlpha = 0.25f;
    std::string m_titleScene = "title";
    // 角度は度で、0 で左から右へ進み、正の値で上側が先に進む。ぼかしの幅は画面の幅に対する割合。
    // タイトルとゴールのワイプと既定の値をそろえ、3 つの遷移を同じ向きへ流す
    float m_wipeAngleDegrees = 20.0f;
    float m_wipeSoftness = 0.08f;
    float m_fadeOutSeconds = 0.5f;
    float m_fadeInSeconds = 0.5f;
};
