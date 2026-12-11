#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreRender/RenderSettings.h"

#include <array>

namespace NS
{
    struct alignas(16) ViewConstants
    {
        Float4x4 viewProj = Matrix::Identity.ToFloat4x4();
        // 照明の既定値はプロジェクト描画既定値の RenderSettings と共有し、値の二重管理を避ける
        Float3 lightDir = RenderSettings{}.lightDir;
        float lightDirPad = 0.0f;
        Float3 lightColor = RenderSettings{}.lightColor;
        float lightColorPad = 0.0f;
        Float3 ambientColor = RenderSettings{}.ambientColor;
        float ambientColorPad = 0.0f;
        Float3 groundColor = RenderSettings{}.groundColor;
        float exposure = RenderSettings{}.exposure;
        Float3 cameraPosition{};
        float sceneTimeSeconds = 0.0f;
        //! 世界の位置を影のテクスチャの位置と、平行光から見た深度へ写す行列
        Float4x4 shadowViewProj = Matrix::Identity.ToFloat4x4();
        //! 影の中で平行光を消す割合。0 なら影を読まない。影のテクスチャを描かない視点で、全部が影に入らないようにする
        float shadowStrength = 0.0f;
        //! 影のテクスチャの 1 テクセルが覆う世界の長さ (m)。面の向きへ位置をずらして比べる量に使う
        float shadowTexelWorld = 0.0f;
        //! 遠くの面を空の色へ寄せる強さ。空のキューブマップを結んでいない描画では 0 にして、もやを黒くしない
        float hazeStrength = 0.0f;
        float hazePad = 0.0f;
    };
    static_assert(sizeof(ViewConstants) == 224, "ViewConstants の大きさは Common.hlsli の ViewCB と同じ 224 バイト");
    static_assert(alignof(ViewConstants) == 16, "ViewConstants は 16 バイト境界");

    struct alignas(16) ObjectConstants
    {
        Float4x4 world = Matrix::Identity.ToFloat4x4();
        Float3 baseColor{1.0f, 1.0f, 1.0f};
        float opacity = 1.0f;
    };
    static_assert(sizeof(ObjectConstants) == 80, "ObjectConstants の大きさは Common.hlsli の ObjectCB と同じ 80 バイト");
    static_assert(alignof(ObjectConstants) == 16, "ObjectConstants は 16 バイト境界");
}
