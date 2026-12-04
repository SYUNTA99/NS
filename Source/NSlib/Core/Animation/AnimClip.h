#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/Animation/Skeleton.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace NS
{
    namespace Anim
    {
        enum class Interpolation
        {
            Linear,
            Step,
            CubicSpline,
        };

        struct BoneTrack
        {
            std::string boneName;

            std::vector<float> positionTimes;
            std::vector<Float3> positionValues;
            std::vector<Float3> positionTangents;
            Interpolation positionInterp = Interpolation::Linear;

            std::vector<float> rotationTimes;
            std::vector<Quaternion> rotationValues;
            std::vector<Float4> rotationTangents;
            Interpolation rotationInterp = Interpolation::Linear;

            std::vector<float> scaleTimes;
            std::vector<Float3> scaleValues;
            std::vector<Float3> scaleTangents;
            Interpolation scaleInterp = Interpolation::Linear;

            // 変換済みの姿勢と、元のクリップに含まれるチャンネル。
            std::vector<BonePose> poses;
            uint8 channels = 0;
        };

        inline constexpr uint8 k_PositionChannel = 1;
        inline constexpr uint8 k_RotationChannel = 2;
        inline constexpr uint8 k_ScaleChannel = 4;

        struct AnimClip
        {
            std::string name;
            float duration = 0.0f;
            std::vector<BoneTrack> tracks;
            std::vector<float> poseTimes;

            [[nodiscard]] bool IsValid() const noexcept { return duration > 0.0f && !tracks.empty(); }
        };

        [[nodiscard]] Vector3 SampleVec3(std::span<const float> times,
                                             std::span<const Float3> values,
                                             Interpolation interp,
                                             float t,
                                             const Vector3& fallback,
                                             std::span<const Float3> tangents = {}) noexcept;

        [[nodiscard]] Quaternion SampleQuat(std::span<const float> times,
                                                std::span<const Quaternion> values,
                                                Interpolation interp,
                                                float t,
                                                const Quaternion& fallback,
                                                std::span<const Float4> tangents = {}) noexcept;

        //! 時刻 t 秒の姿勢で outPose を上書きする
        void SampleClipPose(const AnimClip& clip,
                            std::span<const int> trackBones,
                            const Skeleton& skeleton,
                            float t,
                            std::vector<BonePose>& outPose);
    }

    struct AnimSource
    {
        Anim::Skeleton skeleton;
        std::vector<Anim::AnimClip> animations;

        [[nodiscard]] bool IsValid() const noexcept { return skeleton.BoneCount() > 0 && !animations.empty(); }
    };

    inline constexpr std::string_view k_CompiledAnimSuffix = ".anim";
    [[nodiscard]] std::optional<AnimSource> LoadAnimData(std::span<const std::byte> bytes);
}
