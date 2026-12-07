#include "GlbConverter.h"
#include "NSlib/Core/Geometry/MeshGeometry.h"
#include "NSlib/Core/Windows/FileSystem.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Mesh.h"
#include "TestLogCapture.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// 素材ごとの添字の範囲・素材の値・画像・接線を、変換から .mesh の読み込みまで縛る

namespace
{
    // 三角形 3 つの primitive。素材は 0・1・0 の順で、TANGENT は先頭の primitive だけが持つ。
    // 先頭と 2 つ目の u・v は v が下へ増える glTF の向き、3 つ目は v を上下に反転してある
    const std::string TWO_MATERIAL_GLTF =
        R"({"asset":{"version":"2.0"},)"
        R"("extensionsUsed":["KHR_materials_emissive_strength"],)"
        R"("buffers":[{"byteLength":308,"uri":"mesh.bin"}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},)"
        R"({"buffer":0,"byteOffset":36,"byteLength":36},)"
        R"({"buffer":0,"byteOffset":72,"byteLength":24},)"
        R"({"buffer":0,"byteOffset":96,"byteLength":24},)"
        R"({"buffer":0,"byteOffset":120,"byteLength":48},)"
        R"({"buffer":0,"byteOffset":168,"byteLength":12},)"
        R"({"buffer":0,"byteOffset":180,"byteLength":48},)"
        R"({"buffer":0,"byteOffset":228,"byteLength":64},)"
        R"({"buffer":0,"byteOffset":292,"byteLength":8},)"
        R"({"buffer":0,"byteOffset":300,"byteLength":8}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},)"
        R"({"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},)"
        R"({"bufferView":2,"componentType":5126,"count":3,"type":"VEC2"},)"
        R"({"bufferView":3,"componentType":5126,"count":3,"type":"VEC2"},)"
        R"({"bufferView":4,"componentType":5126,"count":3,"type":"VEC4"},)"
        R"({"bufferView":5,"componentType":5121,"count":3,"type":"VEC4"},)"
        R"({"bufferView":6,"componentType":5126,"count":3,"type":"VEC4"},)"
        R"({"bufferView":7,"componentType":5126,"count":1,"type":"MAT4"}],)"
        R"("images":[{"bufferView":8,"mimeType":"image/png"},{"bufferView":9,"mimeType":"image/png"}],)"
        R"("textures":[{"source":0},{"source":1}],)"
        R"("materials":[{"name":"body","alphaMode":"BLEND",)"
        R"("pbrMetallicRoughness":{"baseColorFactor":[0.5,0.25,0.125,0.75],"baseColorTexture":{"index":0}},)"
        R"("normalTexture":{"index":1}},)"
        R"({"name":"eye","emissiveFactor":[0.5,1,0.25],)"
        R"("extensions":{"KHR_materials_emissive_strength":{"emissiveStrength":4}}}],)"
        R"("meshes":[{"primitives":[)"
        R"({"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2,"TANGENT":4,"JOINTS_0":5,"WEIGHTS_0":6},"material":0},)"
        R"({"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2,"JOINTS_0":5,"WEIGHTS_0":6},"material":1},)"
        R"({"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":3,"JOINTS_0":5,"WEIGHTS_0":6},"material":0}]}],)"
        R"("skins":[{"joints":[1],"inverseBindMatrices":7}],)"
        R"("nodes":[{"mesh":0,"skin":0},{"name":"root"}],"scenes":[{"nodes":[0,1]}],"scene":0})";

    const unsigned char BASE_COLOR_PNG[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x01};
    const unsigned char NORMAL_PNG[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x02};

    std::vector<std::byte> TwoMaterialBin()
    {
        std::vector<std::byte> bytes(308, std::byte{0});
        const float positions[9] = {0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f};
        const float normals[9] = {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f};
        const float downwardV[6] = {0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f};
        const float upwardV[6] = {0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f};
        const float tangents[12] = {0.6f, 0.0f, 0.8f, 1.0f, 0.6f, 0.0f, 0.8f, 1.0f, 0.6f, 0.0f, 0.8f, 1.0f};
        const float weights[12] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f};
        const float identity[16] = {
            1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
        std::memcpy(bytes.data(), positions, sizeof(positions));
        std::memcpy(bytes.data() + 36, normals, sizeof(normals));
        std::memcpy(bytes.data() + 72, downwardV, sizeof(downwardV));
        std::memcpy(bytes.data() + 96, upwardV, sizeof(upwardV));
        std::memcpy(bytes.data() + 120, tangents, sizeof(tangents));
        std::memcpy(bytes.data() + 180, weights, sizeof(weights));
        std::memcpy(bytes.data() + 228, identity, sizeof(identity));
        std::memcpy(bytes.data() + 292, BASE_COLOR_PNG, sizeof(BASE_COLOR_PNG));
        std::memcpy(bytes.data() + 300, NORMAL_PNG, sizeof(NORMAL_PNG));
        return bytes;
    }

    // json は返す GltfFileDesc より長く生きる事
    NS::GltfFileDesc FileOf(const std::string& json)
    {
        NS::GltfFileDesc file{};
        file.bytes = std::as_bytes(std::span<const char>{json.data(), json.size()});
        file.name = "Assets/Models/two_material.gltf";
        file.readFile = [](std::string_view) -> std::optional<std::vector<std::byte>> { return TwoMaterialBin(); };
        return file;
    }

    NS::GltfFileDesc TwoMaterialFile()
    {
        return FileOf(TWO_MATERIAL_GLTF);
    }

    // text の中の from 1 か所を to に替える
    std::string ReplacedOnce(std::string text, std::string_view from, std::string_view to)
    {
        const std::size_t at = text.find(from);
        EXPECT_NE(at, std::string::npos) << from;
        if (at != std::string::npos)
        {
            text.replace(at, from.size(), to);
        }
        return text;
    }

    std::vector<std::byte> BytesOf(const unsigned char (&data)[8])
    {
        const std::byte* begin = reinterpret_cast<const std::byte*>(data);
        return std::vector<std::byte>(begin, begin + 8);
    }

    void ExpectTangent(const NS::SkinnedVertex& vertex, NS::Float4 expected)
    {
        EXPECT_NEAR(vertex.tangent.x, expected.x, 1e-5f);
        EXPECT_NEAR(vertex.tangent.y, expected.y, 1e-5f);
        EXPECT_NEAR(vertex.tangent.z, expected.z, 1e-5f);
        EXPECT_EQ(vertex.tangent.w, expected.w);
    }
}

