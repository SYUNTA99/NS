#include "NSlib/CoreObject/SubObjs/CapsuleCollider.h"
#include "NSlib/Core/AABB.h"

#include "NSlib/Phys/PhysicsSystem.h"

#include <algorithm>

namespace NS
{
    CapsuleCollider::CapsuleCollider(float radius, float halfHeight) noexcept
    {
        SetRadius(radius);
        SetHalfHeight(halfHeight);
    }

    void CapsuleCollider::SetRadius(float radius) noexcept
    {
        MarkShapeChanged();
        if (radius < 0.0f)
        {
            m_radius = 0.0f;
        }
        else
        {
            m_radius = radius;
        }
    }

    float CapsuleCollider::Radius() const noexcept { return m_radius; }

    void CapsuleCollider::SetHalfHeight(float halfHeight) noexcept
    {
        MarkShapeChanged();
        if (halfHeight < 0.0f)
        {
            m_halfHeight = 0.0f;
        }
        else
        {
            m_halfHeight = halfHeight;
        }
    }

    float CapsuleCollider::HalfHeight() const noexcept { return m_halfHeight; }

    void CapsuleCollider::SetCenterOffset(const Vector3& offset) noexcept
    {
        MarkShapeChanged();
        m_centerOffset = offset;
    }

    Vector3 CapsuleCollider::CenterOffset() const noexcept { return m_centerOffset; }

    void CapsuleCollider::SetLocalRotation(const Quaternion& rotation) noexcept
    {
        MarkShapeChanged();
        m_localRotation = rotation;
    }

    Quaternion CapsuleCollider::LocalRotation() const noexcept { return m_localRotation; }

    void CapsuleCollider::SetRotationEulerDegrees(const Vector3& eulerDegrees) noexcept
    {
        MarkShapeChanged();
        m_localRotation = EulerDegreesToQuaternion(eulerDegrees);
    }

    Vector3 CapsuleCollider::RotationEulerDegrees() const noexcept
    {
        return QuaternionToEulerDegrees(m_localRotation);
    }

    Phys::Capsule CapsuleCollider::WorldCapsule(const Matrix& world) const noexcept
    {
        const AffineDecomposition decomposed =
            DecomposeAffine(ShapeWorldMatrix(world, m_localRotation, m_centerOffset));
        return Phys::MakeScaledCapsule(
            decomposed.translation, decomposed.rotation, decomposed.scale, m_radius, m_halfHeight);
    }

    bool CapsuleCollider::OverlapsCapsule(const Matrix& world, const Phys::Capsule& capsule) const noexcept
    {
        const Phys::Capsule shape = WorldCapsule(world);
        const Phys::CapsuleSegment shapeSegment = Phys::MakeCapsuleSegment(shape);
        const Phys::CapsuleSegment segment = Phys::MakeCapsuleSegment(capsule);
        const float reach = shape.radius + std::max(capsule.radius, 0.0f);
        return SegmentSegmentDistanceSq(shapeSegment.a, shapeSegment.b, segment.a, segment.b) <= reach * reach;
    }

    AABB CapsuleCollider::WorldAABB(const Matrix& world) const noexcept
    {
        const Phys::Capsule capsule = WorldCapsule(world);
        const Vector3 tip = capsule.center + capsule.axis * capsule.halfHeight;
        const Vector3 base = capsule.center - capsule.axis * capsule.halfHeight;
        const Vector3 r{capsule.radius, capsule.radius, capsule.radius};
        const Vector3 lo = Vector3::Min(tip, base) - r;
        const Vector3 hi = Vector3::Max(tip, base) + r;
        return AABB{(lo + hi) * 0.5f, (hi - lo) * 0.5f};
    }

    JPH::BodyID CapsuleCollider::SyncBody(Phys::PhysicsSystem& physics, JPH::BodyID current, const Matrix& world)
    {
        return physics.SyncCapsule(current, WorldCapsule(world), Phys::k_TerrainObjectLayer);
    }
} // namespace NS
