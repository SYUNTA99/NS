#pragma once

#include "NSlib/CoreObject/Object.h"

#include <string>

//! 背景に出すシーンの名前と、そのシーンから出すアクターの種類
class SceneBackdropParams : public NS::Object
{
public:
    //! Assets からの .scene を除いた名前
    [[nodiscard]] const std::string& SceneName() const noexcept { return m_sceneName; }

    //! .actor の名前をカンマで区切った一覧。前後の空白は無視する
    [[nodiscard]] const std::string& ActorKinds() const noexcept { return m_actorKinds; }

    NS_REFLECT_CLASS(SceneBackdropParams, NS::Object)

private:
    NS_SHARED("背景のシーン", m_sceneName);
    std::string m_sceneName = "Scenes/stages/apricot_ruins";
    // 項目に文字列の一覧の型が無いので、カンマで区切った 1 つの文字列で持つ
    NS_SHARED("出すアクターの種類", m_actorKinds);
    std::string m_actorKinds = "MapPartsActor, RuinDecorationActor, WaterActor, ApricotLight";
};
