#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Animation/Skeleton.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Core/Geometry/Vertex.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace NS
{
    //! 添字の一続きの範囲と、そこを描く素材の番号
    struct SubMesh
    {
        uint32 indexStart = 0;
        uint32 indexCount = 0;
        uint32 materialIndex = 0; //!< MeshGeometry::materials の番号
    };
    static_assert(sizeof(SubMesh) == 12);

    //! 元のファイルが持つ素材の値。色は線形の値で、テクスチャは .mesh と同じフォルダのファイル名 (空なら無し)
    struct MeshMaterial
    {
        std::string name;
        Float3 baseColor{1.0f, 1.0f, 1.0f};
        float baseAlpha = 1.0f;
        Float3 emissive{};          //!< 発光の色に強さを掛けた値
        std::string baseColorTexture;
        std::string normalTexture;  //!< 接線空間の法線テクスチャ。緑が上向き (glTF の決まり)
    };

    struct MeshGeometry
    {
        std::vector<StaticVertex> vertices;
        std::vector<uint32> indices;
        AABB bounds{};
        bool hasBounds = false;             // 有効なら D3DStaticMesh がこれを使い、無ければ頂点から算出
        std::vector<SubMesh> subMeshes;     //!< 空なら添字全体を 1 つの範囲として描き、ファイルの素材は無い
        std::vector<MeshMaterial> materials;
    };

    struct SkinnedMeshGeometry
    {
        std::vector<SkinnedVertex> vertices;
        std::vector<uint32> indices;
        std::vector<SubMesh> subMeshes;     //!< 空なら添字全体を 1 つの範囲として描き、ファイルの素材は無い
        std::vector<MeshMaterial> materials;
    };

    [[nodiscard]] MeshGeometry MakeCube(const Vector3& extents);

    [[nodiscard]] MeshGeometry MakePlane(const Vector2& extents);

    [[nodiscard]] MeshGeometry MakeSlope(float angleDegrees, const Vector3& extents);

    [[nodiscard]] MeshGeometry MakeSphere(float radius, uint32 rings = 16, uint32 segments = 32);

    [[nodiscard]] MeshGeometry MakeCapsule(float radius,
                                           float halfHeight,
                                           uint32 rings = 8,
                                           uint32 segments = 32);

    inline constexpr std::string_view COMPILED_MESH_SUFFIX = ".mesh";

    using SkinnedMeshData = std::pair<SkinnedMeshGeometry, Anim::Skeleton>;
    using CompiledMesh = std::variant<MeshGeometry, SkinnedMeshData>;

    [[nodiscard]] std::optional<CompiledMesh> LoadMeshData(std::span<const std::byte> bytes);

    // 変換済みの .mesh・.anim の形の決まり。GlbConverter が書き、LoadMeshData・LoadAnimData が読む
    // .mesh の並び: 識別子・版・種類 (0 静的, 1 スキン)・頂点・添字・範囲・素材、続けて静的は箱、スキンは骨格
    inline constexpr uint32 MODEL_ASSET_VERSION = 2;
    inline constexpr uint32 MESH_FILE_MAGIC = 0x4853454d; // MESH
    inline constexpr uint32 ANIM_FILE_MAGIC = 0x4d494e41; // ANIM
    inline constexpr std::size_t MAX_ANIM_SAMPLES = 1'000'000;
    inline constexpr std::size_t MAX_MESH_TEXT_LENGTH = 1024; //!< .mesh に書く素材の名前とファイル名の長さの上限
}
