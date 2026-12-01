#pragma once

#include "NSlib/CoreObject/SceneActor.h"

namespace NS
{
    class LightActor : public SceneActor
    {
    public:
        NS_REFLECT_NONE(LightActor, SceneActor)

    protected:
        void OnInit() override;
    };
}
