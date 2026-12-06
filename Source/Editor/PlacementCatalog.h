#pragma once


#include "NSlib/CoreObject/ActorJson.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    namespace Ed
    {
        struct PlacementItem
        {
            std::string label;
            nlohmann::json prototype;
        };

        [[nodiscard]] std::vector<PlacementItem> PlacementItems();

        [[nodiscard]] std::optional<PlacementItem> FindPlacementItem(std::string_view label);

        inline constexpr std::string_view PARTS_CUBE_LABEL = "地形の部品 (立方体)";
        inline constexpr std::string_view PARTS_SLOPE_LABEL = "地形の部品 (坂)";

        [[nodiscard]] nlohmann::json MakeMeshPartsPrototype(std::string_view meshRef);
    }
}
