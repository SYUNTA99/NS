#pragma once

#include "Game/Player/PlayerActor.h"
#include "NSlib/CoreObject/Action/ActorActionInfo.h"
#include "NSlib/CoreObject/SubObjs/Animation.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "TestActorFile.h"
#include "TestSpawn.h"

#include <string>
#include <utility>
#include <vector>

class TestAnimatedPlayerActor final : public PlayerActor
{
public:
    NS_REFLECT_NONE(TestAnimatedPlayerActor, PlayerActor)

protected:
    void OnInit() override
    {
        PlayerActor::OnInit();
        CreateSubObj(m_animation);
    }
};

//! 自機の今の .actor の値で、アニメーションを持つ自機を .actor を通してシーンに入れる
inline TestAnimatedPlayerActor* SpawnTestAnimatedPlayer(NS::Scene& scene, std::string_view name = {})
{
    const nlohmann::json* player = NS::ActorFileLibrary::Get().Find("PlayerActor");
    EXPECT_NE(player, nullptr);
    if (player == nullptr)
    {
        return nullptr;
    }
    nlohmann::json actorFile = *player;
    NS::SetActorFileClass(actorFile, "TestAnimatedPlayerActor");
    // 自機の .actor に無いアニメーションのサブオブジェクトのフィールドは、コードの値で書く
    NS::ActorJsonSubObjs(actorFile)["Animation"] =
        NS::ActorJsonSubObjs(CodeValuesActorFile("TestAnimatedPlayerActor"))["Animation"];
    EXPECT_TRUE(NS::ActorFileLibrary::Get().Set("TestAnimatedPlayerActor", std::move(actorFile)));
    return SpawnFromActorFile<TestAnimatedPlayerActor>(scene, "TestAnimatedPlayerActor", name);
}

//! 動作の名前と、その動作のアニメーションの項目に入れるクリップのパス
using TestActionClips = std::vector<std::pair<std::string, std::string>>;

//! テスト用の間だけ、自機の .actor の動作のアニメーションの項目を clips のクリップに替える
class ScopedPlayerActionClips
{
public:
    explicit ScopedPlayerActionClips(TestActionClips clips)
        : m_edit("PlayerActor", [&clips](nlohmann::json& actorFile) {
              std::vector<NS::ActorActionInfo> actions = NS::ReadActorActions("PlayerActor", actorFile);
              for (const std::pair<std::string, std::string>& clip : clips)
              {
                  NS::ActionAnimInfo item;
                  NS::LoadAssetField(item.clip, clip.second);
                  NS::ActorActionInfo* target = nullptr;
                  for (NS::ActorActionInfo& action : actions)
                  {
                      if (action.name == clip.first)
                      {
                          target = &action;
                      }
                  }
                  if (target == nullptr)
                  {
                      target = &actions.emplace_back();
                      target->name = clip.first;
                  }
                  target->events = {NS::ActorActionEvent{.item = item, .start = 0, .length = 1}};
              }
              NS::WriteActorActions(actorFile, actions);
          })
    {
    }

private:
    ScopedActorFileEdit m_edit;
};
