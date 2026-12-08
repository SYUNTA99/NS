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
    NS_SHARED("突進の向きの倍率", along);
    NS::Curve along{};
    NS_SHARED("高さの倍率", height);
    NS::Curve height{};
    NS_SHARED("横の倍率", side);
    NS::Curve side{};

};

struct HitBodyShakeInfo
{
    std::string_view typeName = "BodyShake";
    std::string_view label = "横揺れ";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitBodyShakeInfo)
    NS_SHARED("振れ幅のピクセル", amplitudePixels);
    float amplitudePixels = 10.0f;
    NS_SHARED("左右を入れ替えるフレーム数", flipFrames);
    int flipFrames = 1;
    NS_SHARED("振れ幅のばらつき", amplitudeSpread);
    float amplitudeSpread = 0.3f;

};

struct HitBodyTremorInfo
{
    std::string_view typeName = "BodyTremor";
    std::string_view label = "衝撃の震え";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitBodyTremorInfo)
    NS_SHARED("振れ幅のピクセル", amplitudePixels);
    float amplitudePixels = 3.0f;
    //! 渡した位置から体の一番遠い所へ届くまでのフレーム数
    NS_SHARED("裏まで届くフレーム数", reachFrames);
    int reachFrames = 6;
    NS_SHARED("体の半径に対する振れ幅の割合", radiusRatio);
    float radiusRatio = 0.0f;
    NS_SHARED("ピクセルを数える画面の高さ", referenceHeight);
    float referenceHeight = 720.0f;

};

//! 画面を、演出を始めた位置へ向かう画面の向きへ沈めて震わせる
struct HitCameraSinkInfo
{
    std::string_view typeName = "CameraSink";
    std::string_view label = "沈む揺れ";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitCameraSinkInfo)
    NS_SHARED("底の深さのピクセル", bottomPixels);
    float bottomPixels = 9.0f;
    NS_SHARED("沈むフレーム数", sinkFrames);
    int sinkFrames = 2;
    NS_SHARED("震えの大きさ", tremblePixels);
    float tremblePixels = 5.0f;
    NS_SHARED("震えのフレーム数", trembleFrames);
    int trembleFrames = 6;
    NS_SHARED("震えの 1 往復", tremblePeriodFrames);
    int tremblePeriodFrames = 2;
    NS_SHARED("行き過ぎの割合", overshootRatio);
    float overshootRatio = 0.5f;
    NS_SHARED("跳ね返りの 1 往復", bouncePeriodFrames);
    int bouncePeriodFrames = 8;
    NS_SHARED("ピクセルを数える画面の高さ", referenceHeightPixels);
    float referenceHeightPixels = 1080.0f;
    //! 演出を始めた位置への向きを画面へ映した長さがこれ以下なら、画面の下へ沈める
    NS_SHARED("画面の向きの長さの下限", minScreenShare);
    float minScreenShare = 0.5f;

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
    NS_SHARED("押し込みの距離", pushMeters);
    float pushMeters = -0.8f;
    NS_SHARED("最大の時の寄りの倍率", peakZoom);
    float peakZoom = 1.0f;
    NS_SHARED("始めるまでのフレーム数", delayFrames);
    int delayFrames = 3;
    NS_SHARED("発生の量", onsetStrain);
    float onsetStrain = 0.5f;
    NS_SHARED("深まるフレーム数", deepenFrames);
    int deepenFrames = 5;
    NS_SHARED("最大で止まるフレーム数", holdFrames);
    int holdFrames = 4;
    //! 止まった後に元へ戻るフレーム数
    NS_SHARED("戻るフレーム数", restoreFrames);
    int restoreFrames = 8;
    NS_SHARED("ばねの 1 往復のフレーム数", springPeriodFrames);
    int springPeriodFrames = 14;
    NS_SHARED("ばねの減衰", springDamping);
    float springDamping = 0.35f;
    NS_SHARED("沈む距離", sinkMeters);
    float sinkMeters = 0.35f;
    NS_SHARED("のけぞる角度", tiltDegrees);
    float tiltDegrees = 6.0f;
    NS_SHARED("荷重の震えの角度", tremorDegrees);
    float tremorDegrees = 0.5f;
    NS_SHARED("荷重の震えの 1 往復のフレーム数", tremorPeriodFrames);
    int tremorPeriodFrames = 3;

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
    NS_SHARED("行き過ぎの割合", overshootRatio);
    float overshootRatio = 0.4f;
    NS_SHARED("1 往復のフレーム数", periodFrames);
    int periodFrames = 10;

};

struct HitZoomRollInfo
{
    std::string_view typeName = "ZoomRoll";
    std::string_view label = "寄りと傾き";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitZoomRollInfo)
    NS_SHARED("寄りの倍率", zoom);
    float zoom = 1.15f;
    NS_SHARED("傾き", rollDegrees);
    float rollDegrees = 3.0f;
    NS_SHARED("戻すフレーム数", returnFrames);
    int returnFrames = 6;
    NS_SHARED("始めるまでのフレーム数", delayFrames);
    int delayFrames = 0;

};

//! カメラの位置と注視点を、相手へ向かう水平の向きへ曲線の距離だけずらす
struct HitCameraLurchInfo
{
    std::string_view typeName = "CameraLurch";
    std::string_view label = "つんのめり";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitCameraLurchInfo)
    NS_SHARED("ずらす距離", distance);
    NS::Curve distance{};

};

//! カメラの位置と注視点を、相手から離れる向きの画面方向へ曲線の距離だけずらす
struct HitCameraAwaySwayInfo
{
    std::string_view typeName = "CameraAwaySway";
    std::string_view label = "離れる向きの揺れ";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

    NS_REFLECT_VALUE(HitCameraAwaySwayInfo)
    NS_SHARED("ずらす距離", distance);
    NS::Curve distance{};
    NS_SHARED("画面の向きの長さの下限", minScreenShare);
    float minScreenShare = 0.2f;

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
    NS_SHARED("半径", radius);
    NS::Curve radius{};
    NS_SHARED("強さ", strength);
    NS::Curve strength{};

};

struct HitOthersStopInfo
{
    std::string_view typeName = "OthersStop";
    std::string_view label = "持ち主以外の止め";

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;
};
