#include "GltfTestFiles.h"
#include "NSlib/CoreObject/Asset/AnimClip.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Mesh.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Core/Windows/Window.h"
#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/Core/Geometry/MeshGeometry.h"
#include "NSlib/Core/Animation/Retarget.h"
#include "NSlib/Core/Animation/Skeleton.h"
#include "NSlib/Core/Windows/FileSystem.h"
#include "TestLogCapture.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace
{
    template <typename T>
    void AppendValue(std::vector<std::byte>& bytes, const T& value)
    {
        const std::byte* raw = reinterpret_cast<const std::byte*>(&value);
        bytes.insert(bytes.end(), raw, raw + sizeof(value));
    }
}

TEST(AnimClip, LoadsTheNamedClipOrTheFirstOneInTheFile)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::AnimClip* run = assets.LoadAnimClip("Assets/Models/Xbot.glb#run");
    ASSERT_NE(run->Clip(), nullptr);
    EXPECT_EQ(run->Clip()->name, "run");
    EXPECT_EQ(run->Path(), "Assets/Models/Xbot.glb#run");
    EXPECT_EQ(run, assets.LoadAnimClip("Assets/Models/Xbot.glb#run"));

    const NS::AnimClip* first = assets.LoadAnimClip("Assets/Models/Xbot.glb");
    ASSERT_NE(first->Clip(), nullptr);
    const NS::AnimClip* named = assets.LoadAnimClip("Assets/Models/Xbot.glb#" + first->Clip()->name);
    ASSERT_NE(named->Clip(), nullptr);
    EXPECT_EQ(first->Clip()->tracks.size(), named->Clip()->tracks.size());
}

TEST(AnimClip, NamesThatDifferOnlyInSeparatorsShareOneClip)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::AnimClip* slashed = assets.LoadAnimClip("Assets/Models/Xbot.glb#run");
    EXPECT_EQ(slashed, assets.LoadAnimClip("Assets\\Models\\Xbot.glb#run"));
    EXPECT_EQ(slashed, assets.LoadAnimClip("Assets/./Models/Xbot.glb#run"));
}

// フィールドが保存し直す時に字面を失わないよう、どの名前でも字面を持つ
TEST(AnimClip, UnreadableNamesGiveAnEmptyClipWithTheName)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const TestLogCapture log;
    for (const char* name :
         {"", "Assets/Models/Xbot.glb#__ns_missing__", "Assets/Models/__ns_missing__.glb", "../__ns_outside__.glb"})
    {
        const NS::AnimClip* clip = assets.LoadAnimClip(name);
        ASSERT_NE(clip, nullptr) << name;
        EXPECT_EQ(clip->Path(), name);
        EXPECT_EQ(clip->Clip(), nullptr) << name;
        EXPECT_EQ(clip, assets.LoadAnimClip(name)) << name;
    }
    EXPECT_EQ(log.ErrorCount(), 3);
}

// 読めないファイルは ReadAllBytes が 1 行だけ書き、同じファイルの別のクリップは負のキャッシュでディスクを読まない
TEST(AnimClip, MissingAnimationFileLogsOnceAndIsNotReadAgain)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const TestLogCapture log;
    EXPECT_EQ(assets.LoadAnimClip("Assets/Models/__ns_missing_anim__.glb#a")->Clip(), nullptr);
    EXPECT_EQ(assets.LoadAnimClip("Assets/Models/__ns_missing_anim__.glb#b")->Clip(), nullptr);
    EXPECT_EQ(log.ErrorCount(), 1);
}