// 同じ素材の primitive は最初に出た順で一続きの範囲にまとまり、静的とスキンの読み方で範囲と素材が揃う
TEST(GltfMaterial, PrimitivesOfOneMaterialShareOneRangeInFirstSeenOrder)
{
    const NS::SkinnedMeshGeometry skinned = NS::ParseGltfSkinnedMesh(TwoMaterialFile()).first;
    const NS::MeshGeometry geometry = NS::ParseGltfMesh(TwoMaterialFile());

    ASSERT_EQ(skinned.indices.size(), 9u);
    ASSERT_EQ(skinned.subMeshes.size(), 2u);
    EXPECT_EQ(skinned.subMeshes[0].indexStart, 0u);
    EXPECT_EQ(skinned.subMeshes[0].indexCount, 6u);
    EXPECT_EQ(skinned.subMeshes[0].materialIndex, 0u);
    EXPECT_EQ(skinned.subMeshes[1].indexStart, 6u);
    EXPECT_EQ(skinned.subMeshes[1].indexCount, 3u);
    EXPECT_EQ(skinned.subMeshes[1].materialIndex, 1u);
    // 素材 0 の範囲は 1 つ目と 3 つ目の primitive の頂点を指す
    for (std::size_t i = 0; i < 6; ++i)
    {
        EXPECT_LT(skinned.indices[i], 6u) << i;
    }
    for (std::size_t i = 6; i < 9; ++i)
    {
        EXPECT_GE(skinned.indices[i], 6u) << i;
    }

    ASSERT_EQ(geometry.subMeshes.size(), skinned.subMeshes.size());
    EXPECT_EQ(geometry.indices, skinned.indices);
    for (std::size_t i = 0; i < geometry.subMeshes.size(); ++i)
    {
        EXPECT_EQ(geometry.subMeshes[i].indexStart, skinned.subMeshes[i].indexStart);
        EXPECT_EQ(geometry.subMeshes[i].indexCount, skinned.subMeshes[i].indexCount);
        EXPECT_EQ(geometry.subMeshes[i].materialIndex, skinned.subMeshes[i].materialIndex);
    }
    ASSERT_EQ(geometry.materials.size(), 2u);
    EXPECT_EQ(geometry.materials[0].name, "body");
    EXPECT_EQ(geometry.materials[1].name, "eye");
}

