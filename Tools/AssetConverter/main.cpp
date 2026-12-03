#include "NSlib/Core/Geometry/CompiledAsset.h"
#include "NSlib/Core/Geometry/GltfParser.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/StringUtils.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace
{
    using NS::OS::FileSystem;

    bool IsModel(std::string_view path)
    {
        std::string extension = FileSystem::Extension(path);
        std::ranges::transform(extension, extension.begin(),
                               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return extension == ".glb" || extension == ".gltf";
    }

    bool Convert(std::string_view input, std::string_view output)
    {
        const auto bytes = FileSystem::ReadAllBytes(input);
        if (!bytes || !FileSystem::CreateDirectories(FileSystem::ParentDirectory(output)))
        {
            return false;
        }
        const std::string directory = FileSystem::ParentDirectory(input);
        const NS::GltfFileDesc file{
            *bytes, input, directory, [](std::string_view path) { return FileSystem::ReadAllBytes(path); },
        };
        const auto contents = NS::InspectGltf(file);
        if (!contents)
        {
            return false;
        }
        const std::string meshPath = std::string{output} + std::string{NS::k_CompiledMeshSuffix};
        const std::string motionPath = std::string{output} + std::string{NS::k_CompiledMotionSuffix};
        std::vector<std::byte> mesh;
        std::vector<std::byte> motion;
        if (contents->hasMesh)
        {
            const NS::CompiledMesh geometry = contents->hasSkin ?
                NS::CompiledMesh{NS::ParseGltfSkinnedMesh(file)} : NS::CompiledMesh{NS::ParseGltfMesh(file)};
            mesh = NS::EncodeMesh(geometry);
            if (!NS::DecodeMesh(mesh))
            {
                return false;
            }
        }
        if (contents->hasAnimation)
        {
            const NS::AnimSource animation = NS::ParseGltfAnimationSource(file);
            motion = NS::EncodeMotion(animation);
            if (!NS::DecodeMotion(motion))
            {
                return false;
            }
        }
        // 元データから種類が消えた場合は、以前の出力だけを取り除く。
        const auto write = [](const std::string& path, const std::vector<std::byte>& data) {
            if (data.empty())
            {
                return !FileSystem::Exists(path) || FileSystem::RemoveFile(path);
            }
            return FileSystem::ReplaceAllBytes(path, data);
        };
        return write(meshPath, mesh) && write(motionPath, motion);
    }
}

int wmain(int argc, wchar_t** argv)
{
    if (argc < 2 || argc > 3)
    {
        std::fputs("Usage: AssetConverter <glTF file or asset directory> [output file or directory]\n",
                   stderr);
        return 2;
    }
    const std::string input = FileSystem::Normalize(NS::OS::StringUtils::Utf8FromWide(argv[1]));
    const std::string output = argc == 3 ?
        FileSystem::Normalize(NS::OS::StringUtils::Utf8FromWide(argv[2])) : input;
    if (!FileSystem::IsDirectory(input))
    {
        if (IsModel(input) && Convert(input, output))
        {
            return 0;
        }
        std::fprintf(stderr, "Conversion failed: %s\n", input.c_str());
        return 1;
    }

    int failures = 0;
    int files = 0;
    for (const std::string& path : FileSystem::ListFilesRecursive(input))
    {
        if (!IsModel(path))
        {
            continue;
        }
        ++files;
        const auto relative = FileSystem::RelativeUnder(input, path);
        if (!relative || !Convert(path, FileSystem::Combine(output, *relative)))
        {
            std::fprintf(stderr, "Conversion failed: %s\n", path.c_str());
            ++failures;
        }
    }
    std::printf("Converted %d of %d glTF files.\n", files - failures, files);
    return failures == 0 && files != 0 ? 0 : 1;
}
