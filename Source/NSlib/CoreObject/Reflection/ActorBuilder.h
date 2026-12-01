#pragma once

// アクターが自分を JSON へ書き出し、JSON から組み上がる経路

#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/SceneActor.h"

#include <memory>

namespace NS
{
    class Scene;
    class Object;

    void ApplyActorSubObjs(SceneActor* obj, const nlohmann::json& actorJson);

    [[nodiscard]] std::unique_ptr<SceneActor> ActorFromJson(const nlohmann::json& actorJson, Scene& scene);

    [[nodiscard]] nlohmann::json ActorToJson(const SceneActor* obj);

    [[nodiscard]] nlohmann::json MakeActorHeaderJson(const SceneActor* obj, uint32 id);
}