// 基本色と透明度は係数のまま、発光は係数に強さを掛けた値で、画像は書き出すファイル名で素材に入る
TEST(GltfMaterial, ReadsFactorsEmissiveStrengthAndTheImagesTheMaterialsUse)
{
    const NS::SkinnedMeshGeometry skinned = NS::ParseGltfSkinnedMesh(TwoMaterialFile()).first;
    ASSERT_EQ(skinned.materials.size(), 2u);
    const NS::MeshMaterial& body = skinned.materials[0];
    const NS::MeshMaterial& eye = skinned.materials[1];
    EXPECT_EQ(body.name, "body");
    EXPECT_EQ(body.baseColor, (NS::Float3{0.5f, 0.25f, 0.125f}));
    EXPECT_FLOAT_EQ(body.baseAlpha, 0.75f);
    EXPECT_EQ(body.emissive, (NS::Float3{}));
    EXPECT_EQ(body.baseColorTexture, "two_material.gltf.0.png");
    EXPECT_EQ(body.normalTexture, "two_material.gltf.1.png");
    EXPECT_EQ(eye.name, "eye");
    EXPECT_EQ(eye.baseColor, (NS::Float3{1.0f, 1.0f, 1.0f}));
    EXPECT_EQ(eye.emissive, (NS::Float3{2.0f, 4.0f, 1.0f}));
    EXPECT_TRUE(eye.baseColorTexture.empty());
    EXPECT_TRUE(eye.normalTexture.empty());

    std::vector<NS::MeshMaterial> materials = skinned.materials;
    const std::vector<NS::GltfImage> images = NS::ParseGltfImages(TwoMaterialFile(), materials);
    ASSERT_EQ(images.size(), 2u);
    EXPECT_EQ(images[0].fileName, body.baseColorTexture);
    EXPECT_EQ(images[0].bytes, BytesOf(BASE_COLOR_PNG));
    EXPECT_EQ(images[1].fileName, body.normalTexture);
    EXPECT_EQ(images[1].bytes, BytesOf(NORMAL_PNG));
    EXPECT_EQ(materials[0].normalTexture, body.normalTexture);

    // 書き出す名前の頭を渡すと、出力先のファイル名で揃う
    NS::GltfFileDesc renamed = TwoMaterialFile();
    renamed.imageFilePrefix = "robot.glb";
    std::vector<NS::MeshMaterial> renamedMaterials = NS::ParseGltfSkinnedMesh(renamed).first.materials;
    EXPECT_EQ(renamedMaterials[0].normalTexture, "robot.glb.1.png");
    EXPECT_EQ(NS::ParseGltfImages(renamed, renamedMaterials)[1].fileName, "robot.glb.1.png");

    // glTF の決まりで、混ぜ方が OPAQUE (書かない時の値) の素材は透明度を捨てる
    const std::string opaqueJson = ReplacedOnce(TWO_MATERIAL_GLTF, R"("alphaMode":"BLEND",)", "");
    EXPECT_FLOAT_EQ(NS::ParseGltfSkinnedMesh(FileOf(opaqueJson)).first.materials[0].baseAlpha, 1.0f);
}

