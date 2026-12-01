#pragma once

#include "NSlib/Core/Math.h"

#include <span>
#include <vector>

namespace GL
{
    namespace Level
    {
        enum class ReboundTableShape
        {
            ThreePlanes,
            YawPitch,
        };

        [[nodiscard]] float DirectionStepRadians(int divisions) noexcept;

        [[nodiscard]] std::vector<NS::Vector3> MakeReboundDirections(int divisions, ReboundTableShape shape);

        [[nodiscard]] NS::Vector3 ReflectAcross(const NS::Vector3& velocity, const NS::Vector3& normal) noexcept;

        //! 面に当たった向きを、表のうち面から離れる向きで物理の反射に一番近い物へ割り当てる
        [[nodiscard]] bool AssignReboundDirection(std::span<const NS::Vector3> table,
                                                  const NS::Vector3& incoming,
                                                  const NS::Vector3& normal,
                                                  NS::Vector3& outDirection) noexcept;

        struct ScreenAxes
        {
            NS::Vector3 right{};
            NS::Vector3 up{};
            NS::Vector3 forward{};
            NS::Vector3 flatForward{};
        };

        enum class ReboundInputResult
        {
            Kept,
            Matched,
            Shifted,
        };

        struct ReboundChoice
        {
            NS::Vector3 direction{};
            ReboundInputResult result = ReboundInputResult::Kept;
        };

        struct ReboundHit
        {
            NS::Vector3 assigned{};
            NS::Vector3 normal{};   //!< 当たった面の外向きの単位法線
            NS::Vector3 incoming{}; //!< 当たる直前の進む向き
        };

        struct ReboundChoiceLimits
        {
            float screenTieRadians = 0.0f;
            float depthSlackRadians = 0.0f;
            float stepRadians = 0.0f;
            float matchVisibleLength = 0.0f;
        };

        [[nodiscard]] bool CanShiftReboundTo(const NS::Vector3& direction,
                                             const ReboundHit& hit,
                                             const ScreenAxes& screen,
                                             const ReboundChoiceLimits& limits) noexcept;

        //! 入力が割り当てた向きと画面で合えばそのまま、合わなければ入力の側へ表の 1 目盛りだけ曲げる
        [[nodiscard]] ReboundChoice ChooseReboundDirection(std::span<const NS::Vector3> table,
                                                           const ReboundHit& hit,
                                                           const ScreenAxes& screen,
                                                           float stickRight,
                                                           float stickUp,
                                                           const ReboundChoiceLimits& limits) noexcept;

        //! スティックの倒しを、カメラから見た向きのまま、反発方向に垂直な面の向きにする
        [[nodiscard]] NS::Vector3 ShiftInputOnScreen(const NS::Vector3& assigned,
                                                     const NS::Vector3& cameraRight,
                                                     const NS::Vector3& cameraUp,
                                                     const NS::Vector3& cameraForward,
                                                     float stickRight,
                                                     float stickUp) noexcept;

        //! 単位の向き from を、単位の向き to へ最大 maxRadians だけ回す
        [[nodiscard]] NS::Vector3 TurnToward(const NS::Vector3& from, const NS::Vector3& to, float maxRadians) noexcept;

        //! 単位の向き direction が面から minLeaveRadians より浅い時、面から minLeaveRadians ちょうど離れた向きに作り直す
        [[nodiscard]] NS::Vector3 LiftFromSurface(const NS::Vector3& direction,
                                                  const NS::Vector3& normal,
                                                  float minLeaveRadians) noexcept;

        [[nodiscard]] bool ReflectedReboundDirection(const NS::Vector3& incoming,
                                                     const NS::Vector3& normal,
                                                     float minLeaveRadians,
                                                     NS::Vector3& outDirection) noexcept;

        [[nodiscard]] NS::Vector3 TurnIntoSurfaceUpward(const NS::Vector3& wanted, const NS::Vector3& normal) noexcept;

        //! 反発方向 base に、長さ 1 にした入力の向きを strength 倍して足し、長さ 1 にする
        [[nodiscard]] NS::Vector3 BendReboundTowardInput(const NS::Vector3& base,
                                                         const NS::Vector3& input,
                                                         const NS::Vector3& normal,
                                                         float strength,
                                                         float minLeaveRadians) noexcept;

        //! 単位の向き direction を、表の一番近い向きへ許容角度の中でそろえる
        [[nodiscard]] NS::Vector3 SnapTowardTable(std::span<const NS::Vector3> table,
                                                  const NS::Vector3& direction,
                                                  const NS::Vector3& normal,
                                                  float fullRadians,
                                                  float blendRadians,
                                                  float minLeaveRadians) noexcept;

        //! 単位の向き direction が、table のどれかと同じ向きか
        [[nodiscard]] bool IsTableDirection(std::span<const NS::Vector3> table, const NS::Vector3& direction) noexcept;

        [[nodiscard]] NS::Vector3 SnapHorizontalDirection(const NS::Vector3& direction, int divisions) noexcept;
    }
}
