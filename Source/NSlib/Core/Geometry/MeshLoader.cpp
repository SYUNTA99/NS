#include "NSlib/Core/Geometry/MeshLoader.h"

#include <algorithm>
#include <bit>

namespace NS
{
    // 変換済みファイルは Windows/x64 向けのレイアウトで保存する。
    static_assert(std::endian::native == std::endian::little);
    static_assert(sizeof(Anim::BonePose) == 40u);

    namespace detail
    {
        bool ReadAssetSkeleton(AssetBinaryReader& reader, Anim::Skeleton& skeleton)
        {
            uint32 boneCount = 0;
            Float4x4 root{};
            if (!reader.Value(boneCount) || boneCount == 0 || boneCount > k_MaxBones || !reader.Value(root))
            {
                return false;
            }
            std::vector<Anim::Bone> bones(boneCount);
            for (uint32 i = 0; i < boneCount; ++i)
            {
                Anim::Bone& bone = bones[i];
                if (!reader.Array(bone.name) || !reader.Value(bone.parentIndex) ||
                    bone.parentIndex < -1 || bone.parentIndex >= static_cast<int>(i) ||
                    !reader.Value(bone.inverseBind) || !reader.Value(bone.bindLocal))
                {
                    return false;
                }
            }
            skeleton = Anim::Skeleton{std::move(bones)};
            skeleton.SetRootTransform(Matrix{root});
            return true;
        }
    }

    namespace
    {
        template <typename Mesh>
        bool ReadGeometry(detail::AssetBinaryReader& reader, Mesh& geometry)
        {
            return reader.Array(geometry.vertices) && !geometry.vertices.empty() &&
                   reader.Array(geometry.indices) && !geometry.indices.empty() && geometry.indices.size() % 3 == 0 &&
                   std::ranges::all_of(geometry.indices,
                       [&geometry](uint32 index) { return index < geometry.vertices.size(); });
        }
    }

    std::optional<CompiledMesh> LoadMeshData(std::span<const std::byte> bytes)
    {
        detail::AssetBinaryReader reader{bytes};
        uint8 type = 0;
        if (!reader.Header(detail::k_MeshFileMagic) || !reader.Value(type))
        {
            return std::nullopt;
        }
        if (type == 1)
        {
            SkinnedMeshData skinned;
            if (ReadGeometry(reader, skinned.first) && detail::ReadAssetSkeleton(reader, skinned.second) &&
                reader.Finished())
            {
                return CompiledMesh{std::move(skinned)};
            }
        }
        if (type == 0)
        {
            MeshGeometry geometry;
            uint8 hasBounds = 0;
            if (ReadGeometry(reader, geometry) && reader.Value(geometry.bounds) &&
                reader.Value(hasBounds) && hasBounds <= 1 && reader.Finished())
            {
                geometry.hasBounds = hasBounds != 0;
                return CompiledMesh{std::move(geometry)};
            }
        }
        return std::nullopt;
    }
}
