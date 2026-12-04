#pragma once


#include "NSlib/Core/Math.h"
#include "NSlib/Core/Animation/Skeleton.h"

#include "NSlib/Core/Types.h"
#include <array>
#include <bit>
#include <cstddef>
#include <utility>
#include <vector>

namespace NS
{
    namespace detail
    {
        inline void NormalizeJointWeights(std::array<uint32, 4>& joints, Float4& weights) noexcept
        {
            const float sum = weights.x + weights.y + weights.z + weights.w;
            if (sum < 1e-8f)
            {
                joints = {0u, 0u, 0u, 0u};
                weights = {1.0f, 0.0f, 0.0f, 0.0f};
                return;
            }
            const float inv = 1.0f / sum;
            weights = {weights.x * inv, weights.y * inv, weights.z * inv, weights.w * inv};
        }

        //! position / translation を Z 反転で右手系から左手系へ変換する
        template <typename Components>
        [[nodiscard]] inline Components MirrorZ(Components v) noexcept
        {
            v.z = -v.z;
            return v;
        }

        template <typename Rotation>
        [[nodiscard]] inline Rotation MirrorQuaternionZ(Rotation q) noexcept
        {
            q.x = -q.x;
            q.y = -q.y;
            return q;
        }

        //! cgltf の列を、行ベクトル規約で使うために Float4x4 の行へ格納する
        [[nodiscard]] inline Float4x4 ReadColumnMajorMatrix(const float (&m)[16]) noexcept
        {
            return std::bit_cast<Float4x4>(m);
        }

        //! inverseBind を Z 反転で右手系から左手系へ変換する
        [[nodiscard]] inline Matrix ConjugateZMatrix(const Matrix& m) noexcept
        {
            const Matrix s = Matrix::Scale(1.0f, 1.0f, -1.0f);
            return s * m * s;
        }

        [[nodiscard]] inline std::vector<uint32> TopologicalSortBones(std::vector<Anim::Bone>& bones) noexcept
        {
            const std::size_t boneCount = bones.size();
            std::vector<uint32> oldToNew(boneCount, 0u);
            std::vector<bool> emitted(boneCount, false);
            std::vector<Anim::Bone> sorted;
            sorted.reserve(boneCount);

            bool progress = true;
            while (sorted.size() < boneCount && progress)
            {
                progress = false;
                for (std::size_t i = 0; i < boneCount; ++i)
                {
                    if (emitted[i])
                    {
                        continue;
                    }
                    const int parent = bones[i].parentIndex;
                    if (parent < 0 || emitted[static_cast<std::size_t>(parent)])
                    {
                        oldToNew[i] = static_cast<uint32>(sorted.size());
                        sorted.push_back(bones[i]);
                        emitted[i] = true;
                        progress = true;
                    }
                }
            }

            // 頂点の joint index を張り替える表に穴を作らないよう、残った骨も末尾に積む
            for (std::size_t i = 0; i < boneCount; ++i)
            {
                if (!emitted[i])
                {
                    oldToNew[i] = static_cast<uint32>(sorted.size());
                    sorted.push_back(bones[i]);
                }
            }

            for (Anim::Bone& bone : sorted)
            {
                if (bone.parentIndex >= 0)
                {
                    bone.parentIndex = static_cast<int>(oldToNew[static_cast<std::size_t>(bone.parentIndex)]);
                }
            }
            bones = std::move(sorted);
            return oldToNew;
        }
    }
}
