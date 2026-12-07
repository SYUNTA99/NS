#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"

#include <cstddef>
#include <type_traits>

namespace NS
{
    inline constexpr std::size_t MAX_BONES = 128;

    //! アニメーションを持たない静的モデル用の頂点データ構造
    struct StaticVertex
    {
        Float3 position{};
        Float2 uv{};
        Float3 normal{};
    };
    static_assert(sizeof(StaticVertex) == 32, "頂点レイアウトの制約上、StaticVertexは32バイトである必要があります。");
    static_assert(std::is_standard_layout_v<StaticVertex>,
                  "GPUへ正しく転送するため、StaticVertexは標準レイアウトである必要があります。");
    static_assert(offsetof(StaticVertex, position) == 0 && offsetof(StaticVertex, uv) == 12 &&
                  offsetof(StaticVertex, normal) == 20);

    struct SkinnedVertex
    {
        Float3 position{};
        Float2 uv{};
        Float3 normal{};
        uint32 joints[4];
        Float4 weights{};
        Float4 tangent{1.0f, 0.0f, 0.0f, 1.0f}; //!< xyz は左手系の接線、w は従法線 = w * cross(normal, xyz) の符号
    };
    static_assert(sizeof(SkinnedVertex) == 80, "頂点レイアウトの制約上、SkinnedVertexは80バイトである必要があります。");
    static_assert(std::is_standard_layout_v<SkinnedVertex>,
                  "GPUへ正しく転送するため、SkinnedVertexは標準レイアウトである必要があります。");
    static_assert(offsetof(SkinnedVertex, position) == 0 && offsetof(SkinnedVertex, uv) == 12 &&
                  offsetof(SkinnedVertex, normal) == 20 && offsetof(SkinnedVertex, joints) == 32 &&
                  offsetof(SkinnedVertex, weights) == 48 && offsetof(SkinnedVertex, tangent) == 64);
}
