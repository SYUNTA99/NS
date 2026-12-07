#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/SubObjs/Collider.h"
#include "NSlib/Phys/Triangle.h"

#include <vector>

namespace NS
{
    namespace Phys
    {
        struct MeshShape;
    }
}

namespace NS
{
    class MeshCollider : public Collider
    {
    public:
        MeshCollider() noexcept = default;

        void SetShape(const Phys::MeshShape* shape) noexcept;
        [[nodiscard]] const Phys::MeshShape* Shape() const noexcept;

        [[nodiscard]] std::vector<Phys::Triangle> WorldTriangles(const Matrix& world) const;

        NS_REFLECT_BEGIN(MeshCollider, Collider)
        NS_GLOBAL_DEFAULT_ACCESSOR(bool, "当たり判定", IsCollisionEnabled(), SetCollisionEnabled)
        NS_REFLECT_END()

    private:
        // 資産の形を自分の位置・回転・拡縮で body 1 個として置く
        [[nodiscard]] JPH::BodyID SyncBody(Phys::PhysicsSystem& physics,
                                           JPH::BodyID current,
                                           const Matrix& world) override;

        const Phys::MeshShape* m_shape = nullptr;
    };
}
