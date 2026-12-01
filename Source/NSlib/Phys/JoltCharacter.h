#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>

namespace NS
{
    namespace Phys
    {
        class PhysicsSystem;

        //! 縦のカプセルか球 1 つを 1 フレームずつ動かす JPH::CharacterVirtual のラッパー
        class JoltCharacter : public NonCopyable
        {
        public:
            JoltCharacter(PhysicsSystem& physics, float radius, float halfHeight);
            ~JoltCharacter();

            void Resize(float radius, float halfHeight);

            void Step(const Vector3& position,
                      const Vector3& velocity,
                      float dt,
                      float maxStepHeight,
                      float maxSlopeRadians);

            [[nodiscard]] Vector3 Position() const;
            [[nodiscard]] Vector3 Velocity() const;
            //! 直近の Step 後に接地しているか
            [[nodiscard]] bool IsGrounded() const;
            //! 直近の Step で、渡した速度の向きへ進むのを遮った面の外向きの単位法線を引く
            [[nodiscard]] bool BlockingNormal(Vector3& outNormal) const;

        private:
            PhysicsSystem& m_physics;
            float m_radius = 0.4f;
            float m_halfHeight = 0.5f;
            JPH::Ref<JPH::CharacterVirtual> m_character;
            bool m_blocked = false;
            Vector3 m_blockNormal{0.0f, 0.0f, 0.0f};
        };

        //! 単位法線の Y 成分から、傾きが maxSlopeRadians 以下の登れる斜面かを判定する
        [[nodiscard]] bool IsWalkableNormal(float normalY, float maxSlopeRadians) noexcept;
    }
}
