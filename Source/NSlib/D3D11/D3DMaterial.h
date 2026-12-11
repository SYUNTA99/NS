#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Types.h"
#include "NSlib/D3D11/D3DPipeline.h"

#include <cstddef>
#include <map>
#include <memory>
#include <span>
#include <vector>

namespace NS
{
    class D3DDevice;
    class D3DShader;
    class D3DTexture;
    class D3DMesh;
    class D3DBuffer;

    struct D3DMaterialDesc
    {
        D3DShader* vertexShader = nullptr;
        D3DShader* pixelShader = nullptr;
        std::size_t constantBufferSize = 0;
        std::size_t materialParamsSize = 0;
        BlendMode blend = BlendMode::Opaque;
        //! 偽なら、不透明でもシャドウマップに入れない
        bool castShadow = true;
        int renderPriority = 0;
    };

    //! シェーダーとテクスチャ、定数バッファを組み合わせるマテリアル
    class D3DMaterial : public NonCopyable
    {
    public:
        [[nodiscard]] static std::unique_ptr<D3DMaterial> Create(const D3DMaterialDesc& desc);

        ~D3DMaterial();

        [[nodiscard]] bool IsValid() const noexcept;

        [[nodiscard]] bool IsUsingFallback() const noexcept;

        [[nodiscard]] BlendMode Blend() const noexcept;
        [[nodiscard]] int RenderPriority() const noexcept;
        //! 不透明で、ピクセルシェーダが影のテクスチャを読む材質が光を受ける。電球・遠景の板・水は受けない
        [[nodiscard]] static bool IsLitByScene(BlendMode blend, bool readsShadowMap) noexcept;
        [[nodiscard]] bool IsLitByScene() const noexcept;
        //! 光を受ける材質のうち、.mat で影を切っていない物が影を落とす
        [[nodiscard]] bool CastsShadow() const noexcept;

        void SetTexture(uint slot, const D3DTexture* texture) noexcept;

        template <typename T> void SetParams(D3DDevice& device, const T& params) noexcept
        {
            static_assert((sizeof(T) % 16) == 0,
                          "D3DMaterial::SetParams<T> は sizeof(T) が 16 byte 倍数で alignas(16) 必須");
            static_assert(alignof(T) >= 16,
                          "D3DMaterial::SetParams<T> は struct alignas(16) 必須 (Vector3 16-byte 境界)");
            UpdateParamsRaw(device, &params, sizeof(T));
        }

        void SetMaterialParams(std::span<const std::byte> bytes) noexcept;

        //! 描画の直前にシェーダー・テクスチャ・定数バッファ・サンプラを設定する
        void Bind(D3DDevice& device) noexcept;

        void CreateInputLayoutFor(D3DMesh& mesh) noexcept;

    private:
        explicit D3DMaterial(const D3DMaterialDesc& desc);

        void UpdateParamsRaw(D3DDevice& device, const void* data, std::size_t bytes) noexcept;

        D3DShader* m_vertexShader = nullptr;
        D3DShader* m_pixelShader = nullptr;
        std::map<uint, const D3DTexture*> m_textures;
        std::unique_ptr<D3DBuffer> m_cb;
        std::unique_ptr<D3DBuffer> m_materialParams;
        std::vector<std::byte> m_materialParamBytes;
        bool m_materialParamsDirty = false;
        BlendMode m_blend = BlendMode::Opaque;
        bool m_castShadow = true;
        int m_renderPriority = 0;
        bool m_valid = false;
    };
}
