#pragma once

#include "NSlib/CoreObject/Object.h"

#include <functional>

namespace NS
{
    class SceneActor;

    using SubObjFieldVisitor = std::function<void(const SubObjInfo&, Object*)>;

    void ForEachReflectedSubObj(const SceneActor* actor, const SubObjFieldVisitor& visit);

    template <class T, class Visitor> void ForEachReflectedSubObj(const SceneActor* actor, Visitor&& visit)
    {
        ForEachReflectedSubObj(actor, [&visit](const SubObjInfo&, Object* part) {
            if (T* obj = Cast<T>(part))
            {
                visit(*obj);
            }
        });
    }

}
