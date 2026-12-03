#include "NSlib/Core/Geometry/CompiledAsset.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <type_traits>

namespace NS
{
    namespace
    {
        // この形式は NS の Windows/x64 向け。レイアウトを変えたときはバージョンを上げる。
        static_assert(std::endian::native == std::endian::little);
        static_assert(sizeof(Anim::BonePose) == 40u);
        constexpr uint32 k_Version = 1;
        constexpr uint32 k_MeshMagic = 0x4853454d; // MESH
        constexpr uint32 k_AnimMagic = 0x4d494e41; // ANIM
        constexpr std::size_t k_MaxSamples = 1'000'000;

        class Writer
        {
        public:
            template <typename T>
            void Value(const T& value)
            {
                static_assert(std::is_trivially_copyable_v<T>);
                Append(std::as_bytes(std::span{&value, 1}));
            }

            template <typename T>
            void Array(std::span<const T> elements)
            {
                static_assert(std::is_trivially_copyable_v<T>);
                Value(static_cast<uint64>(elements.size()));
                Append(std::as_bytes(elements));
            }

            std::vector<std::byte> bytes;

        private:
            void Append(std::span<const std::byte> data)
            {
                if (!data.empty())
                {
                    bytes.insert(bytes.end(), data.begin(), data.end());
                }
            }
        };

        class Reader
        {
        public:
            explicit Reader(std::span<const std::byte> input) : m_input(input) {}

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

        bool ReadHeader(Reader& reader, uint32 expected)
        {
            uint32 magic = 0;
            uint32 version = 0;
            return reader.Value(magic) && reader.Value(version) && magic == expected && version == k_Version;
        }

        void WriteSkeleton(Writer& writer, const Anim::Skeleton& skeleton)
        {
            writer.Value(static_cast<uint32>(skeleton.BoneCount()));
            writer.Value(skeleton.RootTransform().ToFloat4x4());
            for (const Anim::Bone& bone : skeleton.Bones())
            {
                writer.Array(std::span<const char>{bone.name});
                writer.Value(bone.parentIndex);
                writer.Value(bone.inverseBind);
                writer.Value(bone.bindLocal);
            }
        }

        bool ReadSkeleton(Reader& reader, Anim::Skeleton& skeleton)
        {
            uint32 boneCount = 0;
            Float4x4 root{};
            if (!reader.Value(boneCount) || boneCount == 0 || boneCount > k_MaxBones || !reader.Value(root))
            {
                return false;
            }
            std::vector<Anim::Bone> bones(boneCount);
            for (uint32 i = 0; i < boneCount; ++i)
            {
                Anim::Bone& bone = bones[i];
                if (!reader.Array(bone.name) || !reader.Value(bone.parentIndex) ||
                    bone.parentIndex < -1 || bone.parentIndex >= static_cast<int>(i) ||
                    !reader.Value(bone.inverseBind) || !reader.Value(bone.bindLocal))
                {
                    return false;
                }
            }
            skeleton = Anim::Skeleton{std::move(bones)};
            skeleton.SetRootTransform(Matrix{root});
            return true;
        }

        template <typename Mesh>
        bool ReadGeometry(Reader& reader, Mesh& geometry)
        {
            return reader.Array(geometry.vertices) && !geometry.vertices.empty() &&
                   reader.Array(geometry.indices) && !geometry.indices.empty() && geometry.indices.size() % 3 == 0 &&
                   std::ranges::all_of(geometry.indices,
                       [&geometry](uint32 index) { return index < geometry.vertices.size(); });
        }

        void AddKeyTimes(std::vector<float>& times, std::span<const float> keys, Anim::Interpolation interpolation)
        {
            times.insert(times.end(), keys.begin(), keys.end());
            if (interpolation == Anim::Interpolation::Step)
            {
                // 段差の直前と切り替え時の値を、隣り合う時刻に置く。
                for (std::size_t i = 1; i < keys.size(); ++i)
                {
                    times.push_back(std::nextafter(keys[i], 0.0f));
                }
            }
        }

        std::vector<float> BakeTimes(const Anim::AnimClip& clip)
        {
            constexpr float sampleRate = 60.0f;
            if (!std::isfinite(clip.duration) || clip.duration <= 0.0f ||
                clip.duration >= static_cast<float>(k_MaxSamples) / sampleRate)
            {
                return {};
            }
            std::vector<float> times{0.0f, clip.duration};
            const auto sampleCount = static_cast<std::size_t>(clip.duration * sampleRate);
            for (std::size_t i = 1; i <= sampleCount; ++i)
            {
                times.push_back(std::min(static_cast<float>(i) / sampleRate, clip.duration));
            }
            for (const Anim::BoneTrack& track : clip.tracks)
            {
                AddKeyTimes(times, track.positionTimes, track.positionInterp);
                AddKeyTimes(times, track.rotationTimes, track.rotationInterp);
                AddKeyTimes(times, track.scaleTimes, track.scaleInterp);
            }
            std::ranges::sort(times);
            times.erase(std::unique(times.begin(), times.end()), times.end());
            return times;
        }

