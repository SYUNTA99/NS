#pragma once

#include "NSlib/CoreObject/Reflection/Curve.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"

#include <string_view>
#include <memory>

// 曲線の横軸は項目が始まったフレームを 0 にしたフレーム数

namespace NS
{
    class ActionItemRun;
    struct ActionItemStart;
}

struct HitShapeInfo
{
    std::string_view typeName = "Shape";
    std::string_view label = "描く形";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitShapeInfo)
    NS_FIELD(NS::Curve, along, "突進の向きの倍率"){};
    NS_FIELD(NS::Curve, height, "高さの倍率"){};
    NS_FIELD(NS::Curve, side, "横の倍率"){};

};

struct HitBodyShakeInfo
{
    std::string_view typeName = "BodyShake";
    std::string_view label = "横揺れ";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitBodyShakeInfo)
    NS_FIELD(float, amplitudePixels, "振れ幅のピクセル") = 10.0f;
    NS_FIELD(int, flipFrames, "左右を入れ替えるフレーム数") = 1;
    NS_FIELD(float, amplitudeSpread, "振れ幅のばらつき") = 0.3f;

};

struct HitBodyTremorInfo
{
    std::string_view typeName = "BodyTremor";
    std::string_view label = "衝撃の震え";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitBodyTremorInfo)
    NS_FIELD(float, amplitudePixels, "振れ幅のピクセル") = 3.0f;
    //! 渡した位置から体の一番遠い所へ届くまでのフレーム数
    NS_FIELD(int, reachFrames, "裏まで届くフレーム数") = 6;
    NS_FIELD(float, radiusRatio, "体の半径に対する振れ幅の割合") = 0.0f;
    NS_FIELD(float, referenceHeight, "ピクセルを数える画面の高さ") = 720.0f;

};

//! 画面を、演出を始めた位置へ向かう画面の向きへ沈めて震わせる
struct HitCameraSinkInfo
{
    std::string_view typeName = "CameraSink";
    std::string_view label = "沈む揺れ";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitCameraSinkInfo)
    NS_FIELD(float, bottomPixels, "底の深さのピクセル") = 9.0f;
    NS_FIELD(int, sinkFrames, "沈むフレーム数") = 2;
    NS_FIELD(float, tremblePixels, "震えの大きさ") = 5.0f;
    NS_FIELD(int, trembleFrames, "震えのフレーム数") = 6;
    NS_FIELD(int, tremblePeriodFrames, "震えの 1 往復") = 2;
    NS_FIELD(float, overshootRatio, "行き過ぎの割合") = 0.5f;
    NS_FIELD(int, bouncePeriodFrames, "跳ね返りの 1 往復") = 8;
    NS_FIELD(float, referenceHeightPixels, "ピクセルを数える画面の高さ") = 1080.0f;
    //! 演出を始めた位置への向きを画面へ映した長さがこれ以下なら、画面の下へ沈める
    NS_FIELD(float, minScreenShare, "画面の向きの長さの下限") = 0.5f;

};

//! 同じ所有者が先に始めた沈む揺れを跳ね返す
struct HitCameraSinkReleaseInfo
{
    std::string_view typeName = "CameraSinkRelease";
    std::string_view label = "沈みを戻す";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;
};

struct HitCameraStrainInfo
{
    std::string_view typeName = "CameraStrain";
    std::string_view label = "衝突の歪み";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitCameraStrainInfo)
    NS_FIELD(float, pushMeters, "押し込みの距離") = -0.8f;
    NS_FIELD(float, peakZoom, "最大の時の寄りの倍率") = 1.0f;
    NS_FIELD(int, delayFrames, "始めるまでのフレーム数") = 3;
    NS_FIELD(float, onsetStrain, "発生の量") = 0.5f;
    NS_FIELD(int, deepenFrames, "深まるフレーム数") = 5;
    NS_FIELD(int, holdFrames, "最大で止まるフレーム数") = 4;
    //! 止まった後に元へ戻るフレーム数
    NS_FIELD(int, restoreFrames, "戻るフレーム数") = 8;
    NS_FIELD(int, springPeriodFrames, "ばねの 1 往復のフレーム数") = 14;
    NS_FIELD(float, springDamping, "ばねの減衰") = 0.35f;
    NS_FIELD(float, sinkMeters, "沈む距離") = 0.35f;
    NS_FIELD(float, tiltDegrees, "のけぞる角度") = 6.0f;
    NS_FIELD(float, tremorDegrees, "荷重の震えの角度") = 0.5f;
    NS_FIELD(int, tremorPeriodFrames, "荷重の震えの 1 往復のフレーム数") = 3;

};

