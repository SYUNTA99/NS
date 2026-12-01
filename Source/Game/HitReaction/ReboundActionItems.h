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

namespace GL
{
    namespace Level
    {
        struct HitShapeInfo
        {
            std::string_view typeName = "Shape";
            std::string_view label = "描く形";

            [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

            NS::Curve along{};
            NS::Curve height{};
            NS::Curve side{};

            NS_REFLECT_BEGIN(HitShapeInfo, void)
            NS_FIELD(along, "突進の向きの倍率")
            NS_FIELD(height, "高さの倍率")
            NS_FIELD(side, "横の倍率")
            NS_REFLECT_END_VALUE()
        };

        struct HitBodyShakeInfo
        {
            std::string_view typeName = "BodyShake";
            std::string_view label = "横揺れ";

            [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

            float amplitudePixels = 10.0f;
            int flipFrames = 1;
            float amplitudeSpread = 0.3f;

            NS_REFLECT_BEGIN(HitBodyShakeInfo, void)
            NS_FIELD(amplitudePixels, "振れ幅のピクセル")
            NS_FIELD(flipFrames, "左右を入れ替えるフレーム数")
            NS_FIELD(amplitudeSpread, "振れ幅のばらつき")
            NS_REFLECT_END_VALUE()
        };

        struct HitBodyTremorInfo
        {
            std::string_view typeName = "BodyTremor";
            std::string_view label = "衝撃の震え";

            [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

            float amplitudePixels = 3.0f;
            //! 渡した位置から体の一番遠い所へ届くまでのフレーム数
            int reachFrames = 6;
            float radiusRatio = 0.0f;
            float referenceHeight = 720.0f;

            NS_REFLECT_BEGIN(HitBodyTremorInfo, void)
            NS_FIELD(amplitudePixels, "振れ幅のピクセル")
            NS_FIELD(reachFrames, "裏まで届くフレーム数")
            NS_FIELD(radiusRatio, "体の半径に対する振れ幅の割合")
            NS_FIELD(referenceHeight, "ピクセルを数える画面の高さ")
            NS_REFLECT_END_VALUE()
        };

        //! 画面を、演出を始めた位置へ向かう画面の向きへ沈めて震わせる
        struct HitCameraSinkInfo
        {
            std::string_view typeName = "CameraSink";
            std::string_view label = "沈む揺れ";

            [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

            float bottomPixels = 9.0f;
            int sinkFrames = 2;
            float tremblePixels = 5.0f;
            int trembleFrames = 6;
            int tremblePeriodFrames = 2;
            float overshootRatio = 0.5f;
            int bouncePeriodFrames = 8;
            float referenceHeightPixels = 1080.0f;
            //! 演出を始めた位置への向きを画面へ映した長さがこれ以下なら、画面の下へ沈める
            float minScreenShare = 0.5f;

            NS_REFLECT_BEGIN(HitCameraSinkInfo, void)
            NS_FIELD(bottomPixels, "底の深さのピクセル")
            NS_FIELD(sinkFrames, "沈むフレーム数")
            NS_FIELD(tremblePixels, "震えの大きさ")
            NS_FIELD(trembleFrames, "震えのフレーム数")
            NS_FIELD(tremblePeriodFrames, "震えの 1 往復")
            NS_FIELD(overshootRatio, "行き過ぎの割合")
            NS_FIELD(bouncePeriodFrames, "跳ね返りの 1 往復")
            NS_FIELD(referenceHeightPixels, "ピクセルを数える画面の高さ")
            NS_FIELD(minScreenShare, "画面の向きの長さの下限")
            NS_REFLECT_END_VALUE()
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

            float pushMeters = -0.8f;
            float peakZoom = 1.0f;
            int delayFrames = 3;
            float onsetStrain = 0.5f;
            int deepenFrames = 5;
            int holdFrames = 4;
            //! 止まった後に元へ戻るフレーム数
            int restoreFrames = 8;
            int springPeriodFrames = 14;
            float springDamping = 0.35f;
            float sinkMeters = 0.35f;
            float tiltDegrees = 6.0f;
            float tremorDegrees = 0.5f;
            int tremorPeriodFrames = 3;

            NS_REFLECT_BEGIN(HitCameraStrainInfo, void)
            NS_FIELD(pushMeters, "押し込みの距離")
            NS_FIELD(peakZoom, "最大の時の寄りの倍率")
            NS_FIELD(delayFrames, "始めるまでのフレーム数")
            NS_FIELD(onsetStrain, "発生の量")
            NS_FIELD(deepenFrames, "深まるフレーム数")
            NS_FIELD(holdFrames, "最大で止まるフレーム数")
            NS_FIELD(restoreFrames, "戻るフレーム数")
            NS_FIELD(springPeriodFrames, "ばねの 1 往復のフレーム数")
            NS_FIELD(springDamping, "ばねの減衰")
            NS_FIELD(sinkMeters, "沈む距離")
            NS_FIELD(tiltDegrees, "のけぞる角度")
            NS_FIELD(tremorDegrees, "荷重の震えの角度")
            NS_FIELD(tremorPeriodFrames, "荷重の震えの 1 往復のフレーム数")
            NS_REFLECT_END_VALUE()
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

            float overshootRatio = 0.4f;
            int periodFrames = 10;

            NS_REFLECT_BEGIN(HitCameraStrainReleaseInfo, void)
            NS_FIELD(overshootRatio, "行き過ぎの割合")
            NS_FIELD(periodFrames, "1 往復のフレーム数")
            NS_REFLECT_END_VALUE()
        };

