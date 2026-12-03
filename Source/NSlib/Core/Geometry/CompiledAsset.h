#pragma once

#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/Core/Geometry/MeshPrimitives.h"

#include <optional>
#include <string_view>
#include <utility>
#include <variant>

namespace NS
{
    inline constexpr std::string_view k_CompiledMeshSuffix = ".nsmesh";
    inline constexpr std::string_view k_CompiledMotionSuffix = ".nsmotion";

    using SkinnedMeshData = std::pair<SkinnedMeshGeometry, Anim::Skeleton>;
    using CompiledMesh = std::variant<MeshGeometry, SkinnedMeshData>;

    [[nodiscard]] std::vector<std::byte> EncodeMesh(const CompiledMesh& mesh);
    [[nodiscard]] std::optional<CompiledMesh> DecodeMesh(std::span<const std::byte> bytes);
    [[nodiscard]] std::vector<std::byte> EncodeMotion(const AnimSource& source);
    [[nodiscard]] std::optional<AnimSource> DecodeMotion(std::span<const std::byte> bytes);
}
