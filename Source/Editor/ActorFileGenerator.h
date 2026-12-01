#pragma once

#include "NSlib/CoreObject/ActorJson.h"

#include <string>
#include <vector>

namespace NS
{
    namespace Ed
    {
        [[nodiscard]] nlohmann::json CompleteActorFile(const nlohmann::json& actorFile, std::vector<std::string>& added);

        int GenerateActorFiles(const std::string& directory);
    }
}
