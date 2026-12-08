#pragma once

#include "NSlib/CoreObject/SceneActor.h"

class RuinDecorationActor : public NS::SceneActor
{
public:
    NS_REFLECT_CLASS(RuinDecorationActor, NS::SceneActor)

protected:
    void OnInit() override;
};
