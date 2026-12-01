#pragma once

//! マテリアルのシェーダーの値を ImGui のフィールドで直す関数

#include "NSlib/Core/Types.h"

namespace NS
{
    struct MaterialParamValue;
}

namespace NS
{
    namespace Ed
    {
        inline constexpr const char* k_MaterialFloatFormat = "%.3f";

        bool DragParamFloats(MaterialParamValue& value);

        bool DragParamInteger(int64 lowest, int64 highest, MaterialParamValue& value);

        bool DrawParamBool(MaterialParamValue& value);
    }
}
