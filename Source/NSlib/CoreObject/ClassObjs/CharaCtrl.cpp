#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/ClassObjs/Transform.h"
#include "NSlib/Phys/JoltCharacter.h"
#include "NSlib/Phys/PhysicsSystem.h"

#include <cmath>

namespace
{
    // 寸法の欄へ書く値。負は 0、有限でなければ書く前の値
    float NonNegativeLength(float value, float current) noexcept
    {
        if (!std::isfinite(value))
        {
            return current;
        }
        if (value < 0.0f)
        {
            return 0.0f;
        }
        return value;
    }
} // namespace

namespace NS
{
    void CharaCtrl::SetCapsuleRadius(float radius) noexcept
    {
        // 半径 0 以下の体は作れない。断る NS_ASSERT は Release で消える
        if (IsPositiveFinite(radius))
        {
            m_radius = radius;
        }
    }

    void CharaCtrl::SetStandingHalfHeight(float halfHeight) noexcept
    {
        m_standingHalfHeight = NonNegativeLength(halfHeight, m_standingHalfHeight);
    }

    float CharaCtrl::CapsuleHalfHeight() const noexcept
    {
        // 移動と裁定はどちらもここから寸法を引くので、球にしている間は両方が同じ球で当たる
        if (m_sphereShape)
        {
            return 0.0f;
        }
        return StandingHalfHeight();
    }

    Phys::Capsule CharaCtrl::CapsuleAt(const Vector3& rootPosition) const noexcept
    {
        // 軸は +Y 固定、中心は根。Move が JoltCharacter へ渡す (半径, 半分の高さ) と同じ 2 つの値から組む
        return Phys::Capsule{rootPosition, Vector3::UnitY, CapsuleHalfHeight(), CapsuleRadius()};
    }

    Phys::Capsule CharaCtrl::WorldCapsule() const noexcept
    {
        if (m_pose == nullptr)
        {
            return CapsuleAt(Vector3{0.0f, 0.0f, 0.0f});
        }
        return CapsuleAt(m_pose->Position());
    }

    void CharaCtrl::SetSphereShape(bool sphere) noexcept { m_sphereShape = sphere; }

    Vector3 CharaCtrl::LateralVelocity() const noexcept
    {
        // 8 m/s を減速度 40 で止めると、最後のフレームに 6×10⁻⁷ m/s の端数が残る
        // 0 と読まないと、止まったかの判定が 1 フレーム遅れる
        if (IsNearlyZeroHorizontal(m_velocity))
        {
            return Vector3{0.0f, 0.0f, 0.0f};
        }
        return Vector3{m_velocity.x, 0.0f, m_velocity.z};
    }

    void CharaCtrl::SetVelocity(const Vector3& v) noexcept
    {
        NS_ASSERT(Scene, IsFinite(v), "CharaCtrl::SetVelocity: 速度が有限でない");
        m_velocity = v;
    }

    void CharaCtrl::SetLateralVelocity(const Vector3& v) noexcept
    {
        NS_ASSERT(Scene, IsFinite(HorizontalPart(v)), "CharaCtrl::SetLateralVelocity: 水平の速度が有限でない");
        m_velocity.x = v.x;
        m_velocity.z = v.z;
    }

    void CharaCtrl::SetVerticalVelocity(float y) noexcept
    {
        NS_ASSERT(Scene, std::isfinite(y), "CharaCtrl::SetVerticalVelocity: 縦の速度が有限でない");
        m_velocity.y = y;
    }

    void CharaCtrl::SetGrounded(bool grounded) noexcept
    {
        m_wasGrounded = grounded;
        m_isGrounded = grounded;
    }

    void CharaCtrl::Gravity(float gravity, float dt) noexcept
    {
        // 非有限の重力と経過秒は AddGravity が捨てる。有限どうしの掛け算の溢れはここでは見ない
        // 重力の大きさの範囲は、重力を調整値として持つ側が受け持つ
        Phys::AddGravity(m_velocity, -gravity, dt);
    }

    // 天井の当たりは持たない。JoltCharacter が接触面へ速度を射影するので、
    // 天井に当たったフレームの上向き速度は Move を抜けた時点で 0 になっている
    void CharaCtrl::Move(float dt, float maxStepHeight, float maxSlopeRadians) noexcept
    {
        NS_ASSERT(Scene, m_pose != nullptr, "CharaCtrl::Move: 動かす根を受け取っていない");
        m_wasGrounded = m_isGrounded;
        Phys::PhysicsSystem* physics = GetPhysicsSystem();
        if (physics == nullptr)
        {
            // Scene に居ない間は地形を見ず、知らせも出さない
            m_pose->SetPosition(m_pose->Position() + m_velocity * dt);
            m_isGrounded = false;
            m_isBlocked = false;
            m_blockNormal = Vector3{0.0f, 0.0f, 0.0f};
            return;
        }

        const float radius = CapsuleRadius();
        const float halfHeight = CapsuleHalfHeight();
        // 当たる PhysicsSystem は作る時に決まって変わらないので、m_character を作り直さない
        if (m_character == nullptr)
        {
            m_character = std::make_unique<Phys::JoltCharacter>(*physics, radius, halfHeight);
        }
        m_character->Resize(radius, halfHeight);

        m_character->Step(m_pose->Position(), m_velocity, dt, maxStepHeight, maxSlopeRadians);

        const Vector3 position = m_character->Position();
        const Vector3 velocity = m_character->Velocity();
        NS_ASSERT(Scene, IsFinite(position), "CharaCtrl::Move: 地形に当てた位置が有限でない");
        NS_ASSERT(Scene, IsFinite(velocity), "CharaCtrl::Move: 地形に当てた速度が有限でない");
        m_pose->SetPosition(position);
        m_velocity = velocity;
        m_isGrounded = m_character->IsGrounded();
        Vector3 blockNormal{0.0f, 0.0f, 0.0f};
        m_isBlocked = m_character->BlockingNormal(blockNormal);
        m_blockNormal = Vector3{0.0f, 0.0f, 0.0f};
        if (m_isBlocked)
        {
            m_blockNormal = blockNormal;
        }

        // 発火は位置・速度・接地を書き終えた後。途中で呼ぶと購読側がそのフレームだけ古い値を読む
        if (!m_wasGrounded && m_isGrounded)
        {
            m_events.onGroundEnter.Invoke();
        }
        else if (m_wasGrounded && !m_isGrounded)
        {
            m_events.onGroundExit.Invoke();
        }
    }
} // namespace NS
