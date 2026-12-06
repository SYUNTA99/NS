#pragma once

#include "NSlib/Core/Types.h"
#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/Core/Animation/Skeleton.h"
#include "NSlib/Core/Geometry/MeshGeometry.h"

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

    [[nodiscard]] bool HasGltfSkin(const GltfFileDesc& file);
    struct GltfContents
    {
        bool hasMesh = false;
        bool hasSkin = false;
        bool hasAnimation = false;
    };
    [[nodiscard]] std::optional<GltfContents> InspectGltf(const GltfFileDesc& file);

    [[nodiscard]] std::pair<SkinnedMeshGeometry, Anim::Skeleton> ParseGltfSkinnedMesh(const GltfFileDesc& file);

    [[nodiscard]] AnimSource ParseGltfAnimationSource(const GltfFileDesc& file);
    [[nodiscard]] std::vector<std::byte> EncodeMesh(const CompiledMesh& mesh);
    [[nodiscard]] std::vector<std::byte> EncodeAnim(const AnimSource& source);
}
