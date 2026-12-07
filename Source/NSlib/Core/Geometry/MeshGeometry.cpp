#include "NSlib/Core/Geometry/MeshGeometry.h"
#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/Core/Types.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <type_traits>

namespace NS
{
    namespace
    {
        // 1 行 segments + 1 頂点で rows 行並んだ格子を、隣り合う 2 行ずつ三角形 2 枚の帯で繋ぐ
        void AppendLatticeIndices(uint32 rows, uint32 segments, std::vector<uint32>& outIndices)
        {
            const uint32 stride = segments + 1;
            outIndices.reserve(outIndices.size() + static_cast<std::size_t>(rows - 1) * segments * 6);
            for (uint32 row = 0; row + 1 < rows; ++row)
            {
                for (uint32 segment = 0; segment < segments; ++segment)
                {
                    const uint32 upper = row * stride + segment;
                    const uint32 lower = upper + stride;
                    outIndices.push_back(upper);
                    outIndices.push_back(lower);
                    outIndices.push_back(upper + 1);
                    outIndices.push_back(upper + 1);
                    outIndices.push_back(lower);
                    outIndices.push_back(lower + 1);
                }
            }
        }
    }

    MeshGeometry MakeCube(const Vector3& extents)
    {
        const float ex = extents.x;
        const float ey = extents.y;
        const float ez = extents.z;

        MeshGeometry geom;
        geom.vertices.reserve(24);

        geom.vertices.push_back({{ex, -ey, ez}, {0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}});
        geom.vertices.push_back({{ex, ey, ez}, {0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}});
        geom.vertices.push_back({{ex, ey, -ez}, {1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}});
        geom.vertices.push_back({{ex, -ey, -ez}, {1.0f, 1.0f}, {1.0f, 0.0f, 0.0f}});
        geom.vertices.push_back({{-ex, -ey, -ez}, {0.0f, 1.0f}, {-1.0f, 0.0f, 0.0f}});
        geom.vertices.push_back({{-ex, ey, -ez}, {0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}});
        geom.vertices.push_back({{-ex, ey, ez}, {1.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}});
        geom.vertices.push_back({{-ex, -ey, ez}, {1.0f, 1.0f}, {-1.0f, 0.0f, 0.0f}});
        geom.vertices.push_back({{-ex, ey, ez}, {0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}});
        geom.vertices.push_back({{-ex, ey, -ez}, {0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}});
        geom.vertices.push_back({{ex, ey, -ez}, {1.0f, 0.0f}, {0.0f, 1.0f, 0.0f}});
        geom.vertices.push_back({{ex, ey, ez}, {1.0f, 1.0f}, {0.0f, 1.0f, 0.0f}});
        geom.vertices.push_back({{-ex, -ey, -ez}, {0.0f, 1.0f}, {0.0f, -1.0f, 0.0f}});
        geom.vertices.push_back({{-ex, -ey, ez}, {0.0f, 0.0f}, {0.0f, -1.0f, 0.0f}});
        geom.vertices.push_back({{ex, -ey, ez}, {1.0f, 0.0f}, {0.0f, -1.0f, 0.0f}});
        geom.vertices.push_back({{ex, -ey, -ez}, {1.0f, 1.0f}, {0.0f, -1.0f, 0.0f}});
        geom.vertices.push_back({{ex, -ey, ez}, {0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}});
        geom.vertices.push_back({{ex, ey, ez}, {0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}});
        geom.vertices.push_back({{-ex, ey, ez}, {1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}});
        geom.vertices.push_back({{-ex, -ey, ez}, {1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}});
        geom.vertices.push_back({{-ex, -ey, -ez}, {0.0f, 1.0f}, {0.0f, 0.0f, -1.0f}});
        geom.vertices.push_back({{-ex, ey, -ez}, {0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}});
        geom.vertices.push_back({{ex, ey, -ez}, {1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}});
        geom.vertices.push_back({{ex, -ey, -ez}, {1.0f, 1.0f}, {0.0f, 0.0f, -1.0f}});

        geom.indices = {
            0,  2,  1,  0,  3,  2,
            4,  6,  5,  4,  7,  6,
            8,  10, 9,  8,  11, 10,
            12, 14, 13, 12, 15, 14,
            16, 17, 18, 16, 18, 19,
            20, 21, 22, 20, 22, 23,
        };
        return geom;
    }

