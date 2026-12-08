#pragma once

#include "NSlib/CoreObject/SceneActor.h"

namespace NS
{
    //! Model の形状を MeshCollider に使う静的な地形
    class MapPartsActor : public SceneActor
    {
    public:
        NS_REFLECT_CLASS(MapPartsActor, SceneActor)

    protected:
        void OnInit() override;
    };
}