// スキンのある glb は骨付きの Mesh になり、骨格と骨ごとの影響の球を持つ
TEST(MeshAsset, SkinnedFileHoldsTheSkinnedMeshAndItsSkeleton)
{
    NS::OS::Window window(NS::OS::WindowDesc{.title = "骨付きのメッシュの試し", .size = {64, 64}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};

    const NS::Mesh* mesh = assets.LoadMesh("Assets/Models/Xbot.glb");
    EXPECT_EQ(mesh->Path(), "Assets/Models/Xbot.glb");
    EXPECT_NE(mesh->D3D(), nullptr);
    ASSERT_NE(mesh->Skeleton(), nullptr);
    EXPECT_GT(mesh->Skeleton()->BoneCount(), 0u);
    EXPECT_EQ(mesh->BoneSpheres().size(), mesh->Skeleton()->BoneCount());
    EXPECT_EQ(mesh->Collision(), nullptr);
}

// D3DDevice の無い場では、骨付きの Mesh も描く形を作らずに骨格だけを持ち、ERROR を出さない
TEST(MeshAsset, SkinnedFileWithoutADeviceHoldsOnlyTheSkeletonAndLogsNoError)
{
    ASSERT_EQ(NS::Gfx::D3DDevice::Current(), nullptr);
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const TestLogCapture log;
    const NS::Mesh* mesh = assets.LoadMesh("Assets/Models/Xbot.glb");
    EXPECT_EQ(mesh->D3D(), nullptr);
    EXPECT_FALSE(mesh->IsEmpty());
    ASSERT_NE(mesh->Skeleton(), nullptr);
    EXPECT_GT(mesh->Skeleton()->BoneCount(), 0u);
    EXPECT_EQ(log.ErrorCount(), 0);
}

// スキンの無い glb と組み込みの形は、骨格を持たずに当たりを持つ
TEST(MeshAsset, FilesWithoutASkinAndBuiltinShapesHaveNoSkeleton)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    for (const char* name : {"Assets/Models/GoalFlag.glb", "cube"})
    {
        const NS::Mesh* mesh = assets.LoadMesh(name);
        EXPECT_EQ(mesh->Skeleton(), nullptr) << name;
        EXPECT_TRUE(mesh->BoneSpheres().empty()) << name;
        EXPECT_NE(mesh->Collision(), nullptr) << name;
    }
}

// トラックは骨を名前で持つので、どの骨格でも名前で番号を引ける
TEST(AnimClip, TracksFindBonesByNameInTheSkeletonThatPlaysThem)
{
    const NS::Anim::Skeleton skeleton{{{.parentIndex = -1, .name = "mixamorig:Hips"}, {.parentIndex = 0, .name = "Spine"}}};
    NS::Anim::AnimClip clip;
    clip.tracks.resize(3);
    clip.tracks[0].boneName = "spine";
    clip.tracks[1].boneName = "Armature|Hips";
    clip.tracks[2].boneName = "Head";
    EXPECT_EQ(NS::Anim::FindTrackBones(clip, skeleton), (std::vector<int>{1, 0, -1}));
}

// 読んだクリップのトラックは、同じファイルの骨格の骨を名前で指している
TEST(AnimClip, LoadedTracksNameTheBonesOfTheirModel)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::Anim::AnimClip* run = assets.LoadAnimClip("Assets/Models/Xbot.glb#run")->Clip();
    ASSERT_NE(run, nullptr);
    ASSERT_FALSE(run->tracks.empty());
    const NS::AnimSource source = NS::Test::ParseGltfFile(
        NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets/Models/Xbot.glb"),
        NS::ParseGltfAnimationSource);
    ASSERT_TRUE(source.IsValid());
    for (const int bone : NS::Anim::FindTrackBones(*run, source.skeleton))
    {
        EXPECT_GE(bone, 0);
    }
}

