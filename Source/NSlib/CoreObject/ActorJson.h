#pragma once

#include "NSlib/CoreObject/Reflection/ActorRef.h"

#pragma warning(push, 0)
#include "ThirdParty/nlohmann/json.hpp"
#pragma warning(pop)

#include "NSlib/Core/Types.h"
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace NS
{
    [[nodiscard]] const nlohmann::json& ActorJsonSubObjs(const nlohmann::json& actorJson) noexcept;
    [[nodiscard]] nlohmann::json& ActorJsonSubObjs(nlohmann::json& actorJson);
    [[nodiscard]] const nlohmann::json* SubObjFields(const nlohmann::json& actorJson,
                                                       std::string_view partName) noexcept;
    [[nodiscard]] nlohmann::json* SubObjFields(nlohmann::json& actorJson, std::string_view partName) noexcept;
    [[nodiscard]] nlohmann::json MakeActorJson();

    [[nodiscard]] uint32 ActorJsonId(const nlohmann::json& actorJson) noexcept;
    void SetActorJsonId(nlohmann::json& actorJson, uint32 id);

    [[nodiscard]] std::string_view ActorJsonFile(const nlohmann::json& actorJson) noexcept;
    void SetActorJsonFile(nlohmann::json& actorJson, std::string_view actorFile);

    [[nodiscard]] std::string_view ActorJsonName(const nlohmann::json& actorJson) noexcept;
    void SetActorJsonName(nlohmann::json& actorJson, std::string_view name);

    [[nodiscard]] bool ActorJsonActive(const nlohmann::json& actorJson) noexcept;
    void SetActorJsonActive(nlohmann::json& actorJson, bool active);

    struct ActorHeader
    {
        uint32 id = 0;
        std::string actorFile;
        std::string name;
        bool active = true;
    };

    [[nodiscard]] ActorHeader ReadActorHeader(const nlohmann::json& actorJson);
    void WriteActorHeader(nlohmann::json& actorJson, const ActorHeader& header);

    // 参照のフィールドの値はキー ref を 1 つ持つ object で書く

    [[nodiscard]] bool IsRefValue(const nlohmann::json& value) noexcept;
    [[nodiscard]] nlohmann::json MakeRefValue(ActorRef ref);
    [[nodiscard]] bool ReadRefValue(const nlohmann::json& value, ActorRef& out) noexcept;
    [[nodiscard]] nlohmann::json* FindRefTarget(nlohmann::json& value) noexcept;

    //! fn は参照のフィールドごとに、id か名前の入る所を受け取る
    template <class Fn> void ForEachRefValue(nlohmann::json& actorJson, Fn&& fn)
    {
        nlohmann::json& subObjs = ActorJsonSubObjs(actorJson);
        for (nlohmann::json& entry : subObjs)
        {
            if (!entry.is_object())
            {
                continue;
            }
            for (nlohmann::json& value : entry)
            {
                nlohmann::json* target = FindRefTarget(value);
                if (target != nullptr)
                {
                    fn(*target);
                }
            }
        }
    }

    void RemapActorRefs(nlohmann::json& actorJson, const std::unordered_map<uint32, uint32>& idMap);

    void EraseRefsWithoutTarget(nlohmann::json& actorJson, const std::unordered_set<uint32>& ids);
}
