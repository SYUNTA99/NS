#include "NSlib/CoreObject/ClassObjs/HitSensor.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/Phys/Capsule.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace NS
{
    namespace
    {
        // 分離軸の定理で向きのある箱どうしの重なりを見る。15 本の軸のどれかで離れていれば重ならない
        [[nodiscard]] bool BoxesOverlap(const OBB& lhs, const OBB& rhs) noexcept
        {
            const std::array<Vector3, 3> a{lhs.axisX, lhs.axisY, lhs.axisZ};
            const std::array<Vector3, 3> b{rhs.axisX, rhs.axisY, rhs.axisZ};
            const std::array<float, 3> ha{lhs.halfExtentX, lhs.halfExtentY, lhs.halfExtentZ};
            const std::array<float, 3> hb{rhs.halfExtentX, rhs.halfExtentY, rhs.halfExtentZ};
            const Vector3 t = rhs.center - lhs.center;

            const auto separated = [&](const Vector3& axis) {
                if (axis.LengthSquared() < 1.0e-10f)
                {
                    return false; // 平行な辺の外積。他の軸が受け持つ
                }
                float ra = 0.0f;
                float rb = 0.0f;
                for (std::size_t i = 0; i < 3; ++i)
                {
                    ra += ha[i] * std::abs(a[i].Dot(axis));
                    rb += hb[i] * std::abs(b[i].Dot(axis));
                }
                return std::abs(t.Dot(axis)) > ra + rb;
            };

            for (std::size_t i = 0; i < 3; ++i)
            {
                if (separated(a[i]) || separated(b[i]))
                {
                    return false;
                }
            }
            for (std::size_t i = 0; i < 3; ++i)
            {
                for (std::size_t j = 0; j < 3; ++j)
                {
                    if (separated(a[i].Cross(b[j])))
                    {
                        return false;
                    }
                }
            }
            return true;
        }

    } // namespace

    SensorVolume SensorVolume::Sphere(const Vector3& center, float radius) noexcept
    {
        SensorVolume volume{};
        volume.a = center;
        volume.b = center;
        volume.radius = std::max(radius, 0.0f);
        return volume;
    }

    SensorVolume SensorVolume::Capsule(const Phys::Capsule& capsule) noexcept
    {
        const Phys::CapsuleSegment segment = Phys::MakeCapsuleSegment(capsule);
        SensorVolume volume{};
        volume.a = segment.a;
        volume.b = segment.b;
        volume.radius = std::max(capsule.radius, 0.0f);
        return volume;
    }

    SensorVolume SensorVolume::Box(const OBB& box) noexcept
    {
        SensorVolume volume{};
        volume.isBox = true;
        volume.box = box;
        volume.a = box.center;
        volume.b = box.center;
        return volume;
    }

    AABB SensorVolume::Bounds() const noexcept
    {
        if (isBox)
        {
            return EnclosingAABB(box);
        }
        const Vector3 lo = Vector3::Min(a, b) - Vector3{radius, radius, radius};
        const Vector3 hi = Vector3::Max(a, b) + Vector3{radius, radius, radius};
        return AABB{(lo + hi) * 0.5f, (hi - lo) * 0.5f};
    }

    Vector3 SensorVolume::Center() const noexcept
    {
        if (isBox)
        {
            return box.center;
        }
        return (a + b) * 0.5f;
    }

    bool VolumesOverlap(const SensorVolume& lhs, const SensorVolume& rhs) noexcept
    {
        if (lhs.isBox && rhs.isBox)
        {
            return BoxesOverlap(lhs.box, rhs.box);
        }
        if (lhs.isBox)
        {
            return SegmentBoxDistanceSq(rhs.a, rhs.b, lhs.box) <= rhs.radius * rhs.radius;
        }
        if (rhs.isBox)
        {
            return SegmentBoxDistanceSq(lhs.a, lhs.b, rhs.box) <= lhs.radius * lhs.radius;
        }
        const float reach = lhs.radius + rhs.radius;
        return SegmentSegmentDistanceSq(lhs.a, lhs.b, rhs.a, rhs.b) <= reach * reach;
    }

    void ShapeHitSensor::SetSphere(float radius) noexcept
    {
        m_shape = HitSensorShape::Sphere;
        m_radius = std::max(radius, 0.0f);
    }

    void ShapeHitSensor::SetCapsule(float radius, float halfHeight) noexcept
    {
        m_shape = HitSensorShape::Capsule;
        m_radius = std::max(radius, 0.0f);
        m_halfHeight = std::max(halfHeight, 0.0f);
    }

    void ShapeHitSensor::SetBox(const Vector3& halfExtents) noexcept
    {
        m_shape = HitSensorShape::Box;
        m_boxHalfExtents =
            Vector3{std::max(halfExtents.x, 0.0f), std::max(halfExtents.y, 0.0f), std::max(halfExtents.z, 0.0f)};
    }

    SensorVolume ShapeHitSensor::WorldVolume(const Matrix& rootWorld) const noexcept
    {
        const AffineDecomposition parts = DecomposeAffine(rootWorld);
        const Vector3 center = Vector3::Transform(m_centerOffset, rootWorld);
        switch (m_shape)
        {
        case HitSensorShape::Capsule:
            return SensorVolume::Capsule(
                Phys::MakeScaledCapsule(center, parts.rotation, parts.scale, m_radius, m_halfHeight));
        case HitSensorShape::Box:
        {
            const Vector3 half{m_boxHalfExtents.x * std::abs(parts.scale.x),
                                   m_boxHalfExtents.y * std::abs(parts.scale.y),
                                   m_boxHalfExtents.z * std::abs(parts.scale.z)};
            return SensorVolume::Box(MakeOBB(center, parts.rotation, half));
        }
        case HitSensorShape::Sphere:
        default:
            return SensorVolume::Sphere(center, m_radius * MaxAbsComponent(parts.scale));
        }
    }

    FollowHitSensor::FollowHitSensor(SceneActor* owner,
                                     std::string name,
                                     uint8 kind,
                                     std::function<SensorVolume(const Matrix& rootWorld)> volume) noexcept
        : HitSensor(owner, std::move(name), kind), m_volume(std::move(volume))
    {}

    SensorVolume FollowHitSensor::WorldVolume(const Matrix& rootWorld) const noexcept
    {
        if (m_volume)
        {
            return m_volume(rootWorld);
        }
        NS_LOG_ERROR(Scene, "FollowHitSensor: 形を答える関数が空。根に長さ 0 の球を返す");
        return SensorVolume::Sphere(rootWorld.Translation(), 0.0f);
    }
} // namespace NS
