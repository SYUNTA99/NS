#pragma once


#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/CoreObject/SceneActor.h"

#include <memory>
#include <optional>
#include <string_view>
#include <type_traits>
#include <vector>

namespace NS
{
    class ActorList;
}

namespace NS
{
    namespace Ed
    {
        [[nodiscard]] Vector3 ActorJsonPosition(const nlohmann::json& actorJson) noexcept;
        void SetActorJsonPosition(nlohmann::json& actorJson, const Vector3& position) noexcept;
        [[nodiscard]] Quaternion ActorJsonRotation(const nlohmann::json& actorJson) noexcept;
        void SetActorJsonRotation(nlohmann::json& actorJson, const Quaternion& rotation) noexcept;
        [[nodiscard]] Vector3 ActorJsonScale(const nlohmann::json& actorJson) noexcept;
        void SetActorJsonScale(nlohmann::json& actorJson, const Vector3& scale) noexcept;

        nlohmann::json& EnsureTransformSubObj(nlohmann::json& actorJson);

        [[nodiscard]] nlohmann::json MakePrototypeJson(const SceneActor* obj);

        [[nodiscard]] nlohmann::json MakePrototypeJson(std::string_view actorFileName);

        template <class T> [[nodiscard]] nlohmann::json MakePrototypeJson()
        {
            static_assert(std::is_base_of_v<SceneActor, T>, "T は SceneActor 派生でなければならない");
            const std::unique_ptr<T> prototype = CreateActor<T>();
            return MakePrototypeJson(prototype.get());
        }

        [[nodiscard]] std::vector<SceneActor*> PlacedActors(const ActorList& objects);

        [[nodiscard]] std::optional<nlohmann::json> CaptureActor(ActorList& actors, uint32 id);

        [[nodiscard]] nlohmann::json AllFieldValues(const SceneActor* actor);

        [[nodiscard]] bool AddChangedSceneOverrides(SceneActor* actor, const nlohmann::json& before);

        [[nodiscard]] std::vector<uint32> CollectWithDescendants(const ActorList& actors,
                                                                 const std::vector<uint32>& roots);

        [[nodiscard]] bool CanReparent(const ActorList& actors, uint32 child, uint32 parent);

        [[nodiscard]] const char* ActorDisplayName(const SceneActor* object);

        [[nodiscard]] AABB PickLocalBounds(const SceneActor* object) noexcept;

        [[nodiscard]] std::size_t FindPlayerActorIndex(const nlohmann::json& scene) noexcept;
    }
}
