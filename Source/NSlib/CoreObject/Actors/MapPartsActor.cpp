#include "NSlib/CoreObject/Actors/MapPartsActor.h"

#include "NSlib/CoreObject/SubObjs/MeshCollider.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"

namespace NS
{
    void MapPartsActor::OnInit()
    {
        CreateSubObj(m_model);
        // 当たりは見た目のメッシュの三角形そのもの。メッシュを差し替えると当たりも付いて来る
        CreateSubObj<Collider, MeshCollider>(m_collider);
    }

    NS_PLACEABLE(MapPartsActor, "地形の部品")
} // namespace NS
