#include "NSlib/CoreObject/Asset/Mesh.h"

#include "NSlib/D3D11/D3DMesh.h"
#include "NSlib/D3D11/D3DSkeletalMesh.h"
#include "NSlib/Phys/MeshShape.h"

#include <utility>

namespace NS
{
    Mesh::Mesh(std::string path,
               std::unique_ptr<D3DMesh> mesh,
               std::unique_ptr<Phys::MeshShape> collision) noexcept
        : m_path(std::move(path)), m_mesh(std::move(mesh)), m_collision(std::move(collision))
    {}

    Mesh::Mesh(std::string path,
               std::unique_ptr<D3DSkeletalMesh> mesh,
               Anim::Skeleton skeleton,
               std::vector<BoneSphere> boneSpheres) noexcept
        : m_path(std::move(path)), m_mesh(std::move(mesh)), m_skeleton(std::move(skeleton)),
          m_boneSpheres(std::move(boneSpheres))
    {}

    Mesh::~Mesh() noexcept = default;

    const std::string& Mesh::Path() const noexcept
    {
        return m_path;
    }

    D3DMesh* Mesh::D3D() const noexcept
    {
        return m_mesh.get();
    }

    Phys::MeshShape* Mesh::Collision() const noexcept
    {
        return m_collision.get();
    }

    const Anim::Skeleton* Mesh::Skeleton() const noexcept
    {
        if (m_skeleton.BoneCount() == 0u)
        {
            return nullptr;
        }
        return &m_skeleton;
    }

    const std::vector<BoneSphere>& Mesh::BoneSpheres() const noexcept
    {
        return m_boneSpheres;
    }

    const AABB* Mesh::LocalBounds() const noexcept
    {
        const D3DMesh* mesh = D3D();
        if (mesh == nullptr)
        {
            return nullptr;
        }
        return &mesh->LocalBounds();
    }

    bool Mesh::IsEmpty() const noexcept
    {
        return m_mesh == nullptr && m_collision == nullptr && m_skeleton.BoneCount() == 0u;
    }

    void Mesh::SetSubMeshes(std::vector<SubMesh> subMeshes, std::vector<MeshMaterial> materials)
    {
        m_subMeshes = std::move(subMeshes);
        m_materials = std::move(materials);
    }

    const std::vector<SubMesh>& Mesh::SubMeshes() const
    {
        return m_subMeshes;
    }

    const std::vector<MeshMaterial>& Mesh::Materials() const
    {
        return m_materials;
    }
}
