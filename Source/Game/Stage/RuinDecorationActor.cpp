#include "Game/Stage/RuinDecorationActor.h"

#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"

void RuinDecorationActor::OnInit()
{
    CreateSubObj(m_model);
}

NS_PLACEABLE(RuinDecorationActor, "Ruin decoration")
