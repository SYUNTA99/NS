#pragma once

#include "Game/Level/DeathZoneParams.h"
#include "NSlib/CoreObject/SceneActor.h"

class PlayerActor;

namespace GL
{
    namespace Level
    {
        //! 海や湖の水面。空の後に描くので、画面の深度と空のキューブマップを読める
        //! 上に立たせないため、自機を押し戻さない。
        //! 自機の体の下の端が、うねりで上下する水面より下へ入ったフレームに、即死を知らせて、その水面の高さに
        //! 音とエフェクトを出す。水面の高さは、描くシェーダーと同じ式 (WaterSwell) で、その場所とその時の値を計算する。
        //! 当たり判定は水面を上下に包む箱のトリガーで、大きさは .actor の Collider の値。調べるのは箱に入っている間だけ
        class WaterActor : public NS::SceneActor
        {
        public:
            NS_REFLECT_BEGIN(WaterActor, NS::SceneActor)
            NS_CLASSOBJ(m_params, "Params")
            NS_REFLECT_END()

            [[nodiscard]] DeathZoneParams& Params() noexcept { return *m_params; }
            [[nodiscard]] const DeathZoneParams& Params() const noexcept { return *m_params; }

            //! 入ったフレームも居続けるフレームも、相手が自機なら体の下の端を水面と比べる (SinkBodyBelowSurface)
            void OnTriggerEnter(NS::SceneActor* other) override;
            void OnTriggerStay(NS::SceneActor* other) override;

        protected:
            void OnInit() override;

        private:
            //! player の体の下の端が今の水面より下なら、即死を知らせて音とエフェクトを出す
            void SinkBodyBelowSurface(::PlayerActor* player);

            std::unique_ptr<DeathZoneParams> m_params;
        };
    } // namespace Level
} // namespace GL
