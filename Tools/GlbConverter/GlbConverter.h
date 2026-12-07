#pragma once

#include "NSlib/Core/Types.h"
#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/Core/Animation/Skeleton.h"
#include "NSlib/Core/Geometry/MeshGeometry.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace NS
{
    //! 読み込み済みの glTF 1 件と、外部のファイルを読む方法
    struct GltfFileDesc
    {
        std::span<const std::byte> bytes;
        std::string_view name;
        std::string_view baseDirectory;
        std::function<std::optional<std::vector<std::byte>>(std::string_view path)> readFile;
        //! 取り出す画像のファイル名の頭。"<頭>.<画像の番号>.<拡張子>" になる。空なら name のファイル名
        std::string_view imageFilePrefix;
    };

    //! 素材が使う画像 1 枚。fileName は MeshMaterial のテクスチャ名と同じ
    struct GltfImage
    {
        std::string fileName;
        std::vector<std::byte> bytes;
    };

    [[nodiscard]] MeshGeometry ParseGltfMesh(const GltfFileDesc& file);

    //! materials (ParseGltfMesh・ParseGltfSkinnedMesh の結果の素材) が指す画像を読む。
    //! 読めない画像は WARN を出して飛ばし、その画像を指す materials のテクスチャ名を空にする
    [[nodiscard]] std::vector<GltfImage> ParseGltfImages(const GltfFileDesc& file, std::vector<MeshMaterial>& materials);

    [[nodiscard]] bool HasGltfSkin(const GltfFileDesc& file);
    struct GltfContents
    {
        bool hasMesh = false;
        bool hasSkin = false;
        bool hasAnimation = false;
    };
    [[nodiscard]] std::optional<GltfContents> InspectGltf(const GltfFileDesc& file);

    [[nodiscard]] std::pair<SkinnedMeshGeometry, Anim::Skeleton> ParseGltfSkinnedMesh(const GltfFileDesc& file);

    [[nodiscard]] AnimSource ParseGltfAnimationSource(const GltfFileDesc& file);
    [[nodiscard]] std::vector<std::byte> EncodeMesh(const CompiledMesh& mesh);
    [[nodiscard]] std::vector<std::byte> EncodeAnim(const AnimSource& source);
}
