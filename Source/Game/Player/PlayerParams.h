#pragma once

#include "Game/Player/PlayerStatus.h"
#include "NSlib/CoreObject/Object.h"

#include <algorithm>
#include <cmath>
#include <iterator>

class PlayerActor;

namespace GL
{
    namespace Player
    {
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
                return PickByChainStage(
                    chain, m_reboundPressStopFrames, m_reboundPressStopFramesSecond, m_reboundPressStopFramesThird);
            }
            //! 連続の成功の数 chain の段階の、残像の不透明度に掛ける倍率
            [[nodiscard]] float ReboundGhostScaleAt(int chain) const noexcept
            {
                return PickByChainStage(
                    chain, m_reboundChainGhostScaleFirst, m_reboundChainGhostScaleSecond, m_reboundChainGhostScaleThird);
            }
            //! 連続の成功の数 chain の段階の、反発速度の上限
            [[nodiscard]] float ReboundMaxSpeedAt(int chain) const noexcept
            {
                return PickByChainStage(chain, m_reboundMaxSpeed, m_reboundMaxSpeedSecond, m_reboundMaxSpeedThird);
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

            NS_REFLECT_BEGIN(PlayerParams, NS::Object)
            NS_GROUP("体力")
            NS_FIELD(m_maxHealth, "体力")
            NS_GROUP("ジャンプ")
            NS_FIELD(m_jumpImpulse, "ジャンプ初速")
            NS_FIELD(m_gravityUp, "上昇重力")
            NS_FIELD(m_gravityDown, "下降重力")
            NS_FIELD(m_apexHangVy, "頂点滞空 Vy")
            NS_FIELD(m_apexHangScale, "頂点滞空倍率")
            NS_FIELD(m_jumpReleaseScale, "ジャンプ離し倍率")
            NS_FIELD(m_coyoteFrames, "コヨーテのフレーム数")
            NS_FIELD(m_jumpBufferFrames, "先行入力のフレーム数")
            NS_FIELD(m_landActionMinInterval, "着地演出の最短の間隔", NS::FieldRange::NonNegative())
            NS_GROUP("移動")
            NS_FIELD(m_walkSpeed, "歩き速度")
            NS_FIELD(m_runSpeed, "走行速度")
            NS_FIELD(m_acceleration, "加速度")
            NS_FIELD(m_airAcceleration, "空中の加速度")
            NS_FIELD(m_turningDrag, "曲がる時の抵抗")
            NS_FIELD(m_airControlReturnFrames, "ダッシュと反動の後に空中の操作が戻るフレーム数")
            NS_FIELD(m_friction, "手を放した時の減速度")
            NS_FIELD(m_deceleration, "ブレーキの減速度")
            NS_FIELD(m_brakeThreshold, "ブレーキのしきい値")
            NS_FIELD(m_stickDeadzone, "スティック遊び")
            NS_FIELD(m_turnSpeed, "振り向きの速さ")
            NS_GROUP("段と縁")
            NS_FIELD(m_maxStepHeight, "登れる段の高さ")
            NS_FIELD(m_maxSlopeDegrees, "登れる坂の上限", NS::FieldRange{0.0f, 90.0f})
            NS_FIELD(m_reboundLeaveMaxSlopeDegrees, "反動で面から離れる間の登れる坂の上限", NS::FieldRange{0.0f, 90.0f})
            NS_FIELD(m_ledgeGrabBelowHand, "掴める縁の下向き距離")
            NS_FIELD(m_ledgeReach, "縁へ手を伸ばす距離")
            NS_FIELD(m_ledgeHoldAboveHand, "掴まっている縁の上向きの許し")
            NS_FIELD(m_ledgeClimbFrames, "よじ登りのフレーム数")
            NS_FIELD(m_ledgeShimmySpeed, "縁の横移動速度")
            NS_GROUP("エアダッシュ")
            NS_FIELD(m_airDashDistance, "エアダッシュの距離", NS::FieldRange::Positive())
            NS_FIELD(m_airDashFrames, "エアダッシュのフレーム数")
            NS_FIELD(m_airDashExitSpeed, "エアダッシュ後に残る速さ")
            NS_FIELD(m_airDashGravity, "エアダッシュの重力", NS::FieldRange::NonNegative())
            NS_FIELD(m_airDashFallReboundMinFacing, "落ちたエアダッシュが床で反動になる当て方の下限")
            NS_GROUP("地形の反動")
            NS_FIELD(m_reboundTableDivisions, "向きの表の分割数")
            NS_FIELD(m_reboundTableWithPitch, "表に傾きの段を入れる")
            NS_FIELD(m_terrainReboundSpeedScale, "返る速さのダッシュの速さに対する倍率")
            NS_FIELD(m_reboundImpactSpeedScale, "当たった速さを返る速さにする倍率", NS::FieldRange::NonNegative())
            NS_FIELD(m_reboundMaxSpeed, "返る速さの上限", NS::FieldRange::NonNegative())
            NS_FIELD(m_reboundMaxSpeedSecond, "2 回目の返る速さの上限", NS::FieldRange::NonNegative())
            NS_FIELD(m_reboundMaxSpeedThird, "3 回目からの返る速さの上限", NS::FieldRange::NonNegative())
            NS_FIELD(m_reboundMomentumMinSpeed, "反動の勢いで当たって反動になる速さの下限", NS::FieldRange::NonNegative())
            NS_FIELD(m_reboundScreenTieDegrees, "画面で同じに見える角度の差", NS::FieldRange::NonNegative())
            NS_FIELD(m_reboundDepthSlackDegrees, "奥と手前の上限の余裕の角度")
            NS_FIELD(m_reboundMatchVisibleLength, "合ったとみなす、画面に映る長さの下限", NS::FieldRange::NonNegative())
            NS_FIELD(m_reboundMatchedSpeedScale, "向きが合った時の返る速さの倍率", NS::FieldRange::Positive())
            NS_FIELD(m_reboundShiftedEffectScale, "ずらした時の演出の強さの倍率", NS::FieldRange::NonNegative())
            NS_FIELD(m_reboundUsesReflection, "反動の向きを反射から決める")
            NS_FIELD(m_reboundInputStrength, "入力で反動を曲げる強さ", NS::FieldRange{0.0f, 1.0f})
            NS_FIELD(m_reboundMinLeaveDegrees, "反動が面から離れる角度の下限", NS::FieldRange{0.0f, 90.0f})
            NS_FIELD(m_floorReboundLeaveDegrees, "床の反動で飛び出す角度", NS::FieldRange{0.0f, 90.0f})
            NS_FIELD(m_reboundBendFrames, "反動を入力の向きへ曲げ終えるフレーム数")
            NS_FIELD(m_reboundSnapFullDegrees, "反動を表の向きへそろえる角度", NS::FieldRange{0.0f, 90.0f})
            NS_FIELD(m_reboundSnapBlendDegrees, "反動を表の向きへ寄せ始める角度", NS::FieldRange{0.0f, 90.0f})
            NS_FIELD(m_reboundStickDivisions, "反動の入力を読む向きの数")
            NS_FIELD(m_reboundMinFacing, "反動に数える当て方の下限")
            NS_FIELD(m_reboundFullFacing, "全部返ったに数える当て方の下限")
            NS_FIELD(m_reboundStopMinFrames, "反動の止めの最短のフレーム数")
            NS_FIELD(m_reboundStopMaxFrames, "反動の止めの上限のフレーム数")
            NS_FIELD(m_reboundStopStickChange, "スティックが動いているとみなす変化", NS::FieldRange::NonNegative())
            NS_FIELD(m_reboundPressStopFrames, "反動の押しの後に止めるフレーム数")
            NS_FIELD(m_reboundPressStopFramesSecond, "2 回目の反動の押しの後に止めるフレーム数")
            NS_FIELD(m_reboundPressStopFramesThird, "3 回目からの反動の押しの後に止めるフレーム数")
            NS_FIELD(m_reboundChainGhostScaleFirst, "連続の成功 1 回目の残像の濃さの倍率", NS::FieldRange::NonNegative())
            NS_FIELD(m_reboundChainGhostScaleSecond, "連続の成功 2 回目の残像の濃さの倍率", NS::FieldRange::NonNegative())
            NS_FIELD(m_reboundChainGhostScaleThird, "連続の成功 3 回目からの残像の濃さの倍率", NS::FieldRange::NonNegative())
            NS_FIELD(m_reboundMissedSpeedScale, "外した押しで返る速さの倍率", NS::FieldRange{0.0f, 1.0f})
            NS_FIELD(m_reboundMissedControlWaitFrames, "外した押しの後に空中の操作が戻り始めるまでのフレーム数")
            NS_FIELD(m_reboundLockFrames, "反動の操作なしのフレーム数")
            NS_FIELD(m_reboundSteerEndFrames, "反動の補正が終わるフレーム数")
            NS_FIELD(m_dashReboundGravity, "地形の反動の重力")
            NS_FIELD(m_dashReboundDeceleration, "地形の反動の減速度")
            NS_FIELD(m_reboundSteerLimitRatio, "曲げの上限の段の割合")
            NS_FIELD(m_reboundSteerMaxDegreesPerSecond, "曲げの最大の角速度")
            NS_PROTECTED_FIELD(m_drawReboundLines, "反動の線を描く")
            NS_FIELD(m_reboundLineLength, "反動の線の長さ")
            NS_REFLECT_END()

        private:
            friend class ::PlayerActor;
            int m_maxHealth = 8;
            float m_jumpImpulse = 12.0f;
            float m_gravityUp = -25.0f;
            float m_gravityDown = -35.0f;
            float m_apexHangVy = 1.0f;
            float m_apexHangScale = 0.5f;
            float m_jumpReleaseScale = 0.6f;
            int m_coyoteFrames = 1;
            int m_jumpBufferFrames = 15;
            float m_landActionMinInterval = 0.15f;
            float m_walkSpeed = 4.0f;
            float m_runSpeed = 8.0f;
            float m_acceleration = 40.0f;
            float m_airAcceleration = 40.0f;
            float m_turningDrag = 40.0f;
            // ダッシュと反動の後の落下で、空中の加速度と曲がる時の抵抗が 0 から全部へ戻るまでのフレーム数
            int m_airControlReturnFrames = 30;
            float m_friction = 40.0f;
            float m_deceleration = 40.0f;
            float m_brakeThreshold = -0.8f;
            float m_stickDeadzone = 0.3f;
            float m_maxStepHeight = 0.25f;
            // これより急な面は、歩いても壁と同じく遮り、反動の続きで当たっても跳ね返る
            float m_maxSlopeDegrees = 40.0f;
            float m_reboundLeaveMaxSlopeDegrees = 85.0f;
            float m_ledgeGrabBelowHand = 0.5f;
            float m_ledgeReach = 0.3f;
            // 掴まっている間に測り直す上面が、手より上に出てよい高さ
            float m_ledgeHoldAboveHand = 0.01f;
            int m_ledgeClimbFrames = 15;
            float m_ledgeShimmySpeed = 2.0f;
            float m_turnSpeed = 970.0f;
            float m_airDashDistance = 4.4f;
            int m_airDashFrames = 36;
            float m_airDashExitSpeed = 8.0f;
            // 宙のダッシュの縦の速度に、フレームごとに足す下向きの加速度
            float m_airDashGravity = 0.0f;
            // 落ちた分を含む速度の当て方がこの値以上なら、ダッシュの向きが面に沿っていても反動にする
            float m_airDashFallReboundMinFacing = 0.7f;
            int m_reboundTableDivisions = 8;
            bool m_reboundTableWithPitch = true;
            float m_terrainReboundSpeedScale = 1.49f;
            // エアダッシュで当てた時、ダッシュの速さを超えた分の勢いに掛けて、反発速度に足す
            float m_reboundImpactSpeedScale = 1.0f;
            float m_reboundMaxSpeed = 22.0f;
            float m_reboundMaxSpeedSecond = 26.0f;
            float m_reboundMaxSpeedThird = 30.0f;
            // ヒットストップ中の押しで飛び出してから着地するまでは、エアダッシュの状態でなくても、この速さ以上で当たれば反動にする
            float m_reboundMomentumMinSpeed = 16.0f;
            float m_reboundScreenTieDegrees = 10.0f;
            float m_reboundDepthSlackDegrees = 10.0f;
            // 反発方向を画面の右と上へ映した長さがこれより短いと、入力と合ったとみなさずに入力の側へ曲げる
            float m_reboundMatchVisibleLength = 0.5f;
            float m_reboundMatchedSpeedScale = 1.0f;
            float m_reboundShiftedEffectScale = 0.7f;
            // 真なら反発方向を物理の反射にし、入力の向きを足して曲げる
            bool m_reboundUsesReflection = true;
            float m_reboundInputStrength = 0.0f;
            float m_reboundMinLeaveDegrees = 15.0f;
            // 深く落ちたエアダッシュが歩ける面に当たった時の反発方向を、ダッシュの向きを面に沿わせた向きから面の法線の側へ起こす角度
            float m_floorReboundLeaveDegrees = 30.0f;
            // 反射から決める時に、ヒットストップ終了後からこのフレーム数で反発方向から曲げた向きへ回す
            int m_reboundBendFrames = 7;
            float m_reboundSnapFullDegrees = 10.0f;
            float m_reboundSnapBlendDegrees = 22.5f;
            // 空中の操作のスティックを、カメラで世界へ回してから、世界の軸のこの数の向きへそろえて読む
            int m_reboundStickDivisions = 16;
            float m_reboundMinFacing = 0.2f;
            float m_reboundFullFacing = 0.9f;
            int m_reboundStopMinFrames = 3;
            int m_reboundStopMaxFrames = 0;
            // 1 フレームの左スティックの位置の差がこれより大きいと、動いているとみなす
            float m_reboundStopStickChange = 0.05f;
            // 反射から決める時に、ヒットストップ中の押しが無い反動の反発速度に掛ける
            float m_reboundMissedSpeedScale = 0.55f;
            // 反射から決める時に、ヒットストップ中に押したら、残りのヒットストップを捨てて、押したフレームを入れてこのフレーム数だけ
            int m_reboundPressStopFrames = 0;
            // ヒットストップ中の押しを続けて成功させた 2 回目と、3 回目からの、押しの後に止めるフレーム数
            int m_reboundPressStopFramesSecond = 0;
            int m_reboundPressStopFramesThird = 0;
            // 押したフレームに始めた演出の残像の不透明度に、連続の成功の段階ごとに掛ける
            float m_reboundChainGhostScaleFirst = 1.0f;
            float m_reboundChainGhostScaleSecond = 1.0f;
            float m_reboundChainGhostScaleThird = 1.0f;
            // 失敗に決めたフレームを入れてこのフレーム数の間、スティックで空中の速度を変えない
            int m_reboundMissedControlWaitFrames = 0;
            int m_reboundLockFrames = 9;
            int m_reboundSteerEndFrames = 36;
            float m_dashReboundGravity = 30.0f;     // 補正の段の重力 (m/s²)
            float m_dashReboundDeceleration = 6.0f; // 補正の段の水平の減速度 (m/s²)
            float m_reboundSteerLimitRatio = 0.45f;
            float m_reboundSteerMaxDegreesPerSecond = 120.0f;
            bool m_drawReboundLines = true;
            float m_reboundLineLength = 2.0f;
        };
    }
}