//! 同じ所有者が先に始めた衝突の歪みを、項目の長さのフレーム数で最大まで進める
struct HitCameraStrainPeakInfo
{
    std::string_view typeName = "CameraStrainPeak";
    std::string_view label = "歪みを最大まで進める";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;
};

//! 同じ所有者が先に始めた衝突の歪みを、項目の長さのフレーム数で戻して終える
struct HitCameraStrainReleaseInfo
{
    std::string_view typeName = "CameraStrainRelease";
    std::string_view label = "歪みを戻す";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitCameraStrainReleaseInfo)
    NS_FIELD(float, overshootRatio, "行き過ぎの割合") = 0.4f;
    NS_FIELD(int, periodFrames, "1 往復のフレーム数") = 10;

};

struct HitZoomRollInfo
{
    std::string_view typeName = "ZoomRoll";
    std::string_view label = "寄りと傾き";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitZoomRollInfo)
    NS_FIELD(float, zoom, "寄りの倍率") = 1.15f;
    NS_FIELD(float, rollDegrees, "傾き") = 3.0f;
    NS_FIELD(int, returnFrames, "戻すフレーム数") = 6;
    NS_FIELD(int, delayFrames, "始めるまでのフレーム数") = 0;

};

//! カメラの位置と注視点を、相手へ向かう水平の向きへ曲線の距離だけずらす
struct HitCameraLurchInfo
{
    std::string_view typeName = "CameraLurch";
    std::string_view label = "つんのめり";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitCameraLurchInfo)
    NS_FIELD(NS::Curve, distance, "ずらす距離"){};

};

//! カメラの位置と注視点を、相手から離れる向きの画面方向へ曲線の距離だけずらす
struct HitCameraAwaySwayInfo
{
    std::string_view typeName = "CameraAwaySway";
    std::string_view label = "離れる向きの揺れ";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitCameraAwaySwayInfo)
    NS_FIELD(NS::Curve, distance, "ずらす距離"){};
    NS_FIELD(float, minScreenShare, "画面の向きの長さの下限") = 0.2f;

};

//! 床の波用カスタム定数バッファ (Shaders/Game/SurfaceHooks.hlsli の GroundWaveCB : register(b5))
inline constexpr NS::uint GROUND_WAVE_CONSTANT_SLOT = 5;

struct alignas(16) GroundWaveCB
{
    float centerX = 0.0f;
    float centerZ = 0.0f;
    float radius = 0.0f;
    float strength = 0.0f;
};
static_assert(sizeof(GroundWaveCB) == 16, "GroundWaveCB は GroundWaveCB (HLSL) と同じ 16 バイト");
static_assert(alignof(GroundWaveCB) == 16, "GroundWaveCB は 16 バイト境界");

//! 渡した位置の真下から、上を向いた面へ光の輪を広げる
struct HitGroundWaveInfo
{
    std::string_view typeName = "GroundWave";
    std::string_view label = "床の波";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitGroundWaveInfo)
    NS_FIELD(NS::Curve, radius, "半径"){};
    NS_FIELD(NS::Curve, strength, "強さ"){};

};

struct HitOthersStopInfo
{
    std::string_view typeName = "OthersStop";
    std::string_view label = "持ち主以外の止め";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;
};
