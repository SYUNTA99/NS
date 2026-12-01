#pragma once

#include "Game/Player/ReboundDirections.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"

#include <algorithm>
#include <limits>

class PlayerActor;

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

        struct PlayerMotion
        {
            bool curled = false;
            bool canMoveBody = false;
            bool airDashing = false;
            bool dashRebounding = false;
            NS::Vector3 velocity{};      // 身体の今の速度 (m/s)
        };

        struct TerrainReboundRecord
        {
            NS::Vector3 point{};
            NS::Vector3 incoming{};  // 当たる直前に進もうとした向き
            NS::Vector3 normal{};
            NS::Vector3 reflected{};
            NS::Vector3 assigned{};
            NS::Vector3 shifted{};
            float facing = 0.0f;
            float speed = 0.0f;      // 反発速度 (m/s)
        };

        class AirDashStatus
        {
        public:
            [[nodiscard]] int Remaining() const noexcept { return m_remaining; }
            [[nodiscard]] int ReboundFrames() const noexcept { return m_reboundFrames; }
            [[nodiscard]] NS::uint32 ReboundCount() const noexcept { return m_reboundCount; }
            [[nodiscard]] int ReboundChain() const noexcept { return m_reboundChain; }
            [[nodiscard]] const TerrainReboundRecord& LastRebound() const noexcept { return m_last; }

            //! 押しの保存値・通算の反動回数・直前の反動記録を保ったまま、ダッシュの状態を初期値へ戻す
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
            NS::Vector3 m_direction{};
            float m_dashSpeed = 0.0f;
            // 今のダッシュを出す直前の速さ
            float m_speedBeforeDash = 0.0f;
            bool m_prevPressHeld = false; // 直前のフレームにボタンを押していたか
            bool m_pressed = false;
            NS::Vector3 m_intended{};
            int m_reboundFrames = 0;
            float m_steeredRadians = 0.0f;
            bool m_steerStarted = false;
            NS::Vector3 m_prevStick{};     // 直前のフレームの左スティックの、カメラで回す前の位置
            bool m_stickMoving = false;
            NS::Vector3 m_steadyDirection{}; // 最後に止まっていたフレームの左スティックの水平の向き
            int m_reboundStopFrames = 0;
            bool m_reboundChosen = false;
            bool m_reboundPressed = false;
            bool m_reboundMissed = false;
            int m_missedFrames = -1;
            NS::uint32 m_reboundCount = 0;
            // 当たった回数の m_reboundCount と分ける
            int m_reboundChain = 0;
            TerrainReboundRecord m_last{};
        };

        [[nodiscard]] inline int ReboundChainStage(int chain, int stageCount) noexcept
        {
            return std::clamp(chain, 0, stageCount);
        }

        //! 連続の成功の数から、段階ごとに持つ 3 つの値の 1 つを選ぶ
        template <typename T>
        [[nodiscard]] T PickByChainStage(int chain, const T& first, const T& second, const T& third) noexcept
        {
            const T* const values[] = {&first, &second, &third};
            const int stage = ReboundChainStage(chain, static_cast<int>(std::size(values)));
            return *values[std::max(stage, 1) - 1];
        }
    }
}
