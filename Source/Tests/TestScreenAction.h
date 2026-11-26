#pragma once

#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/EntityActor.h"

inline NS::ActionScreenShaderInfo TestFlashItem(float alpha, int frames)
{
    NS::ActionScreenShaderInfo item;
    item.shaderPath = "Shaders/screen_flash.ps.hlsl";
    item.beforeUI = true;
    item.params["color"].numbers = {1.0, 1.0, 1.0, 1.0};
    item.params["alpha"].numbers = {alpha};
    if (frames > 1)
    {
        NS::Curve& curve = item.curves["alpha"].front();
        curve.count = 2;
        curve.keys[0] = {0.0f, alpha};
        curve.keys[1] = {static_cast<float>(frames), 0.0f};
    }
    return item;
}

inline bool PlayTestFlash(NS::EntityActor& actor, float alpha, int frames)
{
    NS::ActorActionInfo action;
    action.name = "Flash";
    action.kind = NS::ActionKind::Cue;
    action.events = {{TestFlashItem(alpha, frames), 0, frames}};
    actor.ActorActionClassObj()->SetActions({std::move(action)});
    return actor.StartCue("Flash");
}
