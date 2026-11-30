#include "NSlib/CoreObject/Reflection/ReflectedSubObjs.h"

#include "NSlib/CoreObject/SceneActor.h"

namespace NS
{
    namespace
    {
        void VisitReflectedSubObjs(const SceneActor& actor,
                                     const ReflectionInfo* info,
                                     const SubObjFieldVisitor& visit)
        {
            if (info == nullptr)
            {
                return;
            }
            VisitReflectedSubObjs(actor, info->base, visit);
            for (std::size_t i = 0; i < info->subObjCount; ++i)
            {
                const SubObjInfo& field = info->subObjs[i];
                if (Object* part = field.get(&actor))
                {
                    visit(field, part);
                }
            }
        }
    } // namespace

    void ForEachReflectedSubObj(const SceneActor* actor, const SubObjFieldVisitor& visit)
    {
        NS_ASSERT(Scene, actor != nullptr, "ForEachReflectedSubObj: アクターが null");
        VisitReflectedSubObjs(*actor, actor->GetReflection(), visit);
    }

} // namespace NS