    MeshGeometry MakePlane(const Vector2& extents)
    {
        const float ex = extents.x;
        const float ez = extents.y;

        MeshGeometry geom;
        geom.vertices = {
            {{-ex, 0.0f, ez}, {0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}},
            {{ex, 0.0f, ez}, {1.0f, 0.0f}, {0.0f, 1.0f, 0.0f}},
            {{ex, 0.0f, -ez}, {1.0f, 1.0f}, {0.0f, 1.0f, 0.0f}},
            {{-ex, 0.0f, -ez}, {0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}},
        };
        geom.indices = {0, 1, 2, 0, 2, 3};
        return geom;
    }

    MeshGeometry MakeSlope(float angleDegrees, const Vector3& extents)
    {
        const float ex = extents.x;
        const float ey = extents.y;
        const float ez = extents.z;

        const float angleRad = DegreesToRadians(angleDegrees);
        const float rawHeight = std::tan(angleRad) * (2.0f * ez);
        const float height = std::min(rawHeight, 2.0f * ey);

        const float yBottom = -ey;
        const float yTop = -ey + height;

        const float c = std::cos(angleRad);
        const float s = std::sin(angleRad);

        MeshGeometry geom;
        geom.vertices.reserve(18);

        geom.vertices.push_back({{-ex, yBottom, -ez}, {0.0f, 1.0f}, {0.0f, c, -s}});
        geom.vertices.push_back({{ex, yBottom, -ez}, {1.0f, 1.0f}, {0.0f, c, -s}});
        geom.vertices.push_back({{ex, yTop, ez}, {1.0f, 0.0f}, {0.0f, c, -s}});
        geom.vertices.push_back({{-ex, yTop, ez}, {0.0f, 0.0f}, {0.0f, c, -s}});

        geom.vertices.push_back({{-ex, yBottom, -ez}, {0.0f, 0.0f}, {0.0f, -1.0f, 0.0f}});
        geom.vertices.push_back({{-ex, yBottom, ez}, {0.0f, 1.0f}, {0.0f, -1.0f, 0.0f}});
        geom.vertices.push_back({{ex, yBottom, ez}, {1.0f, 1.0f}, {0.0f, -1.0f, 0.0f}});
        geom.vertices.push_back({{ex, yBottom, -ez}, {1.0f, 0.0f}, {0.0f, -1.0f, 0.0f}});

        geom.vertices.push_back({{-ex, yBottom, ez}, {0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}});
        geom.vertices.push_back({{-ex, yTop, ez}, {0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}});
        geom.vertices.push_back({{ex, yTop, ez}, {1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}});
        geom.vertices.push_back({{ex, yBottom, ez}, {1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}});

        geom.vertices.push_back({{-ex, yBottom, -ez}, {0.0f, 1.0f}, {-1.0f, 0.0f, 0.0f}});
        geom.vertices.push_back({{-ex, yBottom, ez}, {1.0f, 1.0f}, {-1.0f, 0.0f, 0.0f}});
        geom.vertices.push_back({{-ex, yTop, ez}, {1.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}});

        geom.vertices.push_back({{ex, yBottom, -ez}, {0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}});
        geom.vertices.push_back({{ex, yTop, ez}, {1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}});
        geom.vertices.push_back({{ex, yBottom, ez}, {1.0f, 1.0f}, {1.0f, 0.0f, 0.0f}});

        geom.indices = {
            0, 3, 2, 0, 2, 1, 4, 7, 6, 4, 6, 5, 8, 10, 9, 8, 11, 10, 12, 13, 14, 15, 16, 17,
        };

        return geom;
    }

