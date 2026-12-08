#pragma once

#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"

#include <string_view>

class TestEmptyActor final : public NS::SceneActor
{
public:
    NS_REFLECT_CLASS(TestEmptyActor, NS::SceneActor)
};

//! 立方体のモデルを player.mat で描くだけのアクター
class TestBoxActor final : public NS::SceneActor
{
public:
    NS_REFLECT_CLASS(TestBoxActor, NS::SceneActor)

    [[nodiscard]] NS::Model* Body() const noexcept { return m_body; }

protected:
    void OnInit() override
    {
        m_body = CreateSubObj(m_model);
        m_body->SetMeshRef("cube");
        m_body->SetMaterialRef("Assets/Materials/player.mat");
    }

private:
    NS::Model* m_body = nullptr;
};

//! テストのアクターを、ゲームと同じく .actor を通してシーンに入れる
template <class T>
T* SpawnFromActorFile(NS::Scene& scene,
                      std::string_view actorFile,
                      std::string_view name = {},
                      const nlohmann::json& subObjs = nlohmann::json::object())
{
    nlohmann::json actorJson = NS::MakeActorJson();
    NS::SetActorJsonId(actorJson, scene.Actors().AllocateActorId());
    NS::SetActorJsonFile(actorJson, actorFile);
    NS::SetActorJsonName(actorJson, name);
    if (!subObjs.empty())
    {
        NS::ActorJsonSubObjs(actorJson) = subObjs;
    }
    return NS::Cast<T>(scene.SpawnFromJson(actorJson));
}
