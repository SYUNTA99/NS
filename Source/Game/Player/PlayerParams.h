#pragma once

#include "Game/Player/PlayerStatus.h"
#include "NSlib/CoreObject/Object.h"

#include <algorithm>
#include <cmath>
#include <iterator>

class PlayerActor;

class PlayerParams : public NS::Object
{
public:
    PlayerParams() noexcept;

    [[nodiscard]] int MaxHealth() const noexcept { return std::max(m_maxHealth, 1); }
    //! スティックの倒しがこの値未満なら入力なしとして扱う
    [[nodiscard]] float StickDeadzone() const noexcept { return m_stickDeadzone; }
    [[nodiscard]] float MaxSlopeRadians() const noexcept
    {
        return NS::ToRadians(NS::Degrees{m_maxSlopeDegrees}).value;
    }
    //! フィールド「反動で面から離れる間の登れる坂の上限」をラジアンにした値
    [[nodiscard]] float ReboundLeaveMaxSlopeRadians() const noexcept
    {
        return NS::ToRadians(NS::Degrees{m_reboundLeaveMaxSlopeDegrees}).value;
    }

    //! フィールド「反動が面から離れる角度の下限」をラジアンにした値
    [[nodiscard]] float ReboundMinLeaveRadians() const noexcept
    {
        return NS::ToRadians(NS::Degrees{m_reboundMinLeaveDegrees}).value;
    }
    //! 連続の成功の数 chain の段階の、押しの後に止めるフレーム数
    [[nodiscard]] int ReboundPressStopFramesAt(int chain) const noexcept
    {
        return ReboundFunc::PickByChainStage(
            chain, m_reboundPressStopFrames, m_reboundPressStopFramesSecond, m_reboundPressStopFramesThird);
    }
    //! 連続の成功の数 chain の段階の、残像の不透明度に掛ける倍率
    [[nodiscard]] float ReboundGhostScaleAt(int chain) const noexcept
    {
        return ReboundFunc::PickByChainStage(
            chain, m_reboundChainGhostScaleFirst, m_reboundChainGhostScaleSecond, m_reboundChainGhostScaleThird);
    }
    //! 連続の成功の数 chain の段階の、反発速度の上限
    [[nodiscard]] float ReboundMaxSpeedAt(int chain) const noexcept
    {
        return ReboundFunc::PickByChainStage(chain, m_reboundMaxSpeed, m_reboundMaxSpeedSecond, m_reboundMaxSpeedThird);
    }
    //! 入力方向への水平速度成分がこの値未満ならブレーキに入る
    [[nodiscard]] float BrakeThreshold() const noexcept { return m_brakeThreshold; }
    [[nodiscard]] float GravityAt(float verticalVelocity) const noexcept
    {
        float strength = m_gravityDown;
        if (verticalVelocity > 0.0f)
        {
            strength = m_gravityUp;
        }
        if (std::abs(verticalVelocity) < m_apexHangVy)
        {
            strength *= m_apexHangScale;
        }
        return strength;
    }

