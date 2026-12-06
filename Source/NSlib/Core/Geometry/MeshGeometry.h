#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Animation/Skeleton.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Core/Geometry/Vertex.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace NS
{
    struct MeshGeometry
    {
        std::vector<StaticVertex> vertices;
        std::vector<uint32> indices;
        AABB bounds{};
        bool hasBounds = false;             // 有効なら D3DStaticMesh がこれを使い、無ければ頂点から算出
    };

    struct SkinnedMeshGeometry
    {
        std::vector<SkinnedVertex> vertices;
        std::vector<uint32> indices;
    };

    [[nodiscard]] MeshGeometry MakeCube(const Vector3& extents);

    [[nodiscard]] MeshGeometry MakePlane(const Vector2& extents);

    [[nodiscard]] MeshGeometry MakeSlope(float angleDegrees, const Vector3& extents);

    [[nodiscard]] MeshGeometry MakeSphere(float radius, uint32 rings = 16, uint32 segments = 32);

    [[nodiscard]] MeshGeometry MakeCapsule(float radius,
                                           float halfHeight,
                                           uint32 rings = 8,
                                           uint32 segments = 32);

    inline constexpr std::string_view k_CompiledMeshSuffix = ".mesh";

    using SkinnedMeshData = std::pair<SkinnedMeshGeometry, Anim::Skeleton>;
    using CompiledMesh = std::variant<MeshGeometry, SkinnedMeshData>;

    [[nodiscard]] std::optional<CompiledMesh> LoadMeshData(std::span<const std::byte> bytes);

    // 変換済みの .mesh・.anim の形の決まり。GlbConverter が書き、LoadMeshData・LoadAnimData が読む
    inline constexpr uint32 k_ModelAssetVersion = 1;
    inline constexpr uint32 k_MeshFileMagic = 0x4853454d; // MESH
    inline constexpr uint32 k_AnimFileMagic = 0x4d494e41; // ANIM
    inline constexpr std::size_t k_MaxAnimSamples = 1'000'000;
}