// 画像は形の素材が指す物だけを読み、読めない画像はその素材をテクスチャ無しにして変換を続ける
TEST(GltfMaterial, OnlyImagesOfTheMeshMaterialsAreReadAndAnUnreadableOneIsDropped)
{
    // どの primitive も使わない素材が、無いファイルの画像を指す
    std::string json = ReplacedOnce(TWO_MATERIAL_GLTF,
                                    R"({"bufferView":9,"mimeType":"image/png"}],)",
                                    R"({"bufferView":9,"mimeType":"image/png"},{"uri":"unused.png"}],)");
    json = ReplacedOnce(json, R"({"source":1}],)", R"({"source":1},{"source":2}],)");
    json = ReplacedOnce(json, R"("emissiveStrength":4}}}],)",
                        R"("emissiveStrength":4}}},{"name":"spare","pbrMetallicRoughness":{"baseColorTexture":{"index":2}}}],)");
    NS::GltfFileDesc file = FileOf(json);
    std::vector<std::string> requested;
    file.readFile = [&requested](std::string_view path) -> std::optional<std::vector<std::byte>> {
        requested.emplace_back(path);
        if (path.ends_with(".png"))
        {
            return std::nullopt;
        }
        return TwoMaterialBin();
    };
    std::vector<NS::MeshMaterial> materials = NS::ParseGltfSkinnedMesh(file).first.materials;
    ASSERT_EQ(materials.size(), 2u);
    std::vector<NS::GltfImage> images = NS::ParseGltfImages(file, materials);
    EXPECT_EQ(images.size(), 2u);
    // 外部のファイルとして読むのは形の mesh.bin だけで、使わない素材の画像は読みに行かない
    for (const std::string& path : requested)
    {
        EXPECT_FALSE(path.ends_with("unused.png")) << path;
    }

    // 形の素材が指す法線の画像を読めない時は、その画像だけを外し、色の画像は残す
    const std::string lostJson = ReplacedOnce(TWO_MATERIAL_GLTF,
                                              R"({"bufferView":9,"mimeType":"image/png"})",
                                              R"({"uri":"lost.png"})");
    NS::GltfFileDesc lostFile = FileOf(lostJson);
    lostFile.readFile = file.readFile;
    materials = NS::ParseGltfSkinnedMesh(lostFile).first.materials;
    ASSERT_EQ(materials[0].normalTexture, "two_material.gltf.1.png");
    const TestLogCapture log;
    images = NS::ParseGltfImages(lostFile, materials);
    ASSERT_EQ(images.size(), 1u);
    EXPECT_EQ(images[0].fileName, materials[0].baseColorTexture);
    EXPECT_TRUE(materials[0].normalTexture.empty());
    EXPECT_EQ(log.WarningCount(), 1);
    EXPECT_EQ(log.ErrorCount(), 0);
}

// 読んだ TANGENT は位置と同じく Z を反転し、基底の向きが裏返るので w も反転する。
// TANGENT が無ければ u の増える向きを法線に直交させて作り、w は cross(法線, 接線) * w が画像の上を向く符号
TEST(GltfMaterial, TangentsAreMirroredOrComputedForTheLeftHandedSpace)
{
    const NS::SkinnedMeshGeometry skinned = NS::ParseGltfSkinnedMesh(TwoMaterialFile()).first;
    ASSERT_EQ(skinned.vertices.size(), 9u);

    // 頂点は素材の順に積む: 0〜2 は TANGENT 付き、3〜5 は v が上向きの u・v、6〜8 は素材 1
    for (std::size_t i = 0; i < 3; ++i)
    {
        ExpectTangent(skinned.vertices[i], {0.6f, 0.0f, -0.8f, -1.0f});
    }
    for (std::size_t i = 3; i < 6; ++i)
    {
        ExpectTangent(skinned.vertices[i], {1.0f, 0.0f, 0.0f, 1.0f});
    }
    for (std::size_t i = 6; i < 9; ++i)
    {
        ExpectTangent(skinned.vertices[i], {1.0f, 0.0f, 0.0f, -1.0f});
    }
    for (std::size_t i = 3; i < 9; ++i)
    {
        const NS::SkinnedVertex& vertex = skinned.vertices[i];
        const NS::Float4& t = vertex.tangent;
        EXPECT_NEAR(t.x * t.x + t.y * t.y + t.z * t.z, 1.0f, 1e-5f) << i;
        EXPECT_NEAR(t.x * vertex.normal.x + t.y * vertex.normal.y + t.z * vertex.normal.z, 0.0f, 1e-5f) << i;
    }
}

