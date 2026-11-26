#pragma once

#include "Game/Level/ReboundDirections.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"

#include <algorithm>
#include <limits>

class PlayerActor;

// 自機の今の動きの値。書くのは PlayerActor だけで、見た目とエフェクトの部品は const の参照で問いの関数を読む
namespace GL
{
    namespace Player
    {
        //! 出現直後と、短い間隔で繰り返す接地では着地演出を始めない
        struct LandingCueGate
        {
            void Allow() noexcept { allowed = true; }

            void Request(float minInterval) noexcept
            {
                if (allowed && secondsSincePlayback >= minInterval)
                {
                    requested = true;
                }
            }

            [[nodiscard]] bool Advance(float fixedDelta) noexcept
            {
                if (requested)
                {
                    requested = false;
                    secondsSincePlayback = 0.0f;
                    return true;
                }
                secondsSincePlayback += fixedDelta;
                return false;
            }

            [[nodiscard]] bool IsAllowed() const noexcept { return allowed; }

        private:
            bool allowed = false;
            bool requested = false;
            float secondsSincePlayback = std::numeric_limits<float>::infinity();
        };

        //! 今どの動きか
        //! PlayerActor::Motion
        //! が呼ばれた時の状態機械から組む。状態は状態の段の途中で変わるので、控えて持たない
        struct PlayerMotion
        {
            bool curled = false;
            bool canMoveBody = false; // 身体が有効で、当たりの止めの外か
            bool airDashing = false;
            bool dashRebounding = false; // 地形の面で返った反動の状態に居るか
            NS::Vector3 velocity{};      // 身体の今の速度 (m/s)
        };

        //! 地形の面で返った最後の反動の記録。開発用の線と Replay が読む
        struct TerrainReboundRecord
        {
            NS::Vector3 point{};     // 当たったフレームの根の位置
            NS::Vector3 incoming{};  // 当たる直前に進もうとした向き。正規化済み
            NS::Vector3 normal{};    // 遮った面の外向きの法線
            NS::Vector3 reflected{}; // 物理の反射。正規化済み
            NS::Vector3 assigned{};  // 表へ割り当てた向き
            NS::Vector3 shifted{};   // 入力補正の後の向き。返った向き
            float facing = 0.0f;     // 当て方 |incoming·normal|
            float speed = 0.0f;      // 返った速さ (m/s)
        };

        //! エアダッシュと地形の反動の値。書くのは PlayerActor だけ
        class AirDashStatus
        {
        public:
            //! 今出せるエアダッシュの回数。接地の間と、反動の補正の段に入った時に 1 に戻る
            [[nodiscard]] int Remaining() const noexcept { return m_remaining; }
            //! 地形の反動を始めてから進んだ状態の歩の数。反動の状態の外では最後の反動の値のまま
            [[nodiscard]] int ReboundFrames() const noexcept { return m_reboundFrames; }
            //! 地形の反動を始めた回数。ResetState では戻さない
            [[nodiscard]] NS::uint32 ReboundCount() const noexcept { return m_reboundCount; }
            //! 止めの間の押しで飛び出した反動が、失敗・通常の着地・縁・やり直しを挟まずに続いた数
            [[nodiscard]] int ReboundChain() const noexcept { return m_reboundChain; }
            [[nodiscard]] const TerrainReboundRecord& LastRebound() const noexcept { return m_last; }

            //! 押しの控え・通算の反動回数・直前の反動記録を保ったまま、ダッシュの状態を初期値へ戻す
            void Reset() noexcept
            {
                m_reboundChain = 0;
                m_remaining = 1;
                m_direction = NS::Vector3{};
                m_dashSpeed = 0.0f;
                m_speedBeforeDash = 0.0f;
                m_pressed = false;
                m_intended = NS::Vector3{};
                m_reboundFrames = 0;
                m_steeredRadians = 0.0f;
                m_steerStarted = false;
                m_reboundStopFrames = 0;
                m_reboundChosen = false;
                m_reboundPressed = false;
                m_reboundMissed = false;
                m_missedFrames = -1;
                m_stickMoving = false;
                m_steadyDirection = NS::Vector3{};
            }