    MeshGeometry MakeSphere(float radius, uint32 rings, uint32 segments)
    {
        rings = std::max(rings, 2u);
        segments = std::max(segments, 3u);

        MeshGeometry geom;
        geom.vertices.reserve(static_cast<std::size_t>(rings + 1) * (segments + 1));

        // 経線の継ぎ目で u が 0 と 1 に割れるよう、一周した先にもう 1 列重ねて置く
        for (uint32 ring = 0; ring <= rings; ++ring)
        {
            const float v = static_cast<float>(ring) / static_cast<float>(rings);
            const float phi = v * PI;
            const float y = std::cos(phi);
            const float ringRadius = std::sin(phi);
            for (uint32 segment = 0; segment <= segments; ++segment)
            {
                const float u = static_cast<float>(segment) / static_cast<float>(segments);
                const float theta = u * PI * 2.0f;
                const Vector3 normal{ringRadius * std::sin(theta), y, ringRadius * std::cos(theta)};
                geom.vertices.push_back(
                    {{normal.x * radius, normal.y * radius, normal.z * radius}, {u, v}, normal.ToFloat3()});
            }
        }

        AppendLatticeIndices(rings + 1, segments, geom.indices);
        return geom;
    }

    MeshGeometry MakeCapsule(float radius, float halfHeight, uint32 rings, uint32 segments)
    {
        radius = std::max(radius, 0.0f);
        halfHeight = std::max(halfHeight, 0.0f);
        rings = std::max(rings, 1u);
        segments = std::max(segments, 3u);

        const float quarterArc = radius * PI * 0.5f;
        const float meridian = 2.0f * quarterArc + 2.0f * halfHeight;

        const uint32 rows = 2 * (rings + 1);
        const uint32 stride = segments + 1;
        MeshGeometry geom;
        geom.vertices.reserve(static_cast<std::size_t>(rows) * stride);
        for (uint32 row = 0; row < rows; ++row)
        {
            uint32 step = row;
            float centerY = halfHeight;
            float phiStart = 0.0f;
            float arcBefore = 0.0f;
            if (row > rings)
            {
                step = row - (rings + 1);
                centerY = -halfHeight;
                phiStart = PI * 0.5f;
                arcBefore = quarterArc + 2.0f * halfHeight;
            }
            const float t = static_cast<float>(step) / static_cast<float>(rings);
            const float phi = phiStart + t * PI * 0.5f;
            const float y = std::cos(phi);
            const float ringRadius = std::sin(phi);
            float v = 0.0f;
            if (meridian > 0.0f)
            {
                v = (arcBefore + t * quarterArc) / meridian;
            }

            // 経線の継ぎ目で u が 0 と 1 に割れるよう、一周した先にもう 1 列重ねて置く
            for (uint32 segment = 0; segment <= segments; ++segment)
            {
                const float u = static_cast<float>(segment) / static_cast<float>(segments);
                const float theta = u * PI * 2.0f;
                const Vector3 normal{ringRadius * std::sin(theta), y, ringRadius * std::cos(theta)};
                geom.vertices.push_back(
                    {{normal.x * radius, normal.y * radius + centerY, normal.z * radius}, {u, v}, normal.ToFloat3()});
            }
        }

        AppendLatticeIndices(rows, segments, geom.indices);
        return geom;
    }

    // 変換済みファイルは Windows/x64 向けのレイアウトで保存する。
    static_assert(std::endian::native == std::endian::little);
    static_assert(sizeof(Anim::BonePose) == 40u);

    namespace
    {
        bool ReadBytes(std::span<const std::byte>& bytes, void* output, std::size_t size)
        {
            if (size > bytes.size())
            {
                return false;
            }
            if (size != 0)
            {
                std::memcpy(output, bytes.data(), size);
                bytes = bytes.subspan(size);
            }
            return true;
        }

        template <typename T>
        bool ReadValue(std::span<const std::byte>& bytes, T& value)
        {
            static_assert(std::is_trivially_copyable_v<T>);
            return ReadBytes(bytes, &value, sizeof(value));
        }