    NS_REFLECT_CLASS(PlayerParams, NS::Object)

private:
    friend class ::PlayerActor;
    NS_GROUP("体力");
    NS_SHARED("体力", m_maxHealth);
    int m_maxHealth = 8;
    NS_GROUP("ジャンプ");
    NS_SHARED("ジャンプ初速", m_jumpImpulse);
    float m_jumpImpulse = 12.0f;
    NS_SHARED("上昇重力", m_gravityUp);
    float m_gravityUp = -25.0f;
    NS_SHARED("下降重力", m_gravityDown);
    float m_gravityDown = -35.0f;
    NS_SHARED("頂点滞空 Vy", m_apexHangVy);
    float m_apexHangVy = 1.0f;
    NS_SHARED("頂点滞空倍率", m_apexHangScale);
    float m_apexHangScale = 0.5f;
    NS_SHARED("ジャンプ離し倍率", m_jumpReleaseScale);
    float m_jumpReleaseScale = 0.6f;
    NS_SHARED("コヨーテのフレーム数", m_coyoteFrames);
    int m_coyoteFrames = 1;
    NS_SHARED("先行入力のフレーム数", m_jumpBufferFrames);
    int m_jumpBufferFrames = 15;
    NS_SHARED("着地演出の最短の間隔", m_landActionMinInterval, NS::FieldRange::NonNegative());
    float m_landActionMinInterval = 0.15f;
    NS_GROUP("移動");
    NS_SHARED("歩き速度", m_walkSpeed);
    float m_walkSpeed = 4.0f;
    NS_SHARED("走行速度", m_runSpeed);
    float m_runSpeed = 8.0f;
    NS_SHARED("加速度", m_acceleration);
    float m_acceleration = 40.0f;
    NS_SHARED("空中の加速度", m_airAcceleration);
    float m_airAcceleration = 40.0f;
    NS_SHARED("曲がる時の抵抗", m_turningDrag);
    float m_turningDrag = 40.0f;
    // ダッシュと反動の後の落下で、空中の加速度と曲がる時の抵抗が 0 から全部へ戻るまでのフレーム数
    NS_SHARED("ダッシュと反動の後に空中の操作が戻るフレーム数", m_airControlReturnFrames);
    int m_airControlReturnFrames = 30;
    NS_SHARED("手を放した時の減速度", m_friction);
    float m_friction = 40.0f;
    NS_SHARED("ブレーキの減速度", m_deceleration);
    float m_deceleration = 40.0f;
    NS_SHARED("ブレーキのしきい値", m_brakeThreshold);
    float m_brakeThreshold = -0.8f;
    NS_SHARED("スティック遊び", m_stickDeadzone);
    float m_stickDeadzone = 0.3f;
    NS_SHARED("振り向きの速さ", m_turnSpeed);
    float m_turnSpeed = 970.0f;
    NS_GROUP("段と坂");
    NS_SHARED("登れる段の高さ", m_maxStepHeight);
    float m_maxStepHeight = 0.25f;
    // これより急な面は、歩いても壁と同じく遮り、反動の続きで当たっても跳ね返る
    NS_SHARED("登れる坂の上限", m_maxSlopeDegrees, NS::FieldRange{0.0f, 90.0f});
    float m_maxSlopeDegrees = 40.0f;
    NS_SHARED("反動で面から離れる間の登れる坂の上限", m_reboundLeaveMaxSlopeDegrees, NS::FieldRange{0.0f, 90.0f});
    float m_reboundLeaveMaxSlopeDegrees = 85.0f;
    NS_GROUP("エアダッシュ");
    NS_SHARED("エアダッシュの距離", m_airDashDistance, NS::FieldRange::Positive());
    float m_airDashDistance = 4.4f;
    NS_SHARED("エアダッシュのフレーム数", m_airDashFrames);
    int m_airDashFrames = 36;
    NS_SHARED("エアダッシュ後に残る速さ", m_airDashExitSpeed);
    float m_airDashExitSpeed = 8.0f;
    // 宙のダッシュの縦の速度に、フレームごとに足す下向きの加速度
    NS_SHARED("エアダッシュの重力", m_airDashGravity, NS::FieldRange::NonNegative());
    float m_airDashGravity = 0.0f;
    // 落ちた分を含む速度の当て方がこの値以上なら、ダッシュの向きが面に沿っていても反動にする
    NS_SHARED("落ちたエアダッシュが床で反動になる当て方の下限", m_airDashFallReboundMinFacing);
    float m_airDashFallReboundMinFacing = 0.7f;
    NS_GROUP("地形の反動");
    NS_SHARED("向きの表の分割数", m_reboundTableDivisions);
    int m_reboundTableDivisions = 8;
    NS_SHARED("表に傾きの段を入れる", m_reboundTableWithPitch);
    bool m_reboundTableWithPitch = true;
    NS_SHARED("返る速さのダッシュの速さに対する倍率", m_terrainReboundSpeedScale);
    float m_terrainReboundSpeedScale = 1.49f;
    // エアダッシュで当てた時、ダッシュの速さを超えた分の勢いに掛けて、反発速度に足す
    NS_SHARED("当たった速さを返る速さにする倍率", m_reboundImpactSpeedScale, NS::FieldRange::NonNegative());
    float m_reboundImpactSpeedScale = 1.0f;
    NS_SHARED("返る速さの上限", m_reboundMaxSpeed, NS::FieldRange::NonNegative());
    float m_reboundMaxSpeed = 22.0f;
    NS_SHARED("2 回目の返る速さの上限", m_reboundMaxSpeedSecond, NS::FieldRange::NonNegative());
    float m_reboundMaxSpeedSecond = 26.0f;
    NS_SHARED("3 回目からの返る速さの上限", m_reboundMaxSpeedThird, NS::FieldRange::NonNegative());
    float m_reboundMaxSpeedThird = 30.0f;
    // ヒットストップ中の押しで飛び出してから着地するまでは、エアダッシュの状態でなくても、この速さ以上で当たれば反動にする
    NS_SHARED("反動の勢いで当たって反動になる速さの下限", m_reboundMomentumMinSpeed, NS::FieldRange::NonNegative());
    float m_reboundMomentumMinSpeed = 16.0f;
    NS_SHARED("画面で同じに見える角度の差", m_reboundScreenTieDegrees, NS::FieldRange::NonNegative());
    float m_reboundScreenTieDegrees = 10.0f;
    NS_SHARED("奥と手前の上限の余裕の角度", m_reboundDepthSlackDegrees);
    float m_reboundDepthSlackDegrees = 10.0f;
    // 反発方向を画面の右と上へ映した長さがこれより短いと、入力と合ったとみなさずに入力の側へ曲げる
    NS_SHARED("合ったとみなす、画面に映る長さの下限", m_reboundMatchVisibleLength, NS::FieldRange::NonNegative());
    float m_reboundMatchVisibleLength = 0.5f;
    NS_SHARED("向きが合った時の返る速さの倍率", m_reboundMatchedSpeedScale, NS::FieldRange::Positive());
    float m_reboundMatchedSpeedScale = 1.0f;
    NS_SHARED("ずらした時の演出の強さの倍率", m_reboundShiftedEffectScale, NS::FieldRange::NonNegative());
    float m_reboundShiftedEffectScale = 0.7f;
    // 真なら反発方向を物理の反射にし、入力の向きを足して曲げる
    NS_SHARED("反動の向きを反射から決める", m_reboundUsesReflection);
    bool m_reboundUsesReflection = true;
    NS_SHARED("入力で反動を曲げる強さ", m_reboundInputStrength, NS::FieldRange{0.0f, 1.0f});
    float m_reboundInputStrength = 0.0f;
    NS_SHARED("反動が面から離れる角度の下限", m_reboundMinLeaveDegrees, NS::FieldRange{0.0f, 90.0f});
    float m_reboundMinLeaveDegrees = 15.0f;
    // 深く落ちたエアダッシュが歩ける面に当たった時の反発方向を、ダッシュの向きを面に沿わせた向きから面の法線の側へ起こす角度
    NS_SHARED("床の反動で飛び出す角度", m_floorReboundLeaveDegrees, NS::FieldRange{0.0f, 90.0f});
    float m_floorReboundLeaveDegrees = 30.0f;
    // 反射から決める時に、ヒットストップ終了後からこのフレーム数で反発方向から曲げた向きへ回す
    NS_SHARED("反動を入力の向きへ曲げ終えるフレーム数", m_reboundBendFrames);
    int m_reboundBendFrames = 7;
    NS_SHARED("反動を表の向きへそろえる角度", m_reboundSnapFullDegrees, NS::FieldRange{0.0f, 90.0f});
    float m_reboundSnapFullDegrees = 10.0f;
    NS_SHARED("反動を表の向きへ寄せ始める角度", m_reboundSnapBlendDegrees, NS::FieldRange{0.0f, 90.0f});
    float m_reboundSnapBlendDegrees = 22.5f;
    // 空中の操作のスティックを、カメラで世界へ回してから、世界の軸のこの数の向きへそろえて読む
    NS_SHARED("反動の入力を読む向きの数", m_reboundStickDivisions);
    int m_reboundStickDivisions = 16;
    NS_SHARED("反動に数える当て方の下限", m_reboundMinFacing);
    float m_reboundMinFacing = 0.2f;
    NS_SHARED("全部返ったに数える当て方の下限", m_reboundFullFacing);
    float m_reboundFullFacing = 0.9f;
    NS_SHARED("反動の止めの最短のフレーム数", m_reboundStopMinFrames);
    int m_reboundStopMinFrames = 3;
    NS_SHARED("反動の止めの上限のフレーム数", m_reboundStopMaxFrames);
    int m_reboundStopMaxFrames = 0;
    // 反射から決める時に、当たる前のこのフレーム数以内の押しを、当たったフレームの押しに数える。エアダッシュを始めた押しは数えない
    NS_SHARED("反動の先行入力のフレーム数", m_reboundBufferFrames);
    int m_reboundBufferFrames = 0;
    // 1 フレームの左スティックの位置の差がこれより大きいと、動いているとみなす
    NS_SHARED("スティックが動いているとみなす変化", m_reboundStopStickChange, NS::FieldRange::NonNegative());
    float m_reboundStopStickChange = 0.05f;
    // 反射から決める時に、ヒットストップ中に押したら、残りのヒットストップを捨てて、押したフレームを入れてこのフレーム数だけ
    NS_SHARED("反動の押しの後に止めるフレーム数", m_reboundPressStopFrames);
    int m_reboundPressStopFrames = 0;
    // ヒットストップ中の押しを続けて成功させた 2 回目と、3 回目からの、押しの後に止めるフレーム数
    NS_SHARED("2 回目の反動の押しの後に止めるフレーム数", m_reboundPressStopFramesSecond);
    int m_reboundPressStopFramesSecond = 0;
    NS_SHARED("3 回目からの反動の押しの後に止めるフレーム数", m_reboundPressStopFramesThird);
    int m_reboundPressStopFramesThird = 0;
    // 当たる前の押しで成功した反動を、当たったフレームを入れてこのフレーム数だけ止める。押しの後に止めるフレーム数で止めると、当たってすぐに飛び出す
    NS_SHARED("先行入力で成功した時に止めるフレーム数", m_reboundBufferedStopFrames);
    int m_reboundBufferedStopFrames = 0;
    // 押したフレームに始めた演出の残像の不透明度に、連続の成功の段階ごとに掛ける
    NS_SHARED("連続の成功 1 回目の残像の濃さの倍率", m_reboundChainGhostScaleFirst, NS::FieldRange::NonNegative());
    float m_reboundChainGhostScaleFirst = 1.0f;
    NS_SHARED("連続の成功 2 回目の残像の濃さの倍率", m_reboundChainGhostScaleSecond, NS::FieldRange::NonNegative());
    float m_reboundChainGhostScaleSecond = 1.0f;
    NS_SHARED("連続の成功 3 回目からの残像の濃さの倍率", m_reboundChainGhostScaleThird, NS::FieldRange::NonNegative());
    float m_reboundChainGhostScaleThird = 1.0f;
    // 反射から決める時に、ヒットストップ中の押しが無い反動の反発速度に掛ける
    NS_SHARED("外した押しで返る速さの倍率", m_reboundMissedSpeedScale, NS::FieldRange{0.0f, 1.0f});
    float m_reboundMissedSpeedScale = 0.55f;
    // 失敗に決めたフレームを入れてこのフレーム数の間、スティックで空中の速度を変えない
    NS_SHARED("外した押しの後に空中の操作が戻り始めるまでのフレーム数", m_reboundMissedControlWaitFrames);
    int m_reboundMissedControlWaitFrames = 0;
    NS_SHARED("反動の操作なしのフレーム数", m_reboundLockFrames);
    int m_reboundLockFrames = 9;
    // 反動を始めてからこのフレーム数を過ぎるまで、操作なしの段が明けてもエアダッシュを出さない。それまでの押しは次の壁への先行入力に数える
    NS_SHARED("反動の後にエアダッシュを受けるまでのフレーム数", m_reboundDashWaitFrames);
    int m_reboundDashWaitFrames = 0;
    NS_SHARED("反動の補正が終わるフレーム数", m_reboundSteerEndFrames);
    int m_reboundSteerEndFrames = 36;
    NS_SHARED("地形の反動の重力", m_dashReboundGravity);
    float m_dashReboundGravity = 30.0f;     // 補正の段の重力 (m/s²)
    NS_SHARED("地形の反動の減速度", m_dashReboundDeceleration);
    float m_dashReboundDeceleration = 6.0f; // 補正の段の水平の減速度 (m/s²)
    NS_SHARED("曲げの上限の段の割合", m_reboundSteerLimitRatio);
    float m_reboundSteerLimitRatio = 0.45f;
    NS_SHARED("曲げの最大の角速度", m_reboundSteerMaxDegreesPerSecond);
    float m_reboundSteerMaxDegreesPerSecond = 120.0f;
    NS_PROTECTED("反動の線を描く", m_drawReboundLines);
    bool m_drawReboundLines = true;
    NS_SHARED("反動の線の長さ", m_reboundLineLength);
    float m_reboundLineLength = 2.0f;
};