// 長さ 0 の TANGENT はシェーダーで非数になるので、u・v から作った接線に替える
TEST(GltfMaterial, AZeroLengthTangentIsReplacedByTheComputedOne)
{
    NS::GltfFileDesc file = TwoMaterialFile();
    file.readFile = [](std::string_view) -> std::optional<std::vector<std::byte>> {
        std::vector<std::byte> bytes = TwoMaterialBin();
        // 先頭の primitive の 2 つ目の頂点の TANGENT を (0, 0, 0, 1) にする
        const float zero[3] = {0.0f, 0.0f, 0.0f};
        std::memcpy(bytes.data() + 120 + 16, zero, sizeof(zero));
        return bytes;
    };
    const NS::SkinnedMeshGeometry skinned = NS::ParseGltfSkinnedMesh(file).first;
    ASSERT_EQ(skinned.vertices.size(), 9u);
    ExpectTangent(skinned.vertices[0], {0.6f, 0.0f, -0.8f, -1.0f});
    // 先頭の primitive は v が下へ増える u・v なので、作った接線は素材 1 の頂点と同じになる
    ExpectTangent(skinned.vertices[1], {1.0f, 0.0f, 0.0f, -1.0f});
    ExpectTangent(skinned.vertices[2], {0.6f, 0.0f, -0.8f, -1.0f});
}

// 範囲・素材・接線は .mesh を書いて読み直しても変わらない
TEST(MeshFormat, RangesMaterialsAndTangentsSurviveTheRoundTrip)
{
    const NS::SkinnedMeshData source = NS::ParseGltfSkinnedMesh(TwoMaterialFile());
    const std::optional<NS::CompiledMesh> loaded = NS::LoadMeshData(NS::EncodeMesh(NS::CompiledMesh{source}));
    ASSERT_TRUE(loaded);
    const NS::SkinnedMeshData* skinned = std::get_if<NS::SkinnedMeshData>(&*loaded);
    ASSERT_NE(skinned, nullptr);
    const NS::SkinnedMeshGeometry& geometry = skinned->first;

    ASSERT_EQ(geometry.subMeshes.size(), source.first.subMeshes.size());
    for (std::size_t i = 0; i < geometry.subMeshes.size(); ++i)
    {
        EXPECT_EQ(geometry.subMeshes[i].indexStart, source.first.subMeshes[i].indexStart);
        EXPECT_EQ(geometry.subMeshes[i].indexCount, source.first.subMeshes[i].indexCount);
        EXPECT_EQ(geometry.subMeshes[i].materialIndex, source.first.subMeshes[i].materialIndex);
    }
    ASSERT_EQ(geometry.materials.size(), 2u);
    for (std::size_t i = 0; i < geometry.materials.size(); ++i)
    {
        const NS::MeshMaterial& actual = geometry.materials[i];
        const NS::MeshMaterial& expected = source.first.materials[i];
        EXPECT_EQ(actual.name, expected.name);
        EXPECT_EQ(actual.baseColor, expected.baseColor);
        EXPECT_EQ(actual.baseAlpha, expected.baseAlpha);
        EXPECT_EQ(actual.emissive, expected.emissive);
        EXPECT_EQ(actual.baseColorTexture, expected.baseColorTexture);
        EXPECT_EQ(actual.normalTexture, expected.normalTexture);
    }
    ASSERT_EQ(geometry.vertices.size(), source.first.vertices.size());
    for (std::size_t i = 0; i < geometry.vertices.size(); ++i)
    {
        EXPECT_EQ(std::memcmp(&geometry.vertices[i].tangent, &source.first.vertices[i].tangent, sizeof(NS::Float4)), 0)
            << i;
    }

    // 静的なメッシュも同じ並びで範囲と素材を持つ
    const NS::MeshGeometry staticSource = NS::ParseGltfMesh(TwoMaterialFile());
    const std::optional<NS::CompiledMesh> staticLoaded = NS::LoadMeshData(NS::EncodeMesh(NS::CompiledMesh{staticSource}));
    ASSERT_TRUE(staticLoaded);
    const NS::MeshGeometry& staticGeometry = std::get<NS::MeshGeometry>(*staticLoaded);
    EXPECT_EQ(staticGeometry.subMeshes.size(), 2u);
    ASSERT_EQ(staticGeometry.materials.size(), 2u);
    EXPECT_EQ(staticGeometry.materials[1].emissive, (NS::Float3{2.0f, 4.0f, 1.0f}));
    EXPECT_TRUE(staticGeometry.hasBounds);
}