        template <typename Buffer>
        bool ReadArray(std::span<const std::byte>& bytes, Buffer& elements,
                       std::size_t maximum = std::numeric_limits<std::size_t>::max())
        {
            using T = typename Buffer::value_type;
            static_assert(std::is_trivially_copyable_v<T>);
            uint64 count = 0;
            if (!ReadValue(bytes, count) || count > maximum || count > bytes.size() / sizeof(T))
            {
                return false;
            }
            elements.resize(static_cast<std::size_t>(count));
            return ReadBytes(bytes, elements.data(), elements.size() * sizeof(T));
        }

        bool ReadHeader(std::span<const std::byte>& bytes, uint32 expected)
        {
            uint32 magic = 0;
            uint32 version = 0;
            return ReadValue(bytes, magic) && ReadValue(bytes, version) &&
                   magic == expected && version == MODEL_ASSET_VERSION;
        }

        bool ReadAssetSkeleton(std::span<const std::byte>& bytes, Anim::Skeleton& skeleton)
        {
            uint32 boneCount = 0;
            Float4x4 root{};
            if (!ReadValue(bytes, boneCount) || boneCount == 0 || boneCount > MAX_BONES || !ReadValue(bytes, root))
            {
                return false;
            }
            std::vector<Anim::Bone> bones(boneCount);
            for (uint32 i = 0; i < boneCount; ++i)
            {
                Anim::Bone& bone = bones[i];
                if (!ReadArray(bytes, bone.name) || !ReadValue(bytes, bone.parentIndex) ||
                    bone.parentIndex < -1 || bone.parentIndex >= static_cast<int>(i) ||
                    !ReadValue(bytes, bone.inverseBind) || !ReadValue(bytes, bone.bindLocal))
                {
                    return false;
                }
            }
            skeleton = Anim::Skeleton{std::move(bones)};
            skeleton.SetRootTransform(Matrix{root});
            return true;
        }

        bool IsFinite(const Float3& value)
        {
            return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
        }

        bool ReadMaterial(std::span<const std::byte>& bytes, MeshMaterial& material)
        {
            return ReadArray(bytes, material.name, MAX_MESH_TEXT_LENGTH) && ReadValue(bytes, material.baseColor) &&
                   ReadValue(bytes, material.baseAlpha) && ReadValue(bytes, material.emissive) &&
                   ReadArray(bytes, material.baseColorTexture, MAX_MESH_TEXT_LENGTH) &&
                   ReadArray(bytes, material.normalTexture, MAX_MESH_TEXT_LENGTH) && IsFinite(material.baseColor) &&
                   std::isfinite(material.baseAlpha) && IsFinite(material.emissive);
        }

        // 範囲は添字の先頭から順に隙間も重なりも無く並ぶ。描く側は範囲ごとに DrawIndexed するので、
        // 添字の外と、三角形の途中で切れる範囲を断る
        bool AreSubMeshesValid(std::span<const SubMesh> subMeshes, std::size_t indexCount, std::size_t materialCount)
        {
            std::size_t next = 0;
            for (const SubMesh& subMesh : subMeshes)
            {
                if (subMesh.indexStart != next || subMesh.indexCount == 0 || subMesh.indexCount % 3 != 0 ||
                    subMesh.indexCount > indexCount - next || subMesh.materialIndex >= materialCount)
                {
                    return false;
                }
                next += subMesh.indexCount;
            }
            return subMeshes.empty() || next == indexCount;
        }

        template <typename Mesh>
        bool ReadGeometry(std::span<const std::byte>& bytes, Mesh& geometry)
        {
            if (!ReadArray(bytes, geometry.vertices) || geometry.vertices.empty() ||
                !ReadArray(bytes, geometry.indices) || geometry.indices.empty() ||
                !std::ranges::all_of(geometry.indices,
                                     [&geometry](uint32 index) { return index < geometry.vertices.size(); }) ||
                !ReadArray(bytes, geometry.subMeshes))
            {
                return false;
            }
            // 素材は長さの違う文字列を持つので 1 つずつ読む。壊れた数で大きく確保しないよう、
            // 数の上限は残りのバイト数を 1 つの素材の最小のバイト数 (文字列 3 つが空の時) で割った数で抑える
            constexpr std::size_t MIN_MATERIAL_BYTES =
                sizeof(uint64) * 3 + sizeof(Float3) * 2 + sizeof(float);
            uint64 materialCount = 0;
            if (!ReadValue(bytes, materialCount) || materialCount > bytes.size() / MIN_MATERIAL_BYTES)
            {
                return false;
            }
            geometry.materials.resize(static_cast<std::size_t>(materialCount));
            for (MeshMaterial& material : geometry.materials)
            {
                if (!ReadMaterial(bytes, material))
                {
                    return false;
                }
            }
            return AreSubMeshesValid(geometry.subMeshes, geometry.indices.size(), geometry.materials.size());
        }

