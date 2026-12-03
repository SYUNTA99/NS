#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/Geometry/Vertex.h"

#include <span>
#include <string>
#include <vector>

namespace NS
{
    namespace Anim
    {
        struct BonePose
        {
            Vector3 translation{0.0f, 0.0f, 0.0f};
            Quaternion rotation{};
            Vector3 scale{1.0f, 1.0f, 1.0f};
        };

        struct Bone
        {
            int parentIndex = -1;
            Float4x4 inverseBind = Matrix::Identity.ToFloat4x4();
            BonePose bindLocal{};
            std::string name;
        };

        void BlendPose(std::span<const BonePose> from,
                       std::span<const BonePose> to,
                       float weight,
                       std::vector<BonePose>& out);

        class Skeleton
        {
        public:
            Skeleton() = default;
            explicit Skeleton(std::vector<Bone> bones) noexcept;

            [[nodiscard]] std::size_t BoneCount() const noexcept;
            [[nodiscard]] const std::vector<Bone>& Bones() const noexcept;

            void ComputePalette(std::span<const BonePose> pose, std::vector<Matrix>& out) const;

            //! 姿勢から各ボーンの、親の変換を全部掛けた行列を計算する
            void ComputeGlobals(std::span<const BonePose> pose,
                                std::vector<Matrix>& out,
                                bool applyRootTransform = true) const;

            void SetRootTransform(const Matrix& transform) noexcept;

            [[nodiscard]] const Matrix& RootTransform() const noexcept;

            [[nodiscard]] static Vector3 SkinPositionReference(const SkinnedVertex& vertex,
                                                                   std::span<const Matrix> palette) noexcept;

        private:
            std::vector<Bone> m_bones;
            Matrix m_rootTransform{};
        };
    }
}
