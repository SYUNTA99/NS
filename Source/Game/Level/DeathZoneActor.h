#pragma once

#include "Game/Level/DeathZoneParams.h"
#include "NSlib/CoreObject/SceneActor.h"

namespace NS
{
    class BoxCollider;
}

namespace GL
{
    namespace Level
    {
        //! 当たり判定内に入った自機へ即死を知らせる範囲。当たり判定は箱のトリガーで、大きさは .actor の Collider の値
        //! 上面に着地させないため、自機を押し戻さない。
        //! 死ぬ時の音とエフェクトは、消える自機でなくこの範囲が出す。消えるアクターが出したエフェクトは、粒が出る前に親が止まる
        class DeathZoneActor : public NS::SceneActor
        {
        public:
            NS_REFLECT_BEGIN(DeathZoneActor, NS::SceneActor)
            NS_CLASSOBJ(m_params, "Params")
            NS_REFLECT_END()

            [[nodiscard]] DeathZoneParams& Params() noexcept { return *m_params; }
            [[nodiscard]] const DeathZoneParams& Params() const noexcept { return *m_params; }

        protected:
            void OnInit() override;

        private:
            //! 当たり判定の通知 onTriggerEnter に OnInit で登録する。other は入った相手
            void OnTriggerEnter(NS::SceneActor* other);

            NS::BoxCollider* m_box = nullptr; // 当たり判定の箱 (非所有)。持つのは基底の m_collider

            std::unique_ptr<DeathZoneParams> m_params;
        };
    } // namespace Level
} // namespace GL
