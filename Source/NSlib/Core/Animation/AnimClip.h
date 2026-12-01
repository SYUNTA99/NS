#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/Animation/Skeleton.h"

#include <span>
#include <string>

namespace NS
{
    namespace Anim
    {
        enum class Interpolation
        {
            Linear,
            Step,
        };

        struct BoneTrack
        {
            std::string boneName;

            std::vector<float> positionTimes;
            std::vector<Vector3> positionValues;
            Interpolation positionInterp = Interpolation::Linear;

            std::vector<float> rotationTimes;
            std::vector<Quaternion> rotationValues;
            Interpolation rotationInterp = Interpolation::Linear;

            std::vector<float> scaleTimes;
            std::vector<Vector3> scaleValues;
            Interpolation scaleInterp = Interpolation::Linear;
        };

        struct AnimClip
        {
            std::string name;
            float duration = 0.0f;
            std::vector<BoneTrack> tracks;

            [[nodiscard]] bool IsValid() const noexcept { return duration > 0.0f && !tracks.empty(); }
        };

        [[nodiscard]] Vector3 SampleVec3(std::span<const float> times,
                                             std::span<const Vector3> values,
                                             Interpolation interp,
                                             float t,
                                             const Vector3& fallback) noexcept;

        [[nodiscard]] Quaternion SampleQuat(std::span<const float> times,
                                                std::span<const Quaternion> values,
                                                Interpolation interp,
                                                float t,
                                                const Quaternion& fallback) noexcept;

        //! 時刻 t 秒の姿勢で outPose を上書きする
        void SampleClipPose(const AnimClip& clip,
                            std::span<const int> trackBones,
                            const Skeleton& skeleton,
                            float t,
                            std::vector<BonePose>& outPose);
    }
}
