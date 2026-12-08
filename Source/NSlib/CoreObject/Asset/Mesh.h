#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Animation/Skeleton.h"
#include "NSlib/Core/Geometry/MeshGeometry.h"
#include "NSlib/Core/Geometry/SkinnedBounds.h"
#include "NSlib/CoreObject/Object.h"

#include <memory>
#include <string>
#include <vector>

namespace NS
{
    namespace Gfx
    {
        class D3DMesh;
        class D3DSkeletalMesh;
    }
    namespace Phys
    {
        struct MeshShape;
    }

    class Mesh : public Object
    {
    public:
        Mesh(std::string path,
             std::unique_ptr<Gfx::D3DMesh> mesh,
             std::unique_ptr<Phys::MeshShape> collision) noexcept;
        Mesh(std::string path,
             std::unique_ptr<Gfx::D3DSkeletalMesh> mesh,
             Anim::Skeleton skeleton,
             std::vector<BoneSphere> boneSpheres) noexcept;
        ~Mesh() noexcept override;

        [[nodiscard]] const std::string& Path() const noexcept;

        [[nodiscard]] Gfx::D3DMesh* D3D() const noexcept;
        [[nodiscard]] Phys::MeshShape* Collision() const noexcept;
        [[nodiscard]] const Anim::Skeleton* Skeleton() const noexcept;
        [[nodiscard]] const std::vector<BoneSphere>& BoneSpheres() const noexcept;
        //! D3D の描く形の局所の境界
        [[nodiscard]] const AABB* LocalBounds() const noexcept;
        [[nodiscard]] bool IsEmpty() const noexcept;

        //! 元のファイルの素材ごとの添字の範囲と、その素材の値を持たせる
        void SetSubMeshes(std::vector<SubMesh> subMeshes, std::vector<MeshMaterial> materials);
        //! 空なら添字全体を 1 つの範囲として描き、ファイルの素材は無い
        [[nodiscard]] const std::vector<SubMesh>& SubMeshes() const;
        [[nodiscard]] const std::vector<MeshMaterial>& Materials() const;

        NS_REFLECT_CLASS(Mesh, Object)

    private:
        std::string m_path;
        std::unique_ptr<Gfx::D3DMesh> m_mesh;
        std::unique_ptr<Phys::MeshShape> m_collision;
        Anim::Skeleton m_skeleton;
        std::vector<BoneSphere> m_boneSpheres;
        std::vector<SubMesh> m_subMeshes;
        std::vector<MeshMaterial> m_materials;
    };
}
