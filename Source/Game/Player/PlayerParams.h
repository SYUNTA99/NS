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
        //! 自機の移動・エアダッシュ・反動の調整値を持つ部品
        class PlayerParams : public NS::Object
        {
        public:
            PlayerParams() noexcept;

            //! 欄「体力」の値。1 未満は 1 として返す
            [[nodiscard]] int MaxHealth() const noexcept { return std::max(m_maxHealth, 1); }
            //! スティックの倒しがこの値未満なら入力なしとして扱う
            [[nodiscard]] float StickDeadzone() const noexcept { return m_stickDeadzone; }
            //! 欄「登れる坂の上限」をラジアンにした値。物理の Body::Move と、坂かを判定する IsWalkableNormal へ渡す
            [[nodiscard]] float MaxSlopeRadians() const noexcept
            {
                return NS::ToRadians(NS::Degrees{m_maxSlopeDegrees}).value;
            }
            //! 欄「反動で面から離れる間の登れる坂の上限」をラジアンにした値。物理の Body::Move へ渡す
            [[nodiscard]] float ReboundLeaveMaxSlopeRadians() const noexcept
            {
                return NS::ToRadians(NS::Degrees{m_reboundLeaveMaxSlopeDegrees}).value;
            }

            //! 欄「反動が面から離れる角度の下限」をラジアンにした値
            [[nodiscard]] float ReboundMinLeaveRadians() const noexcept
            {
                return NS::ToRadians(NS::Degrees{m_reboundMinLeaveDegrees}).value;
            }
            //! 連続の成功の数から選んだ、段階ごとの欄の値
            struct ReboundChainValues
            {
                int stage = 0;           // 段階。成功が無ければ 0、段階の欄の数より大きい数は最後の段階
                int pressStopFrames = 0; // 押しの後に止めるフレーム数。成功が無ければ 1 回目の欄
                float ghostScale = 0.0f; // 残像の不透明度に掛ける倍率。成功が無ければ 1 回目の欄
                float maxSpeed = 0.0f;   // 返る速さの上限 (m/s)。成功が無ければ 1 回目の欄
            };
            //! 連続の成功の数 chain の段階と、その段階の欄の値
            [[nodiscard]] ReboundChainValues ReboundChainValuesOf(int chain) const noexcept
            {
                const int stops[] = {
                    m_reboundPressStopFrames, m_reboundPressStopFramesSecond, m_reboundPressStopFramesThird};
                const float scales[] = {
                    m_reboundChainGhostScaleFirst, m_reboundChainGhostScaleSecond, m_reboundChainGhostScaleThird};
                const float maxSpeeds[] = {m_reboundMaxSpeed, m_reboundMaxSpeedSecond, m_reboundMaxSpeedThird};
                const int stage = ReboundChainStage(chain, static_cast<int>(std::size(stops)));
                const int scaleStage = ReboundChainStage(chain, static_cast<int>(std::size(scales)));
                const int speedStage = ReboundChainStage(chain, static_cast<int>(std::size(maxSpeeds)));
                return ReboundChainValues{.stage = stage,
                                          .pressStopFrames = stops[std::max(stage, 1) - 1],
                                          .ghostScale = scales[std::max(scaleStage, 1) - 1],
                                          .maxSpeed = maxSpeeds[std::max(speedStage, 1) - 1]};
            }
            //! 入力方向への水平速度成分がこの値未満ならブレーキに入る
            [[nodiscard]] float BrakeThreshold() const noexcept { return m_brakeThreshold; }
            //! 空中の重力の強さ (m/s²、下向きが負)。上昇中は欄「上昇重力」、ほかは欄「下降重力」を選び、
            //! 縦の速さの大きさが欄「頂点滞空 Vy」未満の間は欄「頂点滞空倍率」を掛ける。境目の速さには掛けない
            //! @param[in] verticalVelocity 縦の速度 (m/s)。上が正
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
            int m_coyoteFrames = 1;      // 足場を離れても跳べる、宙のフレーム数
            int m_jumpBufferFrames = 15; // 着地の前に押した跳ぶ入力を覚えておくフレーム数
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
            // これより急な面は、歩いても壁と同じく遮り、反動の続きで当たっても跳ね返る (度)
            float m_maxSlopeDegrees = 40.0f;
            float m_reboundLeaveMaxSlopeDegrees = 85.0f; // 垂直の壁は登れる面に数えない
            float m_ledgeGrabBelowHand = 0.5f;
            float m_ledgeReach = 0.3f;
            // 掴まっている間に測り直す上面が、手より上に出てよい高さ (m)。撃った線の誤差で手を放さないための余白
            float m_ledgeHoldAboveHand = 0.01f;
            int m_ledgeClimbFrames = 15;
            float m_ledgeShimmySpeed = 2.0f;
            float m_turnSpeed = 970.0f;
            float m_airDashDistance = 4.4f;   // m。当たらなければ、m_airDashFrames の歩でこの距離を進む
            int m_airDashFrames = 36;         // 当たらなかったダッシュが終わるまでの状態の歩の数
            float m_airDashExitSpeed = 8.0f;  // 当たらずに終わったフレームに落とす水平の速さ (m/s)
            // 宙のダッシュの縦の速度に、歩ごとに足す下向きの加速度 (m/s²)。0 なら出た高さのまま真っ直ぐ進む
            float m_airDashGravity = 0.0f;
            // 落ちた分を含む速度の当て方がこの値以上なら、ダッシュの向きが面に沿っていても反動にする。
            // 浅く落ちて床に着いたダッシュは反動にせず、残りのフレームを床の上で進ませる
            float m_airDashFallReboundMinFacing = 0.7f;
            int m_reboundTableDivisions = 8;  // 8・12・16 のうち一番近い物へ丸める
            bool m_reboundTableWithPitch = true; // 偽なら縦・横・奥の 3 枚の円の表
            float m_terrainReboundSpeedScale = 1.49f; // ダッシュで当てた時に返る速さの下限。返った後に続けて当たる時は掛け直さない
            // エアダッシュで当てた時、ダッシュの速さを超えた分の勢いに掛けて、返る速さに足す。0 なら勢いを足さない
            float m_reboundImpactSpeedScale = 1.0f;
            // 返る速さの上限 (m/s)。その反動が成功した時になる段階で選ぶ。この欄は 1 回目
            float m_reboundMaxSpeed = 22.0f;
            float m_reboundMaxSpeedSecond = 26.0f; // 2 回目
            float m_reboundMaxSpeedThird = 30.0f;  // 3 回目から
            // 止めの間の押しで飛び出してから着地するまでは、エアダッシュの状態でなくても、
            // この速さ (m/s) 以上で当たれば反動にする
            float m_reboundMomentumMinSpeed = 16.0f;
            float m_reboundScreenTieDegrees = 10.0f;   // 画面の角度の差がこれ以内なら、入力が返る向きと合ったとみなす
            float m_reboundDepthSlackDegrees = 10.0f;  // 奥と手前へ飛ぶ量の上限に足す、カメラのずれの余裕
            // 返る向きを画面の右と上へ映した長さがこれより短いと、入力と合ったとみなさずに入力の側へ曲げる
            float m_reboundMatchVisibleLength = 0.5f;
            float m_reboundMatchedSpeedScale = 1.0f;   // 入力が返る向きと合った時だけ、当てた速さに掛ける。1 なら無入力と同じ速さ
            float m_reboundShiftedEffectScale = 0.7f;  // 入力補正で向きを変えた時に、走っている演出に掛ける
            // 真なら返る向きを物理の反射にし、入力の向きを足して曲げる。偽なら表へ割り当て、入力で隣の向きへ替える
            bool m_reboundUsesReflection = true;
            // 返る向きに足す入力の向きの長さ。曲がる角度の上限はこの値の逆正弦。0 なら衝突の瞬間の入力で向きを変えない
            float m_reboundInputStrength = 0.0f;
            float m_reboundMinLeaveDegrees = 15.0f; // 反射から決めた返る向きと曲げた向きは、面からこの角度より浅くならない (度)
            // 深く落ちたエアダッシュが歩ける面に当たった時の返る向きを、ダッシュの向きを面に沿わせた向きから
            // 面の法線の側へ起こす角度 (度)。落ちた深さで返る向きを変えない
            float m_floorReboundLeaveDegrees = 30.0f;
            // 反射から決める時に、止めの明けからこのフレーム数で返る向きから曲げた向きへ回す。0 なら明けのフレームに向く
            int m_reboundBendFrames = 7;
            float m_reboundSnapFullDegrees = 10.0f;  // 反射から決めた向きが、表の向きからこの角度以内なら表の向きにする (度)
            // この角度より外は反射のまま。上の角度との間はなだらかに寄せる (度)。表の隣の向きとの間の角度の半分なら、反射のままの範囲は無い
            float m_reboundSnapBlendDegrees = 22.5f;
            // 空中の操作のスティックを、カメラで世界へ回してから、世界の軸のこの数の向きへそろえて読む。0 ならそろえない
            int m_reboundStickDivisions = 16;
            // 当て方は進む向きと面の法線の内積の大きさ。下限より浅い当たりは掃引の滑りに任せる
            float m_reboundMinFacing = 0.2f;
            float m_reboundFullFacing = 0.9f; // これ以上なら強い演出の束を始める
            // 地形に当たったフレームを入れて数える止め。止めが明けたフレームのスティックで反動の向きを選ぶ
            int m_reboundStopMinFrames = 3;
            int m_reboundStopMaxFrames = 0; // スティックが動いている間は、ここまで止めを延ばす。最短以下なら延ばさない
            // 1 フレームの左スティックの位置の差がこれより大きいと、動いているとみなす。止めの延長と、押したフレームのエアダッシュの向きに使う
            float m_reboundStopStickChange = 0.05f;
            // 反射から決める時に、止めの間の押しが無い反動の返る速さに掛ける。
            // 来た向きの真逆へ小さく跳ね返り、玉を解いて落下の状態へ戻る。エアダッシュは着地まで戻らない
            float m_reboundMissedSpeedScale = 0.55f;
            // 反射から決める時に、止めの間に押したら、残りの止めを捨てて、押したフレームを入れてこのフレーム数だけ
            // 止めてから曲げた向きへ返す。いつ押しても、押してから飛び出すまでの長さが同じになる
            int m_reboundPressStopFrames = 0;
            // 止めの間の押しを続けて成功させた 2 回目と、3 回目からの、押しの後に止めるフレーム数。上の欄は 1 回目に使う
            int m_reboundPressStopFramesSecond = 0;
            int m_reboundPressStopFramesThird = 0;
            // 押したフレームに始めた束の残像の不透明度に、連続の成功の段階ごとに掛ける
            float m_reboundChainGhostScaleFirst = 1.0f;
            float m_reboundChainGhostScaleSecond = 1.0f;
            float m_reboundChainGhostScaleThird = 1.0f;
            // 失敗に決めたフレームを入れてこのフレーム数の間、スティックで空中の速度を変えない。押し戻される動きを先に見せる
            int m_reboundMissedControlWaitFrames = 0;
            int m_reboundLockFrames = 9;      // 反動を始めてから操作が戻るまで
            int m_reboundSteerEndFrames = 36; // 反動を始めてから補正の段が終わるまで
            float m_dashReboundGravity = 30.0f;     // 補正の段の重力 (m/s²)
            float m_dashReboundDeceleration = 6.0f; // 補正の段の水平の減速度 (m/s²)
            float m_reboundSteerLimitRatio = 0.45f; // 曲げの累計の上限を 1 段の角度に対する割合で。0.5 未満へ丸める
            float m_reboundSteerMaxDegreesPerSecond = 120.0f; // 補正の段の終わりに届く曲げの角速度
            bool m_drawReboundLines = true;
            float m_reboundLineLength = 2.0f; // 開発用の向きの線の長さ (m)
        };
    } // namespace Player
} // namespace GL
