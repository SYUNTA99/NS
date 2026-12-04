#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/Core/Geometry/MeshLoader.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace NS
{
    namespace Anim
    {
        namespace
        {
            struct Segment
            {
                std::size_t i0;
                std::size_t i1;
                float f;
            };

            // times は昇順前提・非空前提
            [[nodiscard]] Segment FindSegment(std::span<const float> times, float t) noexcept
            {
                const std::size_t n = times.size();
                if (n == 1 || !(t > times[0]))
                {
                    return {0, 0, 0.0f};
                }
                if (t >= times[n - 1])
                {
                    return {n - 1, n - 1, 0.0f};
                }
                const auto upper = std::upper_bound(times.begin(), times.end(), t);
                const auto i = static_cast<std::size_t>(upper - times.begin() - 1);
                const float span = times[i + 1] - times[i];
                float f = 0.0f;
                if (span > 0.0f)
                {
                    f = (t - times[i]) / span;
                }

                return {i, i + 1, f};
            }

            [[nodiscard]] float Cubic(float a, float b, float out, float in, float seconds, float t) noexcept
            {
                const float t2 = t * t;
                const float t3 = t2 * t;
                return (2 * t3 - 3 * t2 + 1) * a + (t3 - 2 * t2 + t) * seconds * out +
                       (-2 * t3 + 3 * t2) * b + (t3 - t2) * seconds * in;
            }
        }

        Vector3 SampleVec3(std::span<const float> times,
                               std::span<const Float3> values,
                               Interpolation interp,
                               float t,
                               const Vector3& fallback,
                               std::span<const Float3> tangents) noexcept
        {
            if (times.empty() || values.empty())
            {
                return fallback;
            }
            const Segment seg = FindSegment(times, t);
            const std::size_t i0 = std::min(seg.i0, values.size() - 1);
            const std::size_t i1 = std::min(seg.i1, values.size() - 1);
            if (interp == Interpolation::Step || i0 == i1)
            {
                return Vector3{values[i0]};
            }
            const Float3& a = values[i0];
            const Float3& b = values[i1];
            if (interp == Interpolation::CubicSpline && tangents.size() / 2 == values.size())
            {
                const Float3& out = tangents[2 * i0 + 1];
                const Float3& in = tangents[2 * i1];
                const float dt = times[seg.i1] - times[seg.i0];
                return {Cubic(a.x, b.x, out.x, in.x, dt, seg.f),
                        Cubic(a.y, b.y, out.y, in.y, dt, seg.f),
                        Cubic(a.z, b.z, out.z, in.z, dt, seg.f)};
            }
            return {Lerp(a.x, b.x, seg.f), Lerp(a.y, b.y, seg.f), Lerp(a.z, b.z, seg.f)};
        }

        Quaternion SampleQuat(std::span<const float> times,
                                  std::span<const Quaternion> values,
                                  Interpolation interp,
                                  float t,
                                  const Quaternion& fallback,
                                  std::span<const Float4> tangents) noexcept
        {
            if (times.empty() || values.empty())
            {
                return fallback;
            }
            const Segment seg = FindSegment(times, t);
            const std::size_t i0 = std::min(seg.i0, values.size() - 1);
            const std::size_t i1 = std::min(seg.i1, values.size() - 1);
            if (interp == Interpolation::Step || i0 == i1)
            {
                return Quaternion{values[i0]};
            }
            const Quaternion& a = values[i0];
            const Quaternion& b = values[i1];
            if (interp == Interpolation::CubicSpline && tangents.size() / 2 == values.size())
            {
                const Float4& out = tangents[2 * i0 + 1];
                const Float4& in = tangents[2 * i1];
                const float dt = times[seg.i1] - times[seg.i0];
                Quaternion rotation{Cubic(a.x, b.x, out.x, in.x, dt, seg.f),
                                    Cubic(a.y, b.y, out.y, in.y, dt, seg.f),
                                    Cubic(a.z, b.z, out.z, in.z, dt, seg.f),
                                    Cubic(a.w, b.w, out.w, in.w, dt, seg.f)};
                if (rotation.Dot(rotation) > 0.0f)
                {
                    rotation.Normalize();
                    return rotation;
                }
            }
            return Quaternion::Slerp(a, b, seg.f);
        }

        void SampleClipPose(const AnimClip& clip,
                            std::span<const int> trackBones,
                            const Skeleton& skeleton,
                            float t,
                            std::vector<BonePose>& outPose)
        {
            const std::vector<Bone>& bones = skeleton.Bones();
            outPose.resize(bones.size());
            for (std::size_t i = 0; i < bones.size(); ++i)
            {
                outPose[i] = bones[i].bindLocal;
            }

            const std::size_t trackCount = std::min(clip.tracks.size(), trackBones.size());
            const bool baked = !clip.poseTimes.empty();
            const Segment frames = baked ? FindSegment(clip.poseTimes, t) : Segment{};
            for (std::size_t i = 0; i < trackCount; ++i)
            {
                const BoneTrack& track = clip.tracks[i];
                if (trackBones[i] < 0)
                {
                    continue;
                }
                const std::size_t boneIndex = static_cast<std::size_t>(trackBones[i]);
                if (boneIndex >= outPose.size())
                {
                    continue;
                }
                BonePose& pose = outPose[boneIndex];
                if (baked)
                {
                    const BonePose& a = track.poses[frames.i0];
                    const BonePose& b = track.poses[frames.i1];
                    // 省略されたチャンネルは、再生先のバインド姿勢を使う。
                    if ((track.channels & k_PositionChannel) != 0)
                    {
                        pose.translation = Vector3::Lerp(a.translation, b.translation, frames.f);
                    }
                    if ((track.channels & k_RotationChannel) != 0)
                    {
                        pose.rotation = Quaternion::Slerp(a.rotation, b.rotation, frames.f);
                    }
                    if ((track.channels & k_ScaleChannel) != 0)
                    {
                        pose.scale = Vector3::Lerp(a.scale, b.scale, frames.f);
                    }
                    continue;
                }
                pose.translation =
                    SampleVec3(track.positionTimes, track.positionValues, track.positionInterp, t, pose.translation,
                               track.positionTangents);
                pose.rotation =
                    SampleQuat(track.rotationTimes, track.rotationValues, track.rotationInterp, t, pose.rotation,
                               track.rotationTangents);
                pose.scale = SampleVec3(track.scaleTimes, track.scaleValues, track.scaleInterp, t, pose.scale,
                                        track.scaleTangents);
            }
        }
    }

    namespace
    {
        bool ReadClip(detail::AssetBinaryReader& reader, Anim::AnimClip& clip)
        {
            uint32 trackCount = 0;
            if (!reader.Array(clip.name) || !reader.Value(clip.duration) || !std::isfinite(clip.duration) ||
                clip.duration <= 0.0f || !reader.Array(clip.poseTimes, detail::k_MaxAnimSamples) ||
                clip.poseTimes.size() < 2 || clip.poseTimes.front() != 0.0f ||
                clip.poseTimes.back() != clip.duration || !std::ranges::is_sorted(clip.poseTimes) ||
                !std::ranges::all_of(clip.poseTimes, [](float time) { return std::isfinite(time); }) ||
                !reader.Value(trackCount) || trackCount == 0 || trackCount > k_MaxBones)
            {
                return false;
            }
            clip.tracks.resize(trackCount);
            for (Anim::BoneTrack& track : clip.tracks)
            {
                constexpr uint8 allChannels = Anim::k_PositionChannel | Anim::k_RotationChannel | Anim::k_ScaleChannel;
                if (!reader.Array(track.boneName) || !reader.Value(track.channels) ||
                    track.channels == 0 || (track.channels & allChannels) != track.channels ||
                    !reader.Array(track.poses, clip.poseTimes.size()) || track.poses.size() != clip.poseTimes.size())
                {
                    return false;
                }
            }
            return true;
        }
    }

    std::optional<AnimSource> LoadAnimData(std::span<const std::byte> bytes)
    {
        detail::AssetBinaryReader reader{bytes};
        AnimSource source;
        uint32 clipCount = 0;
        if (!reader.Header(detail::k_AnimFileMagic) || !detail::ReadAssetSkeleton(reader, source.skeleton) ||
            !reader.Value(clipCount))
        {
            return std::nullopt;
        }
        for (uint32 i = 0; i < clipCount; ++i)
        {
            Anim::AnimClip clip;
            if (!ReadClip(reader, clip))
            {
                return std::nullopt;
            }
            source.animations.push_back(std::move(clip));
        }
        if (!reader.Finished() || !source.IsValid())
        {
            return std::nullopt;
        }
        return source;
    }
}
