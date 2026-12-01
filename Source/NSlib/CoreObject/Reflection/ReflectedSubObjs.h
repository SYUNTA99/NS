#pragma once

#include "NSlib/CoreObject/Reflection/Reflection.h"

#include <functional>

namespace NS
{
    class SceneActor;
    class Object;

    using SubObjFieldVisitor = std::function<void(const SubObjInfo&, Object*)>;

    void ForEachReflectedSubObj(const SceneActor* actor, const SubObjFieldVisitor& visit);

}
