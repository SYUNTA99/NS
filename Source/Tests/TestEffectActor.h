#pragma once

#include "NSlib/CoreObject/SubObjs/EffectObj.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/SceneActor.h"

class TestEffectActor : public NS::SceneActor
{
public:
    NS_REFLECT_CLASS(TestEffectActor, NS::SceneActor)

protected:
    void OnInit() override { CreateSubObj(m_effect); }
};
