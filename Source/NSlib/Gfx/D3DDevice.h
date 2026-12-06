#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Gfx/D3dCommon.h"
#include "NSlib/Gfx/D3DShader.h"
#include "NSlib/Core/Windows/Window.h"

#include "NSlib/Core/Types.h"
#include <array>
#include <cstddef>
#include <filesystem>
#include <vector>

namespace NS
{
    namespace Gfx
    {
        struct D3DDeviceDesc
        {
            bool enableDebugLayer = false;
            bool vsync = true;
            Color clearColor{0.10f, 0.10f, 0.15f, 1.0f};
        };

        class D3DBuffer;
        class D3DCommandList;
        class D3DCommonStates;
        class D3DRenderTarget;
        class D3DTexture;
        class D3DPipeline;
        enum class BlendMode;

        //! ウィンドウに対応する D3D11 の描画基盤
        class D3DDevice : public NonCopyable
        {
        public:
            D3DDevice(const D3DDeviceDesc& desc, OS::Window& window) noexcept;
            D3DDevice(const D3DDeviceDesc& desc, D3D_DRIVER_TYPE driverType) noexcept;
            ~D3DDevice();

            [[nodiscard]] static D3DDevice* Current() noexcept;

            [[nodiscard]] ID3D11Device* Native() const noexcept;
            [[nodiscard]] ID3D11DeviceContext* NativeContext() const noexcept;

            [[nodiscard]] bool IsValid() const noexcept;

            void BeginFrame(float r, float g, float b, float a) noexcept;

            void BeginFrame() noexcept;

            [[nodiscard]] const Color& ClearColor() const noexcept;

            void EndFrame() noexcept;

            void Resize(Size2D size) noexcept;

            //! 最後に差したビューの大きさを取得する
            [[nodiscard]] Size2D Size() const noexcept;

            void SetSceneTarget(D3DRenderTarget* target) noexcept;

            void BeginSceneView(D3DRenderTarget* target) noexcept;

            void BindBackbuffer() noexcept;

            [[nodiscard]] bool CaptureBackbufferToPng(const std::filesystem::path& path) noexcept;

            [[nodiscard]] bool ReadBackbufferPixels(std::vector<uint8>& outBgra, Size2D& outSize) noexcept;

            [[nodiscard]] D3DCommonStates& States() noexcept;

            //! 描画コマンドの発行やリソース更新などを記録するためのコマンドリスト
            [[nodiscard]] D3DCommandList& Commands() noexcept;

            [[nodiscard]] const D3DPipeline& CommonPipeline(BlendMode blend, bool twoSided = false) const noexcept;

            [[nodiscard]] const D3DPipeline& OccludedPipeline(bool twoSided = false) const noexcept;

            //! ゲーム側が b4..b13 へ任意の型付き定数バッファを差し込むためのバインド口
            void BindCustomConstantBuffer(uint slot, const void* data, std::size_t size) noexcept;
            void UnbindCustomConstantBuffer(uint slot) noexcept;

        private:
            [[nodiscard]] bool InitializeResources() noexcept;

            static D3DDevice* s_instance;

            void BindTarget(ID3D11RenderTargetView* rtv, ID3D11DepthStencilView* dsv, Size2D size) noexcept;

            ComPtr<ID3D11Device> m_device;
            ComPtr<ID3D11DeviceContext> m_context;
            ComPtr<IDXGISwapChain> m_swapchain;
            std::unique_ptr<D3DTexture> m_backbuffer;
            std::unique_ptr<D3DTexture> m_depth;
            std::unique_ptr<D3DCommandList> m_commands;
            std::unique_ptr<D3DCommonStates> m_states;
            std::unique_ptr<D3DPipeline> m_commonPipelines[2][3];
            std::unique_ptr<D3DPipeline> m_occludedPipelines[2];
            std::array<std::unique_ptr<D3DBuffer>, MAX_CONSTANT_BUFFER_SLOTS> m_customConstantBuffers;
            D3DRenderTarget* m_sceneTarget = nullptr;
            Size2D m_boundSize{};                     // 最後に差したビューの大きさ
            OS::Window* m_window = nullptr;
            Color m_clearColor{};
            bool m_vsync = true;
            bool m_valid = false;
            bool m_resizeCallbackRegistered = false;
        };
    }
}
