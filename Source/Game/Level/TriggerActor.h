#pragma once

#include "NSlib/CoreObject/SceneActor.h"

class PlayerActor;

namespace NS
{
    namespace Phys
    {
        struct Capsule;
    }
} // namespace NS

namespace GL
{
    namespace Level
    {
        //! 自機が当たり判定内に入った時に応じる範囲の基底。当たり判定は持ち主の Collider (トリガー) で持つ
        //! GameScene が OnSceneUpdate の頭で、出ている範囲ごとに CheckPlayer を呼ぶ。相手は自機と決まっているので確かめない
        class TriggerActor : public NS::SceneActor
        {
        public:
            NS_REFLECT_NONE(TriggerActor, NS::SceneActor)

            //! 自機の体 body が Collider に重なるかを見て、入ったフレームに OnTriggerEnter、中に居続けるフレームに
            //! OnTriggerStay を呼ぶ。外なら何も呼ばない。Collider が無ければ ERROR を出して何も呼ばない
            //! 事前条件: player が出ている。body は player の体の世界座標のカプセル
            void CheckPlayer(::PlayerActor* player, const NS::Phys::Capsule& body);

            //! 前のフレームに自機が中に居た事を忘れる。コースをやり直す時に GameScene が呼ぶ
            void ForgetPlayer() noexcept { m_playerInside = false; }

        protected:
            //! 自機の体が当たり判定内に入ったフレームに 1 回呼ぶ。player は nullptr でない
            virtual void OnTriggerEnter([[maybe_unused]] ::PlayerActor* player) {}
            //! 入った次のフレームから、中に居続ける間は毎フレーム呼ぶ。player は nullptr でない
            virtual void OnTriggerStay([[maybe_unused]] ::PlayerActor* player) {}

        private:
            bool m_playerInside = false; // 前に CheckPlayer を呼んだ時に自機が中に居たか
        };
    } // namespace Level
} // namespace GL