        void WriteTrack(Writer& writer, const Anim::BoneTrack& track, std::span<const float> times)
        {
            writer.Array(std::span<const char>{track.boneName});
            uint8 channels = 0;
            if (!track.positionValues.empty())
            {
                channels |= Anim::k_PositionChannel;
            }
            if (!track.rotationValues.empty())
            {
                channels |= Anim::k_RotationChannel;
            }
            if (!track.scaleValues.empty())
            {
                channels |= Anim::k_ScaleChannel;
            }
            writer.Value(channels);
            std::vector<Anim::BonePose> poses;
            poses.reserve(times.size());
            for (float time : times)
            {
                poses.push_back({
                    Anim::SampleVec3(track.positionTimes, track.positionValues, track.positionInterp, time, {},
                                     track.positionTangents),
                    Anim::SampleQuat(track.rotationTimes, track.rotationValues, track.rotationInterp, time, {},
                                     track.rotationTangents),
                    Anim::SampleVec3(track.scaleTimes, track.scaleValues, track.scaleInterp, time, Vector3::One,
                                     track.scaleTangents),
                });
            }
            writer.Array(std::span<const Anim::BonePose>{poses});
        }

        bool ReadClip(Reader& reader, Anim::AnimClip& clip)
        {
            uint32 trackCount = 0;
            if (!reader.Array(clip.name) || !reader.Value(clip.duration) || !std::isfinite(clip.duration) ||
                clip.duration <= 0.0f || !reader.Array(clip.poseTimes, k_MaxSamples) ||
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

    std::vector<std::byte> EncodeMesh(const CompiledMesh& mesh)
    {
        Writer writer;
        writer.Value(k_MeshMagic);
        writer.Value(k_Version);
        if (const auto* skinned = std::get_if<SkinnedMeshData>(&mesh))
        {
            writer.Value(uint8{1});
            writer.Array(std::span{skinned->first.vertices});
            writer.Array(std::span{skinned->first.indices});
            WriteSkeleton(writer, skinned->second);
        }
        else
        {
            const auto& geometry = std::get<MeshGeometry>(mesh);
            writer.Value(uint8{0});
            writer.Array(std::span{geometry.vertices});
            writer.Array(std::span{geometry.indices});
            writer.Value(geometry.bounds);
            writer.Value(static_cast<uint8>(geometry.hasBounds));
        }
        return std::move(writer.bytes);
    }

    std::optional<CompiledMesh> DecodeMesh(std::span<const std::byte> bytes)
    {
        Reader reader{bytes};
        uint8 type = 0;
        if (!ReadHeader(reader, k_MeshMagic) || !reader.Value(type))
        {
            return std::nullopt;
        }
        if (type == 1)
        {
            SkinnedMeshData skinned;
            if (ReadGeometry(reader, skinned.first) && ReadSkeleton(reader, skinned.second) && reader.Finished())
            {
                return CompiledMesh{std::move(skinned)};
            }
        }
        if (type == 0)
        {
            MeshGeometry geometry;
            uint8 hasBounds = 0;
            if (ReadGeometry(reader, geometry) && reader.Value(geometry.bounds) &&
                reader.Value(hasBounds) && hasBounds <= 1 && reader.Finished())
            {
                geometry.hasBounds = hasBounds != 0;
                return CompiledMesh{std::move(geometry)};
            }
        }
        return std::nullopt;
    }

    std::vector<std::byte> EncodeAnim(const AnimSource& source)
    {
        Writer writer;
        writer.Value(k_AnimMagic);
        writer.Value(k_Version);
        WriteSkeleton(writer, source.skeleton);
        writer.Value(static_cast<uint32>(source.animations.size()));
        for (const Anim::AnimClip& clip : source.animations)
        {
            const std::vector<float> times = BakeTimes(clip);
            if (times.empty() || times.size() > k_MaxSamples)
            {
                return {};
            }
            writer.Array(std::span<const char>{clip.name});
            writer.Value(clip.duration);
            writer.Array(std::span{times});
            writer.Value(static_cast<uint32>(clip.tracks.size()));
            for (const Anim::BoneTrack& track : clip.tracks)
            {
                WriteTrack(writer, track, times);
            }
        }
        return std::move(writer.bytes);
    }

    std::optional<AnimSource> DecodeAnim(std::span<const std::byte> bytes)
    {
        Reader reader{bytes};
        AnimSource source;
        uint32 clipCount = 0;
        if (!ReadHeader(reader, k_AnimMagic) || !ReadSkeleton(reader, source.skeleton) || !reader.Value(clipCount))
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