        struct HitZoomRollInfo
        {
            std::string_view typeName = "ZoomRoll";
            std::string_view label = "寄りと傾き";

            [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

            float zoom = 1.15f;
            float rollDegrees = 3.0f;
            int returnFrames = 6;
            int delayFrames = 0;

            NS_REFLECT_BEGIN(HitZoomRollInfo, void)
            NS_FIELD(zoom, "寄りの倍率")
            NS_FIELD(rollDegrees, "傾き")
            NS_FIELD(returnFrames, "戻すフレーム数")
            NS_FIELD(delayFrames, "始めるまでのフレーム数")
            NS_REFLECT_END_VALUE()
        };

        //! カメラの位置と注視点を、相手へ向かう水平の向きへ曲線の距離だけずらす
        struct HitCameraLurchInfo
        {
            std::string_view typeName = "CameraLurch";
            std::string_view label = "つんのめり";

            [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

            NS::Curve distance{};

            NS_REFLECT_BEGIN(HitCameraLurchInfo, void)
            NS_FIELD(distance, "ずらす距離")
            NS_REFLECT_END_VALUE()
        };

        //! カメラの位置と注視点を、相手から離れる向きの画面方向へ曲線の距離だけずらす
        struct HitCameraAwaySwayInfo
        {
            std::string_view typeName = "CameraAwaySway";
            std::string_view label = "離れる向きの揺れ";

            [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

            NS::Curve distance{};
            float minScreenShare = 0.2f;

            NS_REFLECT_BEGIN(HitCameraAwaySwayInfo, void)
            NS_FIELD(distance, "ずらす距離")
            NS_FIELD(minScreenShare, "画面の向きの長さの下限")
            NS_REFLECT_END_VALUE()
        };

        //! 渡した位置の真下から、上を向いた面へ光の輪を広げる
        struct HitGroundWaveInfo
        {
            std::string_view typeName = "GroundWave";
            std::string_view label = "床の波";

            [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

            NS::Curve radius{};
            NS::Curve strength{};

            NS_REFLECT_BEGIN(HitGroundWaveInfo, void)
            NS_FIELD(radius, "半径")
            NS_FIELD(strength, "強さ")
            NS_REFLECT_END_VALUE()
        };

        struct HitOthersStopInfo
        {
            std::string_view typeName = "OthersStop";
            std::string_view label = "持ち主以外の止め";

            [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;
        };
    }
}
