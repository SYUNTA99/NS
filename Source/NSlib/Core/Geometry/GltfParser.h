#pragma once

#include "NSlib/Core/Types.h"
#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/Core/Animation/Skeleton.h"
#include "NSlib/Core/Geometry/MeshPrimitives.h"
#include "NSlib/Core/Geometry/Vertex.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace NS
{
    //! 読み込み済みの glTF 1 件と、外部のファイルを読む方法
    struct GltfFileDesc
    {
        std::span<const std::byte> bytes;
        std::string_view name;
        std::string_view baseDirectory;
        std::function<std::optional<std::vector<std::byte>>(std::string_view path)> readFile;
    };

    [[nodiscard]] MeshGeometry ParseGltfMesh(const GltfFileDesc& file);

    struct SkinnedMeshGeometry
    {
        std::vector<SkinnedVertex> vertices;
        std::vector<uint32> indices;
    };

    [[nodiscard]] bool HasGltfSkin(const GltfFileDesc& file);

    [[nodiscard]] std::pair<SkinnedMeshGeometry, Anim::Skeleton> ParseGltfSkinnedMesh(const GltfFileDesc& file);

    //! スキニング情報に依存しないアニメーションデータの読み込み結果
    struct AnimSource
    {
        Anim::Skeleton skeleton;
        std::vector<Anim::AnimClip> animations;

        [[nodiscard]] bool IsValid() const noexcept { return skeleton.BoneCount() > 0 && !animations.empty(); }
    };

    [[nodiscard]] AnimSource ParseGltfAnimationSource(const GltfFileDesc& file);
}