        private:
            friend class ::PlayerActor;

            int m_remaining = 1;
            NS::Vector3 m_direction{};   // 今のダッシュの水平の向き。正規化済み
            float m_dashSpeed = 0.0f;    // 今のダッシュの速さ (m/s)。状態に入った時に控え、途中の読み直しで変えない
            // 今のダッシュを出す直前の速さ (m/s)。ダッシュは速度を書き直すので、面に当たった時の返る速さがこの控えを読む
            float m_speedBeforeDash = 0.0f;
            bool m_prevPressHeld = false; // 直前の歩にボタンを押していたか。押した瞬間を見分ける
            bool m_pressed = false;       // この歩に押した瞬間か。ReadInputAndDecide の頭で書き、状態機械で読む
            NS::Vector3 m_intended{};     // 体を動かす前の速度。遮った面への当て方を測る
            int m_reboundFrames = 0;
            float m_steeredRadians = 0.0f; // 補正の段で曲げた角度の累計
            bool m_steerStarted = false;   // 補正の段に入ってダッシュを戻したか
            NS::Vector3 m_prevStick{};     // 直前の歩の左スティックの、カメラで回す前の位置。動いたかを動いた量で見る
            bool m_stickMoving = false;    // この歩に左スティックが動いているか。止めの延長とエアダッシュの向きが読む
            NS::Vector3 m_steadyDirection{}; // 最後に止まっていた歩の左スティックの水平の向き。デッドゾーンの中なら 0
            int m_reboundStopFrames = 0;   // 今の反動で止めたフレーム数。当たったフレームを入れて数える
            bool m_reboundChosen = false;  // 今の反動の向きを、止めが明けたフレームに選んだか。選ぶのは反動 1 回に 1 度
            bool m_reboundPressed = false; // 今の反動の止めの間に、ボタンを押したか。押した時だけ入力で向きを曲げる
            // 今の反動が、止めの間の押しの無い反動か。止めの明けに玉を解いて落下の状態へ移る
            bool m_reboundMissed = false;
            // 失敗に決めてから進んだフレーム数。数え終わった時・エアダッシュを出せない状態へ移った時・次のダッシュ・
            // 次の反動で負に戻る。着地では戻らない。空中の操作が戻り始めるまでの待ちが読む
            int m_missedFrames = -1;
            NS::uint32 m_reboundCount = 0;
            // 当たった回数の m_reboundCount と分ける。増える時 (成功で飛び出す) と戻る時 (失敗・着地・縁・やり直し) が違う
            int m_reboundChain = 0;
            TerrainReboundRecord m_last{};
        };

        //! 連続の成功の数から、演出の段階を出す
        //! @param[in] chain AirDashStatus::ReboundChain の数
        //! @param[in] stageCount 段階の数。演出ごとの項目の数を渡す
        //! @return 0 以下の chain は段階なしの 0。1 から stageCount まではそのまま、それより大きい数は stageCount
        [[nodiscard]] inline int ReboundChainStage(int chain, int stageCount) noexcept
        {
            return std::clamp(chain, 0, stageCount);
        }

        //! 連続の成功の数から、段階ごとに持つ 3 つの値の 1 つを選ぶ
        //! @param[in] chain AirDashStatus::ReboundChain の数
        //! @return 成功が無い時と 1 回目は first、2 回目は second、3 回目から後は third
        template <typename T>
        [[nodiscard]] T PickByChainStage(int chain, const T& first, const T& second, const T& third) noexcept
        {
            const T* const values[] = {&first, &second, &third};
            const int stage = ReboundChainStage(chain, static_cast<int>(std::size(values)));
            return *values[std::max(stage, 1) - 1];
        }
    } // namespace Player
} // namespace GL
