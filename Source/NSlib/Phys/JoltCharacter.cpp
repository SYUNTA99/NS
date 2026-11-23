#include "NSlib/Phys/JoltCharacter.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Phys/PhysicsSystem.h"
#include "NSlib/Phys/detail/JoltConversion.h"

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>

#include <algorithm>
#include <cmath>

namespace NS
{
    namespace Phys
    {
        namespace
        {
            // Jolt の既定値と同じ。浮きの判定もこの距離で切り、Jolt が触れていると数える距離と揃える
            constexpr float k_CollisionTolerance = 1.0e-3f;

            JPH::Vec3 CancelInto(JPH::Vec3Arg velocity, JPH::Vec3Arg normal)
            {
                const float into = velocity.Dot(normal);
                if (into >= 0.0f)
                {
                    return velocity;
                }
                return velocity - normal * into;
            }

            // 地形は動かないので、接地中の縦の速さは足元の面が決める。水平の速さは呼び手が操作で決めた値なので残し、
            // 面に沿うのに要る縦の速さだけを付ける。Jolt に面へ写させると、登りで水平の速さが縮んだまま持ち越される
            JPH::Vec3 AlongGround(const Vector3& requested, JPH::Vec3Arg groundNormal)
            {
                const JPH::Vec3 horizontal{requested.x, 0.0f, requested.z};
                return horizontal - JPH::Vec3::sAxisY() * (horizontal.Dot(groundNormal) / groundNormal.GetY());
            }

            JPH::Vec3 GroundedVelocity(JPH::Vec3Arg projected,
                                       const Vector3& requested,
                                       JPH::Vec3Arg groundNormal,
                                       bool landed,
                                       float maxSlopeRadians)
            {
                // Jolt が着地で面へ写した速度は、落ちる速さから生まれた坂を下る向きの速さを含むので使わない
                if (landed && requested.y <= 0.0f && IsWalkableNormal(groundNormal.GetY(), maxSlopeRadians))
                {
                    return AlongGround(requested, groundNormal);
                }
                return CancelInto(projected, groundNormal);
            }

            // Jolt の GetGroundNormal は登れない面の法線も平均に混ぜる。床と 45° の坂の境目で 22.5° の足場になり、
            // 登れる坂と読んで上向きの速さを付けたので、5 フレームごとに坂へ押し上げられて接地を失った
            // 登れる接触が無い時 (急な面に挟まれた時) は Jolt の平均を使う
            JPH::Vec3 WalkableGroundNormal(const JPH::CharacterVirtual& character, float maxSlopeRadians)
            {
                JPH::Vec3 sum = JPH::Vec3::sZero();
                for (const JPH::CharacterContact& contact : character.GetActiveContacts())
                {
                    if (contact.mHadCollision && !contact.mWasDiscarded &&
                        IsWalkableNormal(contact.mSurfaceNormal.GetY(), maxSlopeRadians))
                    {
                        sum += contact.mSurfaceNormal;
                    }
                }
                return sum.NormalizedOr(character.GetGroundNormal());
            }

            bool CastRayDown(const JPH::PhysicsSystem& system, JPH::RVec3Arg origin, float length, float& outDistance)
            {
                if (!IsPositive(length))
                {
                    return false;
                }

                const JPH::RRayCast ray{origin, JPH::Vec3{0.0f, -length, 0.0f}};
                JPH::RayCastResult hit;
                if (!system.GetNarrowPhaseQuery().CastRay(ray, hit))
                {
                    return false;
                }

                outDistance = hit.mFraction * length;
                return true;
            }

            JPH::Ref<JPH::CharacterVirtual> MakeCharacter(JPH::PhysicsSystem& system, float radius, float halfHeight)
            {
                NS_ASSERT(Physics, IsPositiveFinite(radius), "JoltCharacter: 半径が正でない ({})", radius);
                JPH::CharacterVirtualSettings settings;
                // 半長 0 は同じ半径の球。JPH::CapsuleShape は半長 0 を assert で断るので球で作る
                float supportHeight = halfHeight;
                if (halfHeight <= 0.0f)
                {
                    settings.mShape = new JPH::SphereShape(radius);
                    supportHeight = 0.0f;
                }
                else
                {
                    settings.mShape = new JPH::CapsuleShape(halfHeight, radius);
                }
                // 登れる坂の上限 mMaxSlopeAngle は、Step が呼び手から毎回受けて設定する
                settings.mCollisionTolerance = k_CollisionTolerance;
                // 地形はメッシュの三角形なので、Jolt は三角形を 1 枚ずつ調べ、隣の面の三角形の縁を急な面として返す。
                // 取り除かないと、坂の頂上の手前で向こう側の面の縁を壁と読み、前へ進む速さが消えた
                settings.mEnhancedInternalEdgeRemoval = true;
                settings.mSupportingVolume = JPH::Plane{JPH::Vec3::sAxisY(), -supportHeight};
                return new JPH::CharacterVirtual(&settings, JPH::RVec3::sZero(), JPH::Quat::sIdentity(), &system);
            }
        } // namespace

