#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Gfx/D3DBuffer.h"
#include "NSlib/Gfx/D3dCommon.h"

#include <array>
#include <memory>
#include <string>

namespace NS
{
    namespace Gfx
    {
        struct D3DTextureDesc
        {
            std::string path;
            UINT width = 0;
            UINT height = 0;
            DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM;
            UINT bindFlags = D3D11_BIND_SHADER_RESOURCE;
            DXGI_FORMAT viewFormat = DXGI_FORMAT_UNKNOWN;
        };

        class D3DTexture : public NonCopyable
        {
        public:
            [[nodiscard]] static std::unique_ptr<D3DTexture> Create(const D3DTextureDesc& desc) noexcept;

            [[nodiscard]] static std::unique_ptr<D3DTexture> Create(ComPtr<ID3D11Texture2D> existing, UINT bindFlags) noexcept;

            [[nodiscard]] static std::unique_ptr<D3DTexture> CreateCubeFromDds(const std::string& path) noexcept;

            [[nodiscard]] static std::unique_ptr<D3DTexture>
            CreateCubeFromFaces(const std::array<std::string, 6>& facePaths) noexcept;

            [[nodiscard]] static std::unique_ptr<D3DTexture> CreateCubeFallback() noexcept;

            ~D3DTexture();

            [[nodiscard]] bool IsValid() const noexcept;

            [[nodiscard]] Size2D Size() const noexcept;

            [[nodiscard]] bool IsUsingFallback() const noexcept;

            [[nodiscard]] ID3D11Texture2D* Native() const noexcept;

            [[nodiscard]] ID3D11ShaderResourceView* Srv() const noexcept;

            //! 描画先にするレンダーターゲットビューを取得する
            [[nodiscard]] ID3D11RenderTargetView* Rtv() const noexcept;

            [[nodiscard]] ID3D11DepthStencilView* Dsv() const noexcept;

        private:
            D3DTexture() noexcept = default;

            void AdoptLoaded(ID3D11Device* device, ComPtr<ID3D11Resource> loaded, bool cube) noexcept;

            ComPtr<ID3D11Texture2D> m_tex;
            ComPtr<ID3D11ShaderResourceView> m_srv;
            ComPtr<ID3D11RenderTargetView> m_rtv;
            ComPtr<ID3D11DepthStencilView> m_dsv;
            Size2D m_size{0, 0};
            bool m_fallback = false;
        };

        //! RTV / DSV などのビューから裏の 2D テクスチャを取る
        [[nodiscard]] ComPtr<ID3D11Texture2D> ViewTexture2D(ID3D11View* view,
                                                            D3D11_TEXTURE2D_DESC* outDesc = nullptr) noexcept;
    }
}
