#pragma once

namespace NS
{
    // 頂点やシェーダー定数に格納する浮動小数点の成分。
    struct Float2
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    struct Float3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    struct Float4
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 0.0f;
    };

    struct Float4x4
    {
        float m[4][4]{};
    };

    static_assert(sizeof(Float2) == 8);
    static_assert(sizeof(Float3) == 12);
    static_assert(sizeof(Float4) == 16);
    static_assert(sizeof(Float4x4) == 64);
}
