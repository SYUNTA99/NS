#pragma once

#include "NSlib/CoreObject/Asset/Material.h"

#pragma warning(push, 0)
#include "ThirdParty/nlohmann/json.hpp"
#pragma warning(pop)

#include <optional>
#include <string>
#include <string_view>

namespace NS
{
    [[nodiscard]] MaterialParamValues ReadMaterialParams(const nlohmann::json& root);

    [[nodiscard]] bool ParseMaterialJson(std::string_view jsonText, MaterialFileDesc& out, std::string& outError);

    [[nodiscard]] std::optional<std::string> MakeMaterialJson(const MaterialFileDesc& file);
}
