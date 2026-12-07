#pragma once

#include "NSlib/Core/NonCopyable.h"

#include "NSlib/Core/Types.h"

namespace NS
{
    namespace Gfx
    {
        class ScreenOverlay;

        enum class FadeShapeKind : uint8
        {
            //! 画面全体を同じ不透明度で塗る
            Fill,
            //! 斜めの境界が画面の一方の端から反対の端へ進んで覆い、抜ける時も同じ向きへ進む
            Wipe
        };

        //! 暗転の形。角度とぼかしの幅は Wipe の時だけ使う
        struct FadeShape
        {
            FadeShapeKind kind = FadeShapeKind::Fill;
            //! 境界が進む向き。0 で左から右へ進み、正の値で境界の上側が先に進む (画面の y は下向き)
            float angleDegrees = 0.0f;
            //! 境界のぼかしの幅。画面の幅に対する割合
            float softness = 0.0f;
        };

        class ScreenFade final : public NonCopyable
        {
        public:
            ScreenFade() noexcept = default;

            //! seconds 秒かけて透明から全黒へ shape の形で暗転を開始する。明けている途中なら、明けの形のまま今覆っている割合から続け、shape は次の明けに使う
            void BeginOut(float seconds, const FadeShape& shape = FadeShape{}) noexcept;

            //! seconds 秒かけて全黒から透明へ戻す。形は BeginOut で受けた物を使い、Wipe は覆った時と同じ向きへ抜ける
            void BeginIn(float seconds) noexcept;

            void Cancel() noexcept;

            void Update(float dt) noexcept;

            void Render(ScreenOverlay& overlay) const noexcept;

            [[nodiscard]] bool IsFading() const noexcept { return m_stage == Stage::Out || m_stage == Stage::In; }

            [[nodiscard]] bool IsBlack() const noexcept { return m_stage == Stage::Hold; }

            //! 画面を覆っている割合。Fill では塗りの不透明度と同じ
            [[nodiscard]] float Alpha() const noexcept;

            [[nodiscard]] const FadeShape& Shape() const noexcept { return m_shape; }

        private:
            enum class Stage : uint8
            {
                None,
                Out,
                Hold,
                In
            };

            //! Out・In の経過の割合 (0〜1)
            [[nodiscard]] float Progress() const noexcept;

            Stage m_stage = Stage::None;
            //! 頼まれた形。明けはこの形で抜ける
            FadeShape m_shape;
            //! 今描く形。明けの途中から覆い直す間だけ明けの形を反対に向けた物で、ほかは m_shape と同じ
            FadeShape m_drawShape;
            float m_duration = 0.0f;
            float m_timer = 0.0f;
        };
    }
}
