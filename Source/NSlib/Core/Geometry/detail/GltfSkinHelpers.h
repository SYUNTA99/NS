#pragma once


#include "NSlib/Core/Math.h"
#include "NSlib/Core/Animation/Skeleton.h"

#include "NSlib/Core/Types.h"
#include <array>
#include <cstddef>
#include <utility>
#include <vector>

namespace NS
{
    namespace detail
    {
        inline void NormalizeJointWeights(std::array<uint32, 4>& joints, std::array<float, 4>& weights) noexcept
        {
            const float sum = weights[0] + weights[1] + weights[2] + weights[3];
            if (sum < 1e-8f)
            {
                joints = {0u, 0u, 0u, 0u};
                weights = {1.0f, 0.0f, 0.0f, 0.0f};
                return;
            }
            const float inv = 1.0f / sum;
            for (float& weight : weights)
            {
                weight *= inv;
            }
        }

        //! position / translation を Z 反転で右手系から左手系へ変換する
        [[nodiscard]] inline Vector3 MirrorZ(const Vector3& v) noexcept
        {
            return Vector3{v.x, v.y, -v.z};
        }

        [[nodiscard]] inline Quaternion MirrorQuaternionZ(const Quaternion& q) noexcept
        {
            return Quaternion{-q.x, -q.y, q.z, q.w};
        }

        //! cgltf 列優先 16 float を行ベクトル Matrix に読む
        [[nodiscard]] inline Matrix ReadColumnMajorMatrix(const float m[16]) noexcept
        {
            return Matrix{m[0],
                              m[1],
                              m[2],
                              m[3],
                              m[4],
                              m[5],
                              m[6],
                              m[7],
                              m[8],
                              m[9],
                              m[10],
                              m[11],
                              m[12],
                              m[13],
                              m[14],
                              m[15]};
        }

        //! inverseBind を Z 反転で右手系から左手系へ変換する
        [[nodiscard]] inline Matrix ConjugateZMatrix(const Matrix& m) noexcept
        {
            const Matrix s = Matrix::CreateScale(1.0f, 1.0f, -1.0f);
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