// 描く側は範囲ごとに描くので、添字を覆いきらない範囲・三角形の途中で切れる範囲・無い素材を指す範囲を断る。
// 範囲の無いメッシュは添字全体を 1 つとして読める
TEST(MeshFormat, RangesThatDoNotTileTheIndicesAreRejected)
{
    const NS::SkinnedMeshData source = NS::ParseGltfSkinnedMesh(TwoMaterialFile());
    const auto loads = [&source](const std::vector<NS::SubMesh>& subMeshes) {
        NS::SkinnedMeshData changed = source;
        changed.first.subMeshes = subMeshes;
        return NS::LoadMeshData(NS::EncodeMesh(NS::CompiledMesh{changed})).has_value();
    };
    EXPECT_TRUE(loads({{0, 6, 0}, {6, 3, 1}}));
    EXPECT_TRUE(loads({}));
    EXPECT_FALSE(loads({{0, 3, 0}, {6, 3, 1}}));
    EXPECT_FALSE(loads({{0, 6, 0}, {3, 6, 1}}));
    EXPECT_FALSE(loads({{0, 6, 0}}));
    EXPECT_FALSE(loads({{0, 6, 0}, {6, 6, 1}}));
    EXPECT_FALSE(loads({{0, 4, 0}, {4, 5, 1}}));
    EXPECT_FALSE(loads({{0, 0, 0}, {0, 9, 1}}));
    EXPECT_FALSE(loads({{0, 6, 0}, {6, 3, 2}}));

    NS::SkinnedMeshData nonFinite = source;
    nonFinite.first.materials[1].emissive.y = std::nanf("");
    EXPECT_FALSE(NS::LoadMeshData(NS::EncodeMesh(NS::CompiledMesh{nonFinite})));
}

// 版 1 で書いた .mesh は読まず、変換し直すように ERROR を出して空のメッシュにする
TEST(MeshFormat, AFileOfTheOldVersionIsRejectedWithTheReconvertMessage)
{
    using NS::OS::FileSystem;
    std::vector<std::byte> bytes = NS::EncodeMesh(NS::CompiledMesh{NS::ParseGltfSkinnedMesh(TwoMaterialFile())});
    ASSERT_TRUE(NS::LoadMeshData(bytes));
    const NS::uint32 oldVersion = 1;
    std::memcpy(bytes.data() + sizeof(NS::uint32), &oldVersion, sizeof(oldVersion));
    EXPECT_FALSE(NS::LoadMeshData(bytes));

    const std::string root = FileSystem::ContentRoot();
    const std::string name = "Assets/TestOutput/OldVersionMesh.glb";
    const std::string meshPath = FileSystem::Combine(root, name) + std::string{NS::COMPILED_MESH_SUFFIX};
    struct Output
    {
        std::string path;
        ~Output()
        {
            if (FileSystem::Exists(path))
            {
                (void)FileSystem::RemoveFile(path);
            }
        }
    } output{meshPath};
    ASSERT_TRUE(FileSystem::CreateDirectories(FileSystem::ParentDirectory(meshPath)));
    ASSERT_TRUE(FileSystem::WriteAllBytes(meshPath, bytes));

    const TestLogCapture log;
    NS::AssetManager assets{root};
    EXPECT_TRUE(assets.LoadMesh(name)->IsEmpty());
    EXPECT_EQ(log.ErrorCount(), 1);
}