        bool ReadClip(std::span<const std::byte>& bytes, Anim::AnimClip& clip)
        {
            // 中身の正しさは GlbConverter が保存の前に確かめる。ここでは配列の外を読まない事だけを確かめる
            // (時刻を引く FindSegment は、時刻が 2 つ以上・有限・昇順な事を前提に番号を計算する。
            // 非数があると is_sorted が真のまま比べ方が崩れ、末尾の後ろを読む)
            // 長さは再生の時刻を割る数なので、有限で 0 より大きい事を確かめる
            uint32 trackCount = 0;
            if (!ReadArray(bytes, clip.name) || !ReadValue(bytes, clip.duration) || !std::isfinite(clip.duration) ||
                clip.duration <= 0.0f ||
                !ReadArray(bytes, clip.poseTimes, MAX_ANIM_SAMPLES) || clip.poseTimes.size() < 2 ||
                !std::ranges::all_of(clip.poseTimes, [](float time) { return std::isfinite(time); }) ||
                !std::ranges::is_sorted(clip.poseTimes) || !ReadValue(bytes, trackCount) || trackCount > MAX_BONES)
            {
                return false;
            }
            clip.tracks.resize(trackCount);
            for (Anim::BoneTrack& track : clip.tracks)
            {
                if (!ReadArray(bytes, track.boneName) || !ReadValue(bytes, track.channels) ||
                    !ReadArray(bytes, track.poses, clip.poseTimes.size()) || track.poses.size() != clip.poseTimes.size())
                {
                    return false;
                }
            }
            return true;
        }
    }

    std::optional<CompiledMesh> LoadMeshData(std::span<const std::byte> bytes)
    {
        uint8 type = 0;
        if (!ReadHeader(bytes, MESH_FILE_MAGIC) || !ReadValue(bytes, type))
        {
            return std::nullopt;
        }
        if (type == 1)
        {
            SkinnedMeshData skinned;
            if (ReadGeometry(bytes, skinned.first) && ReadAssetSkeleton(bytes, skinned.second) &&
                bytes.empty())
            {
                return CompiledMesh{std::move(skinned)};
            }
        }
        if (type == 0)
        {
            MeshGeometry geometry;
            uint8 hasBounds = 0;
            if (ReadGeometry(bytes, geometry) && ReadValue(bytes, geometry.bounds) &&
                ReadValue(bytes, hasBounds) && bytes.empty())
            {
                geometry.hasBounds = hasBounds != 0;
                return CompiledMesh{std::move(geometry)};
            }
        }
        return std::nullopt;
    }

    // .mesh と .anim は骨の並びを同じ書式で持つので、読む処理をこのファイルの 1 か所に置く
    std::optional<AnimSource> LoadAnimData(std::span<const std::byte> bytes)
    {
        AnimSource source;
        uint32 clipCount = 0;
        // クリップの無いファイルは断る。AssetManager は名前の無いクリップの指定に先頭のクリップを渡す
        if (!ReadHeader(bytes, ANIM_FILE_MAGIC) || !ReadAssetSkeleton(bytes, source.skeleton) ||
            !ReadValue(bytes, clipCount) || clipCount == 0)
        {
            return std::nullopt;
        }
        for (uint32 i = 0; i < clipCount; ++i)
        {
            Anim::AnimClip clip;
            if (!ReadClip(bytes, clip))
            {
                return std::nullopt;
            }
            source.animations.push_back(std::move(clip));
        }
        if (!bytes.empty())
        {
            return std::nullopt;
        }
        return source;
    }
}