TEST(GlbConverter, BakedPosePreservesStepBoundariesAndEvaluatesCubicKeys)
{
    NS::AnimSource source;
    NS::Anim::Bone bone;
    bone.name = "Root";
    bone.bindLocal.scale = {2.0f, 3.0f, 4.0f};
    source.skeleton = NS::Anim::Skeleton{{bone}};
    auto& clip = source.animations.emplace_back();
    clip.name = "test";
    clip.duration = 1.0f;
    auto& track = clip.tracks.emplace_back();
    track.boneName = bone.name;
    track.positionTimes = {0.0f, 0.45f};
    track.positionValues = {{1.0f, 0.0f, 0.0f}, {4.0f, 0.0f, 0.0f}};
    track.positionInterp = NS::Anim::Interpolation::Step;
    track.rotationTimes = {0.0f, 1.0f};
    track.rotationValues = {NS::Quaternion::Identity, NS::Quaternion::Identity};
    track.rotationInterp = NS::Anim::Interpolation::CubicSpline;
    track.rotationTangents = {{}, {0, 2, 0, 0}, {}, {}};

    std::vector<std::byte> bytes = NS::EncodeAnim(source);
    const auto decoded = NS::LoadAnimData(bytes);
    ASSERT_TRUE(decoded);
    ASSERT_EQ(decoded->animations.size(), 1u);
    const auto& baked = decoded->animations.front();
    ASSERT_FALSE(baked.poseTimes.empty());
    EXPECT_TRUE(baked.tracks.front().rotationValues.empty());
    const std::vector<int> map{0};
    std::vector<NS::Anim::BonePose> pose;
    NS::Anim::SampleClipPose(baked, map, source.skeleton, 0.4499f, pose);
    EXPECT_FLOAT_EQ(pose[0].translation.x, 1.0f);
    NS::Anim::SampleClipPose(baked, map, source.skeleton, 0.45f, pose);
    EXPECT_FLOAT_EQ(pose[0].translation.x, 4.0f);
    NS::Anim::SampleClipPose(baked, map, source.skeleton, 0.5f, pose);
    EXPECT_NEAR(pose[0].rotation.y, 0.2425356f, 0.0001f);
    EXPECT_EQ(pose[0].scale, bone.bindLocal.scale);
    bytes.pop_back();
    EXPECT_FALSE(NS::LoadAnimData(bytes));
}

// クリップの無い .anim と、時刻が有限でないクリップは読まない (どちらも読んだ後に配列の外を読む)
TEST(GlbConverter, AnimWithoutClipsOrWithNonFiniteTimesIsRejected)
{
    NS::AnimSource source;
    NS::Anim::Bone bone;
    bone.name = "Root";
    source.skeleton = NS::Anim::Skeleton{{bone}};
    const std::vector<std::byte> noClips = NS::EncodeAnim(source);
    EXPECT_FALSE(NS::LoadAnimData(noClips));

    // クリップを 1 本、手で書き足す。書式は、名前・長さ・時刻の並び・トラックの数。
    // クリップの数はファイルの末尾にあるので、そこを 1 に書き換える
    NS::uint32 storedCount = 1;
    ASSERT_GE(noClips.size(), sizeof(storedCount));
    std::memcpy(&storedCount, noClips.data() + noClips.size() - sizeof(storedCount), sizeof(storedCount));
    ASSERT_EQ(storedCount, 0u);
    const auto withOneClip = [&noClips](float duration, float lastTime) {
        std::vector<std::byte> bytes = noClips;
        constexpr NS::uint32 clipCount = 1;
        std::memcpy(bytes.data() + bytes.size() - sizeof(clipCount), &clipCount, sizeof(clipCount));
        AppendValue(bytes, NS::uint64{1});
        AppendValue(bytes, 'c');
        AppendValue(bytes, duration);
        AppendValue(bytes, NS::uint64{2});
        AppendValue(bytes, 0.0f);
        AppendValue(bytes, lastTime);
        AppendValue(bytes, NS::uint32{0});
        return bytes;
    };
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    EXPECT_TRUE(NS::LoadAnimData(withOneClip(1.0f, 1.0f)));
    EXPECT_FALSE(NS::LoadAnimData(withOneClip(1.0f, nan)));
    EXPECT_FALSE(NS::LoadAnimData(withOneClip(1.0f, inf)));
    EXPECT_FALSE(NS::LoadAnimData(withOneClip(inf, 1.0f)));
    EXPECT_FALSE(NS::LoadAnimData(withOneClip(nan, 1.0f)));
    EXPECT_FALSE(NS::LoadAnimData(withOneClip(0.0f, 1.0f)));
}

