#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"

#include <memory>

namespace NS
{
    class D3DBuffer;
    class D3DDevice;
    class D3DPipeline;
    class D3DShader;
    class D3DTexture;
    struct BuiltinShaders;

    //! outline.ps.hlsl の cbuffer OutlineCB とレイアウトを一致させる
    struct alignas(16) OutlineCB
    {
        Float2 depthTexel{};
        float nearPlane = 0.0f;
        float farPlane = 0.0f;
        //! 隣を見に行く距離 (深度のテクスチャのピクセル)。線の太さになる
        float widthPixels = 1.0f;
        float depthEdge = 0.0f;
        float creaseEdge = 0.0f;
        float darkness = 0.0f;
    };
    static_assert(sizeof(OutlineCB) == 32, "OutlineCB は HLSL の cbuffer OutlineCB とバイト一致が必要");

    struct OutlineSettings
    {
        //! 高さ 720 の画面での線の太さ (ピクセル)。画面の高さに比例させる
        float widthAt720 = 1.5f;
        //! 視点からの距離に対して、隣の深度がこの割合より奥なら物の外形として線を引く
        float depthEdge = 0.04f;
        //! 両隣との距離の逆数の 2 階の差分 (自分の値で割った物) がこれより大きい折れ目に線を引く。平らな面では 0 になり、模様には引かない
        float creaseEdge = 0.01f;
        //! 線の所で、今の色を線の色へ寄せる割合
        float darkness = 0.85f;
    };

    struct OutlineView
    {
        float nearPlane = 0.1f;
        float farPlane = 1000.0f;
    };

    [[nodiscard]] OutlineCB MakeOutlineConstants(const OutlineSettings& settings,
                                                 const OutlineView& view,
                                                 Size2D depthSize) noexcept;

    //! 空を描いた後の深度から、物の外形と面の折れ目を見つけて、今の描画先に暗い線を重ねる
    class Outline : public NonCopyable
    {
    public:
        Outline(const OutlineSettings& settings, const BuiltinShaders& shaders) noexcept;
        ~Outline();

        [[nodiscard]] bool IsValid() const noexcept { return m_valid; }

        //! depth は今の描画先と同じ大きさの深度。描画先とビューポートは呼ぶ前の物に戻す
        void Apply(D3DDevice& device, const D3DTexture& depth, const OutlineView& view) noexcept;

    private:
        OutlineSettings m_settings{};

        D3DShader* m_vs = nullptr;
        D3DShader* m_ps = nullptr;
        std::unique_ptr<D3DPipeline> m_pipeline;
        std::unique_ptr<D3DBuffer> m_cb;

        bool m_valid = false;
    };
}
