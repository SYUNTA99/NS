#include "NSlib/CoreObject/SubObjs/MeshCollider.h"

#include "NSlib/Phys/MeshShape.h"
#include "NSlib/Phys/PhysicsSystem.h"

#include <algorithm>
#include <cmath>

namespace NS
{
    namespace
    {
        // 分解と組み直しの丸め誤差より 2 桁大きく取った、拡縮 1 あたりの許容差
        constexpr float k_ShearTolerance = 1.0e-4f;

        // 分解した拡縮と回転から 3x3 を組み直し、元と合わなければ歪みがある
        [[nodiscard]] bool HasShear(const Matrix& world, const AffineDecomposition& parts) noexcept
        {
            const Float4x4 rebuilt =
                (Matrix::Scale(parts.scale) * Matrix::CreateFromQuaternion(parts.rotation)).ToFloat4x4();
            const Float4x4 original = world.ToFloat4x4();
            const float tolerance = k_ShearTolerance * std::max({1.0f, parts.scale.x, parts.scale.y, parts.scale.z});
            for (int row = 0; row < 3; ++row)
            {
                for (int column = 0; column < 3; ++column)
                {
                    if (std::abs(rebuilt.m[row][column] - original.m[row][column]) > tolerance)
                    {
                        return true;
                    }
                }
            }
            return false;
        }
    }

    void MeshCollider::SetShape(const Phys::MeshShape* shape) noexcept
    {
        MarkShapeChanged();
        m_shape = shape;
    }

    const Phys::MeshShape* MeshCollider::Shape() const noexcept { return m_shape; }

    std::vector<Phys::Triangle> MeshCollider::WorldTriangles(const Matrix& world) const
    {
        if (m_shape == nullptr)
        {
            return {};
        }

        std::vector<Phys::Triangle> result;
        result.reserve(m_shape->triangles.size());
        const auto toWorld = [&world](const Float3& position) noexcept {
            return Vector3::Transform(Vector3{position}, world).ToFloat3();
        };
        for (const Phys::Triangle& tri : m_shape->triangles)
        {
            result.push_back(Phys::Triangle{toWorld(tri.v0), toWorld(tri.v1), toWorld(tri.v2)});
        }
        return result;
    }

    JPH::BodyID MeshCollider::SyncBody(Phys::PhysicsSystem& physics, JPH::BodyID current, const Matrix& world)
    {
        if (m_shape == nullptr)
        {
            return JPH::BodyID{};
        }

        const AffineDecomposition parts = DecomposeAffine(world);
        // 描画は 4x4 の行列で歪みまで出すので、形の共有をやめて世界座標の三角形から作り、描画と当たりを揃える
        if (HasShear(world, parts))
        {
            return physics.SyncMesh(current, WorldTriangles(world), Phys::k_TerrainObjectLayer);
        }

        const Phys::MeshShape& shared = *m_shape;
        return physics.SyncMeshShape(
            current, shared, parts.translation, parts.rotation, parts.scale, Phys::k_TerrainObjectLayer);
    }
}