        JoltCharacter::JoltCharacter(PhysicsSystem& physics, float radius, float halfHeight)
            : m_physics(physics), m_radius(radius), m_halfHeight(halfHeight),
              m_character(MakeCharacter(physics.m_physicsSystem, radius, halfHeight))
        {}

        JoltCharacter::~JoltCharacter() = default;

        void JoltCharacter::Resize(float radius, float halfHeight)
        {
            if (radius == m_radius && halfHeight == m_halfHeight)
            {
                return;
            }

            m_radius = radius;
            m_halfHeight = halfHeight;
            m_character = MakeCharacter(m_physics.m_physicsSystem, radius, halfHeight);
        }

        void JoltCharacter::Step(const Vector3& position,
                                 const Vector3& velocity,
                                 float dt,
                                 float maxStepHeight,
                                 float maxSlopeRadians)
        {
            NS_ASSERT(Physics,
                      IsFinite(maxSlopeRadians) && maxSlopeRadians >= 0.0f && maxSlopeRadians <= k_Pi / 2.0f,
                      "JoltCharacter::Step: 登れる坂の上限が 0 以上 90° 以下でない ({})",
                      maxSlopeRadians);
            m_character->SetMaxSlopeAngle(maxSlopeRadians);
            // 前の Step の後に置き直された時は、前の接地と坂の向きは今の位置の物でない。
            // 呼び手は前の Step が返した位置の写しを渡すので、触っていなければビットまで同じ
            const Vector3 previous = Position();
            const bool placed = position.x != previous.x || position.y != previous.y || position.z != previous.z;
            const bool wasGrounded = IsGrounded() && !placed;
            const JPH::Vec3 groundNormalBefore = WalkableGroundNormal(*m_character, maxSlopeRadians);
            // 呼び手は前のフレームに返した速度に重力を足して渡す。上向きの速さが増えていなければジャンプではない
            const bool leavingGround = velocity.y > std::max(m_character->GetLinearVelocity().GetY(), 0.0f);
            m_character->SetPosition(ToJolt(position));
            JPH::Vec3 moveVelocity = ToJolt(velocity);
            if (wasGrounded && !leavingGround && IsWalkableNormal(groundNormalBefore.GetY(), maxSlopeRadians))
            {
                moveVelocity = AlongGround(velocity, groundNormalBefore);
            }
            m_character->SetLinearVelocity(moveVelocity);

            const float stepHeight = std::max(0.0f, maxStepHeight);
            // 半径 × (1 − cos 坂の上限) までの角は CharacterVirtual::Update が登れる面として滑り越える
            // WalkStairs には残りの高さだけを渡す。maxStepHeight の 25 cm をそのまま渡すと 45 cm の段まで登った
            const float slideUpHeight = m_radius * (1.0f - std::cos(maxSlopeRadians));
            JPH::CharacterVirtual::ExtendedUpdateSettings settings;
            settings.mWalkStairsStepUp = JPH::Vec3{0.0f, std::max(0.0f, stepHeight - slideUpHeight), 0.0f};
            // 坂を下る分は AlongGround が速さで付けるので吸い付けない
            // 吸い付けると床の端で角に沿って接地のまま沈み、コヨーテジャンプが 9 cm 低い所から出た
            settings.mStickToFloorStepDown = JPH::Vec3::sZero();
            m_character->ExtendedUpdate(dt,
                                        JPH::Vec3::sZero(),
                                        settings,
                                        JPH::BroadPhaseLayerFilter{},
                                        JPH::ObjectLayerFilter{},
                                        JPH::BodyFilter{},
                                        JPH::ShapeFilter{},
                                        m_physics.m_tempAllocator);

            // 呼出側が毎フレーム速度を足すので、面へ向かう分を抜かないと押し付けている間に溜まり、離したフレームに飛び出す
            // 補正で速度を削る前の、呼び手が進みたかった向きで遮った面を選ぶ
            m_blocked = false;
            const JPH::Vec3 wanted = ToJolt(velocity).NormalizedOr(JPH::Vec3::sZero());
            float mostOpposed = -k_Epsilon;
            for (const JPH::CharacterContact& contact : m_character->GetActiveContacts())
            {
                if (!contact.mHadCollision || contact.mWasDiscarded)
                {
                    continue;
                }
                const float facing = wanted.Dot(contact.mSurfaceNormal);
                if (facing < mostOpposed)
                {
                    mostOpposed = facing;
                    m_blocked = true;
                    m_blockNormal = FromJolt(contact.mSurfaceNormal);
                }
            }

            JPH::Vec3 correctedVelocity = m_character->GetLinearVelocity();
            if (IsGrounded())
            {
                correctedVelocity =
                    GroundedVelocity(correctedVelocity, velocity, WalkableGroundNormal(*m_character, maxSlopeRadians), !wasGrounded, maxSlopeRadians);
            }

            for (const JPH::CharacterContact& contact : m_character->GetActiveContacts())
            {
                // 予測だけで終わった接触は当たっていない。ここで速度を削ると触れてもいない壁で止まる
                if (!contact.mHadCollision || contact.mWasDiscarded)
                {
                    continue;
                }
                // 登れる斜面は接地の法線で処理済み。ここで水平化して打ち消すと登る速度まで消える。
                if (IsWalkableNormal(contact.mContactNormal.GetY(), maxSlopeRadians))
                {
                    continue;
                }

                // 急斜面は水平化して段差での跳ね上がりを防ぐ。天井は上向き速度を消すため法線をそのまま使う。
                JPH::Vec3 cancelNormal = contact.mContactNormal;
                if (cancelNormal.GetY() > 0.0f)
                {
                    cancelNormal =
                        JPH::Vec3{cancelNormal.GetX(), 0.0f, cancelNormal.GetZ()}.NormalizedOr(JPH::Vec3::sZero());
                }
                correctedVelocity = CancelInto(correctedVelocity, cancelNormal);
            }

            if (IsGrounded())
            {
                const JPH::Vec3 groundNormal = WalkableGroundNormal(*m_character, maxSlopeRadians);
                const bool standingOnWalkable = IsWalkableNormal(groundNormal.GetY(), maxSlopeRadians);
                // 登り坂に必要な上向き速度は保ち、角で跳ね上がった余剰分だけを消す。
                float alongGroundY = 0.0f;
                if (standingOnWalkable)
                {
                    alongGroundY = AlongGround(FromJolt(correctedVelocity), groundNormal).GetY();
                }
                correctedVelocity.SetY(std::min(correctedVelocity.GetY(), std::max(alongGroundY, 0.0f)));

                // 継ぎ目で浮いた身体を、足場の接点の高さまで戻す。低い床まで探すと端で沈む。
                const JPH::RVec3 bottomSphereCenter = m_character->GetPosition() - JPH::Vec3{0.0f, m_halfHeight, 0.0f};
                const float groundY = static_cast<float>(m_character->GetGroundPosition().GetY());
                const float rayLength = static_cast<float>(bottomSphereCenter.GetY()) - groundY + k_CollisionTolerance;
                float floorDistance = 0.0f;
                const bool floorAtFootHeight =
                    CastRayDown(m_physics.m_physicsSystem, bottomSphereCenter, rayLength, floorDistance);
                const bool hoveringOverFloor = floorAtFootHeight && floorDistance - m_radius > k_CollisionTolerance;
                // 前方の角で浮いた分は戻す。離れていく後方の角へ戻すと床の端で沈む。
                const JPH::Vec3 toGround = JPH::Vec3(m_character->GetGroundPosition() - bottomSphereCenter);
                const bool groundAhead = toGround.GetX() * velocity.x + toGround.GetZ() * velocity.z > 0.0f;
                const bool hoveringOverGroundAhead = groundAhead && toGround.Length() - m_radius > k_CollisionTolerance;
                // 足場の法線が登れない急さのフレームは戻さない。吸い付けると Jolt
                // が角だけを足場に数え直して接地から外れる 25 cm の段で 1 フレーム接地を失った
                if (standingOnWalkable && (hoveringOverFloor || hoveringOverGroundAhead))
                {
                    m_character->StickToFloor(JPH::Vec3{0.0f, -rayLength, 0.0f},
                                              JPH::BroadPhaseLayerFilter{},
                                              JPH::ObjectLayerFilter{},
                                              JPH::BodyFilter{},
                                              JPH::ShapeFilter{},
                                              m_physics.m_tempAllocator);
                }
            }
            m_character->SetLinearVelocity(correctedVelocity);
        }

        Vector3 JoltCharacter::Position() const { return FromJolt(m_character->GetPosition()); }

        Vector3 JoltCharacter::Velocity() const
        {
            return FromJolt(m_character->GetLinearVelocity());
        }

        bool JoltCharacter::IsGrounded() const
        {
            return m_character->GetGroundState() == JPH::CharacterBase::EGroundState::OnGround;
        }

        bool JoltCharacter::BlockingNormal(Vector3& outNormal) const
        {
            if (!m_blocked)
            {
                return false;
            }
            outNormal = m_blockNormal;
            return true;
        }

        bool IsWalkableNormal(float normalY, float maxSlopeRadians) noexcept
        {
            return normalY >= std::cos(maxSlopeRadians);
        }
    } // namespace Phys
} // namespace NS
