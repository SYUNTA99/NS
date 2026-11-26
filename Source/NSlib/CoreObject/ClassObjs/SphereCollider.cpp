#include "NSlib/CoreObject/ClassObjs/SphereCollider.h"
#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Sphere.h"

#include "NSlib/Phys/Capsule.h"
#include "NSlib/Phys/PhysicsSystem.h"

#include <algorithm>
#include <cmath>

namespace NS
{
    SphereCollider::SphereCollider(float radius) noexcept : m_radius(std::max(radius, 0.0f)) {}

    void SphereCollider::SetRadius(float radius) noexcept
    {
        MarkShapeChanged();
        m_radius = std::max(radius, 0.0f);
    }

    float SphereCollider::Radius() const noexcept { return m_radius; }

    void SphereCollider::SetCenterOffset(const Vector3& offset) noexcept
    {
        MarkShapeChanged();
        m_centerOffset = offset;
    }

    Vector3 SphereCollider::CenterOffset() const noexcept { return m_centerOffset; }

    Sphere SphereCollider::WorldSphere(const Matrix& world) const noexcept
    {
        const Vector3 center = Vector3::Transform(m_centerOffset, world);

        const Vector3 scale = DecomposeAffine(world).scale;
        return Sphere{center, m_radius * MaxAbsComponent(scale)};
    }

    AABB SphereCollider::WorldAABB(const Matrix& world) const noexcept
    {
        const Sphere s = WorldSphere(world);
        return AABB{s.center, Vector3{s.radius, s.radius, s.radius}};
    }

    bool SphereCollider::OverlapsCapsule(const Matrix& world, const Phys::Capsule& capsule) const noexcept
    {
        // 球は長さ 0 の線分。2 本の線分の距離が半径の和以下なら重なる
        const Sphere sphere = WorldSphere(world);
        const Phys::CapsuleSegment segment = Phys::MakeCapsuleSegment(capsule);
        const float reach = sphere.radius + std::max(capsule.radius, 0.0f);
        return SegmentSegmentDistanceSq(sphere.center, sphere.center, segment.a, segment.b) <= reach * reach;
    }

    JPH::BodyID SphereCollider::SyncBody(Phys::PhysicsSystem& physics, JPH::BodyID current, const Matrix& world)
    {
        return physics.SyncSphere(current, WorldSphere(world), Phys::k_TerrainObjectLayer);
    }
} // namespace NS
