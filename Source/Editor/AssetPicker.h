#pragma once

#include "NSlib/CoreObject/Reflection/Reflection.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    namespace Ed
    {
        struct AssetOption
        {
            std::string value;
            std::string label;
            std::string location;
        };

        [[nodiscard]] bool IsMaterialAssetPath(std::string_view path);
        [[nodiscard]] bool IsModelAssetPath(std::string_view path);
        [[nodiscard]] std::optional<std::string_view> CompiledModelReference(std::string_view path,
                                                                             std::string_view suffix);
        [[nodiscard]] bool IsTextureAssetPath(std::string_view path);
        [[nodiscard]] bool IsActorFileAssetPath(std::string_view path);
        //! Effekseer のファイルか
        [[nodiscard]] bool IsEffekseerAssetPath(std::string_view path);

        [[nodiscard]] std::vector<AssetOption> CollectAssetOptions(AssetKind kind, std::string_view contentRoot);

        [[nodiscard]] bool IsSkyboxAssetPath(std::string_view absolutePath);
        [[nodiscard]] std::vector<AssetOption> CollectSkyboxOptions(std::string_view contentRoot);
    }
}
