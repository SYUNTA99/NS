#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreRender/ScreenFade.h"

#include <algorithm>
#include <cmath>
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
    [[nodiscard]] const std::string& RetryImage() const noexcept { return m_retryImage; }
    [[nodiscard]] const NS::Vector2& RetryOffset() const noexcept { return m_retryOffset; }
    [[nodiscard]] const NS::Vector2& RetrySize() const noexcept { return m_retrySize; }
    //! 選んでいない項目の不透明度。0〜1 に収める
    [[nodiscard]] float UnselectedAlpha() const noexcept
    {
        if (std::isnan(m_unselectedAlpha))
        {
            return 1.0f;
        }
        return std::clamp(m_unselectedAlpha, 0.0f, 1.0f);
    }
    //! 選んでいる項目の大きさの倍率
    [[nodiscard]] float SelectedScale() const noexcept
    {
        if (!NS::IsNonNegativeFinite(m_selectedScale))
        {
            return 1.0f;
        }
        return m_selectedScale;
    }
    //! 項目を選び直す左スティックの縦の傾き
    [[nodiscard]] float ChoiceStickThreshold() const noexcept { return m_choiceStickThreshold; }
    [[nodiscard]] int BlinkFrames() const noexcept { return std::max(m_blinkFrames, 0); }
    [[nodiscard]] float BlinkMinAlpha() const noexcept { return m_blinkMinAlpha; }

    [[nodiscard]] const std::string& TitleScene() const noexcept { return m_titleScene; }

    //! 決定の暗転の形。タイトルも同じ形で同じ向きへ抜ける
    [[nodiscard]] NS::FadeShape WipeShape() const noexcept
    {
        return NS::FadeShape{NS::FadeShapeKind::Wipe, m_wipeAngleDegrees, m_wipeSoftness};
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

    NS_REFLECT_CLASS(ResultBoardParams, NS::Object)

private:
    // 空なら背景の画像を描かず、シーンの 3D が見える
    NS_SHARED("背景の画像", m_backgroundImage);
    std::string m_backgroundImage;
    // 基準点は画面の割合で、画像の同じ割合の点を基準点から位置の分ずらした所に置く
    NS_SHARED("クリアの画像", m_clearImage);
    std::string m_clearImage = "Assets/Textures/ui/course_clear.png";
    NS_SHARED("クリアの基準点", m_clearAnchor);
    NS::Vector2 m_clearAnchor{0.5f, 0.0f};
    NS_SHARED("クリアの位置", m_clearOffset);
    NS::Vector2 m_clearOffset{0.0f, 250.0f};
    NS_SHARED("クリアの大きさ", m_clearSize);
    NS::Vector2 m_clearSize{1104.0f, 146.0f};
    NS_SHARED("クリアの文字の弾むフレーム数", m_clearBounceFrames);
    int m_clearBounceFrames = 18;
    NS_SHARED("クリアの文字の出始めの倍率", m_clearStartScale);
    float m_clearStartScale = 1.6f;
    NS_SHARED("クリアの音", m_clearSound);
    NS::Sound* m_clearSound = nullptr;
    NS_SHARED("クリアの音の音量", m_clearVolume, NS::FieldRange::Unit());
    float m_clearVolume = 0.8f;
    // 見出しと数字は記録の基準点に合わせて置き、数字は先頭の字の位置から数字の間隔ずつ右へ並べる
    NS_SHARED("時間の見出しの画像", m_timeLabelImage);
    std::string m_timeLabelImage = "Assets/Textures/ui/label_time.png";
    NS_SHARED("時間の見出しの位置", m_timeLabelOffset);
    NS::Vector2 m_timeLabelOffset{-228.0f, 526.0f};
    NS_SHARED("時間の見出しの大きさ", m_timeLabelSize);
    NS::Vector2 m_timeLabelSize{225.0f, 85.0f};
    NS_SHARED("時間の数字の位置", m_timeDigitsOffset);
    NS::Vector2 m_timeDigitsOffset{36.0f, 520.0f};
    NS_SHARED("ミスの見出しの画像", m_missLabelImage);
    std::string m_missLabelImage = "Assets/Textures/ui/label_miss.png";
    NS_SHARED("ミスの見出しの位置", m_missLabelOffset);
    NS::Vector2 m_missLabelOffset{-234.0f, 674.0f};
    NS_SHARED("ミスの見出しの大きさ", m_missLabelSize);
    NS::Vector2 m_missLabelSize{211.0f, 87.0f};
    NS_SHARED("ミスの数字の位置", m_missDigitsOffset);
    NS::Vector2 m_missDigitsOffset{36.0f, 670.0f};
    NS_SHARED("数字の画像", m_digitsImage);
    std::string m_digitsImage = "Assets/Textures/ui/digits.png";
    NS_SHARED("記録の基準点", m_recordAnchor);
    NS::Vector2 m_recordAnchor{0.5f, 0.0f};
    NS_SHARED("数字の大きさ", m_digitSize);
    NS::Vector2 m_digitSize{72.0f, 96.0f};
    NS_SHARED("数字の間隔", m_digitAdvance);
    float m_digitAdvance = 72.0f;
    NS_SHARED("時間の数え上げのフレーム数", m_countFrames);
    int m_countFrames = 60;
    NS_SHARED("数え上げの音を刻むフレーム数", m_tickFrames);
    int m_tickFrames = 4;
    NS_SHARED("数え上げの音", m_tickSound);
    NS::Sound* m_tickSound = nullptr;
    NS_SHARED("数え上げの音の音量", m_tickVolume, NS::FieldRange::Unit());
    float m_tickVolume = 1.0f;
    NS_SHARED("ミスを出すまでの待ちのフレーム数", m_missDelayFrames);
    int m_missDelayFrames = 15;
    NS_SHARED("決定の案内を出すまでの待ちのフレーム数", m_promptDelayFrames);
    int m_promptDelayFrames = 15;
    NS_SHARED("決定の案内の画像", m_promptImage);
    std::string m_promptImage = "Assets/Textures/ui/back_to_title.png";
    NS_SHARED("決定の案内の基準点", m_promptAnchor);
    NS::Vector2 m_promptAnchor{0.5f, 1.0f};
    NS_SHARED("決定の案内の位置", m_promptOffset);
    NS::Vector2 m_promptOffset{0.0f, -108.0f};
    NS_SHARED("決定の案内の大きさ", m_promptSize);
    NS::Vector2 m_promptSize{564.0f, 75.0f};
    // もう一度は決定の案内 (タイトルへ戻る) の上に、同じ基準点で置く
    NS_SHARED("もう一度の画像", m_retryImage);
    std::string m_retryImage = "Assets/Textures/ui/retry.png";
    NS_SHARED("もう一度の位置", m_retryOffset);
    NS::Vector2 m_retryOffset{0.0f, -200.0f};
    NS_SHARED("もう一度の大きさ", m_retrySize);
    NS::Vector2 m_retrySize{252.0f, 74.0f};
    NS_SHARED("選んでいない項目の不透明度", m_unselectedAlpha);
    float m_unselectedAlpha = 0.35f;
    NS_SHARED("選んでいる項目の倍率", m_selectedScale);
    float m_selectedScale = 1.15f;
    NS_SHARED("項目を選び直すスティックの傾き", m_choiceStickThreshold);
    float m_choiceStickThreshold = 0.5f;
    NS_SHARED("明滅の周期フレーム数", m_blinkFrames);
    int m_blinkFrames = 96;
    NS_SHARED("明滅の最も薄い不透明度", m_blinkMinAlpha);
    float m_blinkMinAlpha = 0.25f;
    NS_SHARED("タイトルのシーン", m_titleScene);
    std::string m_titleScene = "title";
    // 角度は度で、0 で左から右へ進み、正の値で上側が先に進む。ぼかしの幅は画面の幅に対する割合。
    // タイトルとゴールのワイプと既定の値をそろえ、3 つの遷移を同じ向きへ流す
    NS_SHARED("ワイプの角度", m_wipeAngleDegrees);
    float m_wipeAngleDegrees = 20.0f;
    NS_SHARED("ワイプのぼかしの幅", m_wipeSoftness);
    float m_wipeSoftness = 0.08f;
    NS_SHARED("決定の暗転秒", m_fadeOutSeconds);
    float m_fadeOutSeconds = 0.5f;
    NS_SHARED("タイトルの明転秒", m_fadeInSeconds);
    float m_fadeInSeconds = 0.5f;
};