TEST(GlbConverter, MeshAndAnimLoadThroughAssetManagerWithoutSourceFile)
{
    using NS::OS::FileSystem;
    const std::string root = FileSystem::ContentRoot();
    const std::string source = FileSystem::Combine(root, "Assets/Models/Xbot.glb");
    const auto bytes = FileSystem::ReadAllBytes(source);
    ASSERT_TRUE(bytes);
    const NS::GltfFileDesc descriptor{*bytes, source};
    const NS::CompiledMesh mesh{NS::ParseGltfSkinnedMesh(descriptor)};
    const std::vector<std::byte> meshBytes = NS::EncodeMesh(mesh);
    ASSERT_TRUE(NS::LoadMeshData(meshBytes));
    ASSERT_FALSE(NS::LoadMeshData(std::span{meshBytes}.first(meshBytes.size() - 1)));
    auto invalidCount = meshBytes;
    constexpr auto vertexCountOffset = sizeof(NS::uint32) * 2 + sizeof(NS::uint8);
    std::fill_n(invalidCount.begin() + vertexCountOffset, sizeof(NS::uint64), std::byte{0xff});
    EXPECT_FALSE(NS::LoadMeshData(invalidCount));
    const NS::AnimSource original = NS::Test::ParseGltfFile(source, NS::ParseGltfAnimationSource);
    const std::vector<std::byte> animBytes = NS::EncodeAnim(original);
    ASSERT_TRUE(NS::LoadAnimData(animBytes));

    const std::string name = "Assets/TestOutput/GlbConverterXbot.glb";
    const std::string path = FileSystem::Combine(root, name);
    struct Outputs
    {
        std::string source;
        std::string mesh;
        std::string anim;
        ~Outputs()
        {
            for (const std::string* path : {&source, &mesh, &anim})
            {
                if (FileSystem::Exists(*path))
                {
                    (void)FileSystem::RemoveFile(*path);
                }
            }
        }
    } outputs{path, path + std::string{NS::COMPILED_MESH_SUFFIX}, path + std::string{NS::COMPILED_ANIM_SUFFIX}};
    ASSERT_FALSE(FileSystem::Exists(path));
    ASSERT_TRUE(FileSystem::WriteAllBytes(path, *bytes));
    {
        NS::AssetManager unconverted{root};
        EXPECT_TRUE(unconverted.LoadMesh(name)->IsEmpty());
        EXPECT_EQ(unconverted.LoadAnimClip(name + "#run")->Clip(), nullptr);
    }
    ASSERT_TRUE(FileSystem::RemoveFile(path));
    ASSERT_TRUE(FileSystem::WriteAllBytes(outputs.mesh, meshBytes));
    ASSERT_TRUE(FileSystem::WriteAllBytes(outputs.anim, animBytes));

    NS::OS::Window window(NS::OS::WindowDesc{.title = "変換済みモデル", .size = {64, 64}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets{root};
    const NS::Mesh* loadedMesh = assets.LoadMesh(name);
    ASSERT_NE(loadedMesh->D3D(), nullptr);
    ASSERT_NE(loadedMesh->Skeleton(), nullptr);
    const auto* clip = assets.LoadAnimClip(name + "#run")->Clip();
    ASSERT_NE(clip, nullptr);
    EXPECT_FALSE(clip->poseTimes.empty());

    const auto originalClip = std::ranges::find(original.animations, "run", &NS::Anim::AnimClip::name);
    ASSERT_NE(originalClip, original.animations.end());
    const auto compiledMap = NS::Anim::FindTrackBones(*clip, *loadedMesh->Skeleton());
    const auto originalMap = NS::Anim::FindTrackBones(*originalClip, *loadedMesh->Skeleton());
    std::vector<NS::Anim::BonePose> actual;
    std::vector<NS::Anim::BonePose> expected;
    const float t = clip->duration * 0.37f;
    NS::Anim::SampleClipPose(*clip, compiledMap, *loadedMesh->Skeleton(), t, actual);
    NS::Anim::SampleClipPose(*originalClip, originalMap, *loadedMesh->Skeleton(), t, expected);
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < actual.size(); ++i)
    {
        EXPECT_NEAR(actual[i].translation.x, expected[i].translation.x, 0.001f) << i;
        EXPECT_NEAR(actual[i].translation.y, expected[i].translation.y, 0.001f) << i;
        EXPECT_NEAR(actual[i].translation.z, expected[i].translation.z, 0.001f) << i;
        EXPECT_NEAR(std::abs(actual[i].rotation.Dot(expected[i].rotation)), 1.0f, 0.001f) << i;
    }
}
