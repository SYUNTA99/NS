#pragma once

#include "NSlib/Core/Animation/Skeleton.h"
#include "NSlib/Core/Geometry/MeshPrimitives.h"

#include <cstddef>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace NS
{
    inline constexpr std::string_view k_CompiledMeshSuffix = ".mesh";

    using SkinnedMeshData = std::pair<SkinnedMeshGeometry, Anim::Skeleton>;
    using CompiledMesh = std::variant<MeshGeometry, SkinnedMeshData>;

    [[nodiscard]] std::optional<CompiledMesh> LoadMeshData(std::span<const std::byte> bytes);

    namespace detail
    {
        inline constexpr uint32 k_ModelAssetVersion = 1;
        inline constexpr uint32 k_MeshFileMagic = 0x4853454d; // MESH
        inline constexpr uint32 k_AnimFileMagic = 0x4d494e41; // ANIM
        inline constexpr std::size_t k_MaxAnimSamples = 1'000'000;

        class AssetBinaryReader
        {
        public:
            explicit AssetBinaryReader(std::span<const std::byte> input) : m_input(input) {}

            template <typename T>
            bool Value(T& value)
            {
                static_assert(std::is_trivially_copyable_v<T>);
                return Read(&value, sizeof(value));
            }

            template <typename Buffer>
            bool Array(Buffer& elements, std::size_t maximum = std::numeric_limits<std::size_t>::max())
            {
                using T = typename Buffer::value_type;
                static_assert(std::is_trivially_copyable_v<T>);
                uint64 count = 0;
                if (!Value(count) || count > maximum || count > m_input.size() / sizeof(T))
                {
                    return false;
                }
                elements.resize(static_cast<std::size_t>(count));
                return Read(elements.data(), elements.size() * sizeof(T));
            }

            bool Header(uint32 expected)
            {
                uint32 magic = 0;
                uint32 version = 0;
                return Value(magic) && Value(version) && magic == expected && version == k_ModelAssetVersion;
            }

            [[nodiscard]] bool Finished() const noexcept { return m_input.empty(); }

        private:
            bool Read(void* output, std::size_t size)
            {
                if (size > m_input.size())
                {
                    return false;
                }
                if (size != 0)
                {
                    std::memcpy(output, m_input.data(), size);
                    m_input = m_input.subspan(size);
                }
                return true;
            }

            std::span<const std::byte> m_input;
        };

        [[nodiscard]] bool ReadAssetSkeleton(AssetBinaryReader& reader, Anim::Skeleton& skeleton);
    }
}
