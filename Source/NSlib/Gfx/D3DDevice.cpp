#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Core/Types.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Windows/StringUtils.h"
#include "NSlib/Gfx/D3DBuffer.h"
#include "NSlib/Gfx/D3DCommandList.h"
#include "NSlib/Gfx/D3DCommonStates.h"
#include "NSlib/Gfx/D3dCommon.h"
#include "NSlib/Gfx/D3DMesh.h"
#include "NSlib/Gfx/D3DPipeline.h"
#include "NSlib/Gfx/D3DRenderTarget.h"
#include "NSlib/Gfx/D3DShader.h"
#include "NSlib/Gfx/D3DTexture.h"
#include "NSlib/Gfx/detail/CommonPipelines.h"
#include "ThirdParty/DirectXTex/ScreenGrab/ScreenGrab11.h"

#include <cstring>
#include <utility>

#include <dxgi1_6.h>
#include <wincodec.h>

#include <iterator>
#include <memory>
#include <new>

namespace NS
{
    namespace Gfx
    {
        D3DDevice* D3DDevice::s_instance = nullptr;

        namespace
        {
            // DXGI が性能の高い順に並べた 1 番目のアダプタ
            ComPtr<IDXGIAdapter1> HighPerformanceAdapter()
            {
                ComPtr<IDXGIFactory6> factory;
                HRESULT hr = ::CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf()));
                if (FAILED(hr))
                {
                    NS_LOG_WARN("DXGI ファクトリを作れない。既定のアダプタを使う (hr=0x{:X})", static_cast<uint>(hr));
                    return nullptr;
                }
                ComPtr<IDXGIAdapter1> adapter;
                hr = factory->EnumAdapterByGpuPreference(
                    0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(adapter.GetAddressOf()));
                if (FAILED(hr))
                {
                    NS_LOG_WARN("高性能のアダプタを選べない。既定を使う (hr=0x{:X})", static_cast<uint>(hr));
                    return nullptr;
                }
                DXGI_ADAPTER_DESC1 desc{};
                if (SUCCEEDED(adapter->GetDesc1(&desc)))
                {
                    NS_LOG_INFO("D3D11 のアダプタ: {}", OS::StringUtils::Utf8FromWide(desc.Description));
                }
                return adapter;
            }

            bool TryCreateDeviceAndSwapChain(HWND hwnd,
                                             IDXGIAdapter* adapter,
                                             int width,
                                             int height,
                                             UINT createFlags,
                                             ComPtr<ID3D11Device>& outDevice,
                                             ComPtr<ID3D11DeviceContext>& outContext,
                                             ComPtr<IDXGISwapChain>& outSwapchain)
            {
                DXGI_SWAP_CHAIN_DESC scd{};
                scd.BufferCount = 1;
                scd.BufferDesc.Width = static_cast<UINT>(width);
                scd.BufferDesc.Height = static_cast<UINT>(height);
                scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                scd.BufferDesc.RefreshRate.Numerator = 60;
                scd.BufferDesc.RefreshRate.Denominator = 1;
                scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
                scd.OutputWindow = hwnd;
                scd.SampleDesc.Count = 1;
                scd.SampleDesc.Quality = 0;
                scd.Windowed = TRUE;
                scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

                const D3D_FEATURE_LEVEL featureLevels[] = {D3D_FEATURE_LEVEL_11_0};
                D3D_FEATURE_LEVEL got = D3D_FEATURE_LEVEL_11_0;

                D3D_DRIVER_TYPE driverType = D3D_DRIVER_TYPE_HARDWARE;
                if (adapter != nullptr)
                {
                    driverType = D3D_DRIVER_TYPE_UNKNOWN;
                }
                const HRESULT hr = ::D3D11CreateDeviceAndSwapChain(adapter,
                                                                   driverType,
                                                                   nullptr,
                                                                   createFlags,
                                                                   featureLevels,
                                                                   static_cast<UINT>(std::size(featureLevels)),
                                                                   D3D11_SDK_VERSION,
                                                                   &scd,
                                                                   outSwapchain.GetAddressOf(),
                                                                   outDevice.GetAddressOf(),
                                                                   &got,
                                                                   outContext.GetAddressOf());

                if (FAILED(hr))
                {
                    NS_LOG_WARN(
                                "デバイスを作れない (hr=0x{:X}, flags=0x{:X})",
                                static_cast<uint>(hr),
                                static_cast<uint>(createFlags));
                    return false;
                }
                return true;
            }

            void SuppressAltEnter(IDXGISwapChain* swapchain, HWND hwnd)
            {
                ComPtr<IDXGIDevice> dxgiDevice;
                ComPtr<IDXGIAdapter> adapter;
                ComPtr<IDXGIFactory> factory;
                ComPtr<ID3D11Device> dev;

                if (swapchain == nullptr || hwnd == nullptr)
                {
                    return;
                }
                HRESULT hr = swapchain->GetDevice(IID_PPV_ARGS(dev.GetAddressOf()));
                if (FAILED(hr))
                {
                    return;
                }
                hr = dev.As(&dxgiDevice);
                if (FAILED(hr))
                {
                    return;
                }
                hr = dxgiDevice->GetAdapter(adapter.GetAddressOf());
                if (FAILED(hr))
                {
                    return;
                }
                hr = adapter->GetParent(IID_PPV_ARGS(factory.GetAddressOf()));
                if (FAILED(hr))
                {
                    return;
                }
                factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
            }

            // swapchain の backbuffer を RTV D3DTexture として包み、同サイズの depth D3DTexture を生成する
            bool BuildBackbufferTargets(IDXGISwapChain* swapchain,
                                        std::unique_ptr<D3DTexture>& outBackbuffer,
                                        std::unique_ptr<D3DTexture>& outDepth)
            {
                ComPtr<ID3D11Texture2D> bb;
                const HRESULT hr = swapchain->GetBuffer(0, IID_PPV_ARGS(bb.GetAddressOf()));
                if (FAILED(hr))
                {
                    NS_LOG_ERROR("バックバッファを取れない (hr=0x{:X})", static_cast<uint>(hr));
                    return false;
                }

                std::unique_ptr<D3DTexture> backbuffer = D3DTexture::Create(bb, D3D11_BIND_RENDER_TARGET);
                if (backbuffer->Rtv() == nullptr)
                {
                    return false;
                }

                const Size2D size = backbuffer->Size();
                D3DTextureDesc depthDesc{};
                depthDesc.width = static_cast<UINT>(size.width);
                depthDesc.height = static_cast<UINT>(size.height);
                depthDesc.format = DXGI_FORMAT_D24_UNORM_S8_UINT;
                depthDesc.bindFlags = D3D11_BIND_DEPTH_STENCIL;

                std::unique_ptr<D3DTexture> depth = D3DTexture::Create(depthDesc);
                if (depth->Dsv() == nullptr)
                {
                    return false;
                }

                outBackbuffer = std::move(backbuffer);
                outDepth = std::move(depth);
                return true;
            }
        }

        D3DDevice::D3DDevice(const D3DDeviceDesc& desc, OS::Window& window) noexcept
        {
            if (s_instance != nullptr)
            {
                NS_LOG_ERROR("2 つ目の D3DDevice は作れない");
                return;
            }
            m_window = &window;
            m_vsync = desc.vsync;
            m_clearColor = desc.clearColor;

            if (!window.IsValid())
            {
                NS_LOG_ERROR("無効な Window では D3DDevice を作れない");
                return;
            }

            HWND hwnd = window.NativeHandle();
            const Size2D winSize = window.Size();
            const int w = winSize.width;
            const int h = winSize.height;

            UINT createFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
            if (desc.enableDebugLayer)
            {
                createFlags |= D3D11_CREATE_DEVICE_DEBUG;
            }

            const ComPtr<IDXGIAdapter1> adapter = HighPerformanceAdapter();
            bool ok =
                TryCreateDeviceAndSwapChain(hwnd, adapter.Get(), w, h, createFlags, m_device, m_context, m_swapchain);
            if (!ok && desc.enableDebugLayer)
            {
                createFlags &= ~static_cast<UINT>(D3D11_CREATE_DEVICE_DEBUG);
                ok = TryCreateDeviceAndSwapChain(
                    hwnd, adapter.Get(), w, h, createFlags, m_device, m_context, m_swapchain);
            }
            // 選んだアダプタで作れなくても、既定のアダプタなら作れる場合がある
            if (!ok && adapter)
            {
                ok = TryCreateDeviceAndSwapChain(hwnd, nullptr, w, h, createFlags, m_device, m_context, m_swapchain);
            }
            if (!ok)
            {
                NS_LOG_ERROR("D3D11 デバイスを作れない");
                return;
            }

            SuppressAltEnter(m_swapchain.Get(), hwnd);

            if (!InitializeResources())
            {
                return;
            }
            if (!BuildBackbufferTargets(m_swapchain.Get(), m_backbuffer, m_depth))
            {
                s_instance = nullptr;
                return;
            }
            m_boundSize = m_backbuffer->Size();

            window.SetResizeCallback([this](Size2D rs) { this->Resize(rs); });
            m_resizeCallbackRegistered = true;

            m_valid = true;
        }

        D3DDevice::D3DDevice(const D3DDeviceDesc& desc, D3D_DRIVER_TYPE driverType) noexcept
            : m_clearColor(desc.clearColor), m_vsync(desc.vsync)
        {
            if (s_instance != nullptr)
            {
                NS_LOG_ERROR("2 つ目の D3DDevice は作れない");
                return;
            }
            UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
            if (desc.enableDebugLayer)
            {
                flags |= D3D11_CREATE_DEVICE_DEBUG;
            }
            const D3D_FEATURE_LEVEL levels[]{D3D_FEATURE_LEVEL_11_0};
            const auto create = [&](UINT createFlags) {
                return ::D3D11CreateDevice(nullptr, driverType, nullptr, createFlags, levels,
                                          static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION,
                                          m_device.GetAddressOf(), nullptr, m_context.GetAddressOf());
            };
            HRESULT hr = create(flags);
            if (FAILED(hr) && desc.enableDebugLayer)
            {
                NS_LOG_WARN("Debug Layer 付きで作れない。無しで作り直す (hr=0x{:X})", static_cast<uint>(hr));
                m_device.Reset();
                m_context.Reset();
                flags &= ~static_cast<UINT>(D3D11_CREATE_DEVICE_DEBUG);
                hr = create(flags);
            }
            if (FAILED(hr))
            {
                NS_LOG_ERROR("ウィンドウ無しの D3DDevice を作れない (hr=0x{:X})", static_cast<uint>(hr));
                return;
            }
            m_valid = InitializeResources();
        }

        bool D3DDevice::InitializeResources() noexcept
        {
            // private コンストラクタは make_unique から呼べない
            m_commands.reset(new (std::nothrow) D3DCommandList(m_context.Get()));
            m_states.reset(new (std::nothrow) D3DCommonStates(m_device.Get()));
            if (!m_commands || !m_states || !m_states->IsValid())
            {
                NS_LOG_ERROR("コマンドリストか共通ステートを作れない");
                return false;
            }
            // 生成関数が所有者から装置を取るため、共通パイプラインを作る前に公開する
            s_instance = this;
            if (!detail::CreateCommonPipelines(m_commonPipelines, m_occludedPipelines))
            {
                s_instance = nullptr;
                return false;
            }
            return true;
        }

        D3DDevice* D3DDevice::Current() noexcept { return s_instance; }
        ID3D11Device* D3DDevice::Native() const noexcept { return m_device.Get(); }
        ID3D11DeviceContext* D3DDevice::NativeContext() const noexcept { return m_context.Get(); }

        D3DDevice::~D3DDevice()
        {
            // コンストラクタで登録したリサイズ購読を解除し、Window 側の発火で無効参照を踏むのを防ぐ
            if (m_resizeCallbackRegistered && m_window != nullptr)
            {
                m_window->SetResizeCallback(nullptr);
            }
            if (s_instance == this)
            {
                s_instance = nullptr;
            }
            if (m_context)
            {
                m_context->ClearState();
                m_context->Flush();
            }
            // この後 m_states / m_backbuffer / m_depth 等のメンバ破棄が宣言の逆順で走るが、現在の装置の参照は既に空のため、各リソースのデストラクタは装置を取得しないこと
        }

        bool D3DDevice::IsValid() const noexcept { return m_valid; }

        bool D3DDevice::CaptureBackbufferToPng(const std::filesystem::path& path) noexcept
        {
            if (!m_valid || !m_swapchain || !m_context)
            {
                return false;
            }

            ComPtr<ID3D11Texture2D> backbuffer;
            HRESULT hr = m_swapchain->GetBuffer(0, IID_PPV_ARGS(backbuffer.GetAddressOf()));
            if (FAILED(hr))
            {
                NS_LOG_ERROR(
                    "バックバッファを取れない (hr=0x{:08X})", static_cast<uint>(hr));
                return false;
            }

            hr =
                DirectX::SaveWICTextureToFile(m_context.Get(), backbuffer.Get(), GUID_ContainerFormatPng, path.c_str());
            if (FAILED(hr))
            {
                NS_LOG_ERROR(
                             "PNG を書き出せない ({}, hr=0x{:08X})",
                             path.string(),
                             static_cast<uint>(hr));
                return false;
            }
            return true;
        }

        bool D3DDevice::ReadBackbufferPixels(std::vector<uint8>& outBgra, Size2D& outSize) noexcept
        {
            if (!m_valid || !m_swapchain || !m_context)
            {
                return false;
            }

            ComPtr<ID3D11Texture2D> backbuffer;
            HRESULT hr = m_swapchain->GetBuffer(0, IID_PPV_ARGS(backbuffer.GetAddressOf()));
            if (FAILED(hr))
            {
                NS_LOG_ERROR(
                    "バックバッファを取れない (hr=0x{:08X})", static_cast<uint>(hr));
                return false;
            }

            D3D11_TEXTURE2D_DESC desc{};
            backbuffer->GetDesc(&desc);

            const bool redAndBlueSwapped =
                desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM || desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
            const bool alreadyBgra =
                desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM || desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
            if (!redAndBlueSwapped && !alreadyBgra)
            {
                // R8G8B8A8 と B8G8R8A8 の UNORM 以外は BGRA に直せず、渡すと色が化けたまま気付けない
                NS_LOG_ERROR("BGRA に直せない形式は読めない ({})", static_cast<int>(desc.Format));
                return false;
            }

            // GPU 専用のままでは Map できないので、CPU から読めるコピーへ複コピーするる
            desc.Usage = D3D11_USAGE_STAGING;
            desc.BindFlags = 0u;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            desc.MiscFlags = 0u;

            ComPtr<ID3D11Texture2D> staging;
            ID3D11Device* device = m_device.Get();
            if (device == nullptr)
            {
                return false;
            }
            hr = device->CreateTexture2D(&desc, nullptr, staging.GetAddressOf());
            if (FAILED(hr))
            {
                NS_LOG_ERROR(
                             "読み出し用のテクスチャを作れない (hr=0x{:08X})",
                             static_cast<uint>(hr));
                return false;
            }
            m_context->CopyResource(staging.Get(), backbuffer.Get());

            D3D11_MAPPED_SUBRESOURCE mapped{};
            hr = m_context->Map(staging.Get(), 0u, D3D11_MAP_READ, 0u, &mapped);
            if (FAILED(hr))
            {
                NS_LOG_ERROR("読み出し用のテクスチャを開けない (hr=0x{:08X})", static_cast<uint>(hr));
                return false;
            }

            const std::size_t rowBytes = static_cast<std::size_t>(desc.Width) * 4u;
            outBgra.resize(rowBytes * desc.Height);
            const uint8* source = static_cast<const uint8*>(mapped.pData);
            for (UINT y = 0; y < desc.Height; ++y)
            {
                std::memcpy(
                    outBgra.data() + rowBytes * y, source + static_cast<std::size_t>(mapped.RowPitch) * y, rowBytes);
            }
            m_context->Unmap(staging.Get(), 0u);

            if (redAndBlueSwapped)
            {
                // R8G8B8A8 の backbuffer は RGBA 並びなので、入れ替えないと赤と青が逆になる
                for (std::size_t at = 0; at + 2u < outBgra.size(); at += 4u)
                {
                    std::swap(outBgra[at], outBgra[at + 2u]);
                }
            }

            outSize = Size2D{static_cast<int>(desc.Width), static_cast<int>(desc.Height)};
            return true;
        }

        const D3DPipeline& D3DDevice::CommonPipeline(BlendMode blend, bool twoSided) const noexcept
        {
            int sided = 0;
            if (twoSided)
            {
                sided = 1;
            }
            int index = 0;
            switch (blend)
            {
            case BlendMode::Alpha:
                index = 1;
                break;
            case BlendMode::Additive:
                index = 2;
                break;
            case BlendMode::Opaque:
            default:
                index = 0;
                break;
            }
            NS_ASSERT(
                m_commonPipelines[sided][index], "共通パイプラインが null");
            return *m_commonPipelines[sided][index];
        }

        const D3DPipeline& D3DDevice::OccludedPipeline(bool twoSided) const noexcept
        {
            int sided = 0;
            if (twoSided)
            {
                sided = 1;
            }
            NS_ASSERT(m_occludedPipelines[sided], "隠れた所のパイプラインが null");
            return *m_occludedPipelines[sided];
        }

        void D3DDevice::BeginFrame(float r, float g, float b, float a) noexcept
        {
            if (!IsValid() || !m_backbuffer || !m_depth || !m_commands)
            {
                return;
            }
            D3DCommandList& cmd = *m_commands;
            ID3D11RenderTargetView* rtv = m_backbuffer->Rtv();
            ID3D11DepthStencilView* dsv = m_depth->Dsv();

            cmd.ClearRenderTarget(rtv, r, g, b, a);
            cmd.ClearDepth(dsv, 1.0f);

            // オフスクリーン設定中はそちらを描画先にする
            if (m_sceneTarget != nullptr && m_sceneTarget->IsValid())
            {
                ID3D11RenderTargetView* sceneRtv = m_sceneTarget->Color()->Rtv();
                ID3D11DepthStencilView* sceneDsv = m_sceneTarget->Depth()->Dsv();
                cmd.ClearRenderTarget(sceneRtv, r, g, b, a);
                cmd.ClearDepth(sceneDsv, 1.0f);
                BindTarget(sceneRtv, sceneDsv, m_sceneTarget->Size());
                return;
            }

            BindTarget(rtv, dsv, m_backbuffer->Size());
        }

        void D3DDevice::BeginFrame() noexcept
        {
            const Color& c = m_clearColor;
            BeginFrame(c.R(), c.G(), c.B(), c.A());
        }

        const Color& D3DDevice::ClearColor() const noexcept { return m_clearColor; }

        void D3DDevice::EndFrame() noexcept
        {
            if (!IsValid() || !m_swapchain)
            {
                return;
            }

            UINT sync = 0;
            if (m_vsync)
            {
                sync = 1;
            }
            const HRESULT hr = m_swapchain->Present(sync, 0);
            if (FAILED(hr))
            {
                NS_LOG_ERROR("画面を Present できない (hr=0x{:X})", static_cast<uint>(hr));
                if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
                {
                    m_valid = false;
                }
            }
        }

        void D3DDevice::Resize(Size2D size) noexcept
        {
            if (!IsValid() || !m_swapchain)
            {
                return;
            }
            if (size.width <= 0 || size.height <= 0)
            {
                return;
            }

            ID3D11DeviceContext* context = m_context.Get();
            // ResizeBuffers の前に backbuffer 参照を全て手放す
            context->OMSetRenderTargets(0, nullptr, nullptr);
            m_backbuffer.reset();
            m_depth.reset();
            m_boundSize = Size2D{0, 0};
            context->ClearState();
            context->Flush();

            // 第 1 引数の 0 と DXGI_FORMAT_UNKNOWN は今のバッファ数とフォーマットを保つ指定
            const HRESULT hr = m_swapchain->ResizeBuffers(
                0, static_cast<UINT>(size.width), static_cast<UINT>(size.height), DXGI_FORMAT_UNKNOWN, 0);
            if (FAILED(hr))
            {
                NS_LOG_ERROR("スワップチェーンの大きさを変えられない (hr=0x{:X})", static_cast<uint>(hr));
                return;
            }

            if (!BuildBackbufferTargets(m_swapchain.Get(), m_backbuffer, m_depth))
            {
                m_valid = false;
                return;
            }
            // ClearState でビューを外したので、次に差すまではバックバッファの大きさを返す
            m_boundSize = m_backbuffer->Size();
        }

        void D3DDevice::SetSceneTarget(D3DRenderTarget* target) noexcept { m_sceneTarget = target; }

        void D3DDevice::BeginSceneView(D3DRenderTarget* target) noexcept
        {
            if (!IsValid() || !m_commands)
            {
                return;
            }
            if (target != nullptr && target->IsValid())
            {
                ID3D11RenderTargetView* rtv = target->Color()->Rtv();
                ID3D11DepthStencilView* dsv = target->Depth()->Dsv();
                const Color& c = m_clearColor;
                m_commands->ClearRenderTarget(rtv, c.R(), c.G(), c.B(), c.A());
                m_commands->ClearDepth(dsv, 1.0f);
                BindTarget(rtv, dsv, target->Size());
                return;
            }
            BindBackbuffer();
        }

        void D3DDevice::BindBackbuffer() noexcept
        {
            if (!IsValid() || !m_backbuffer || !m_depth || !m_commands)
            {
                return;
            }
            BindTarget(m_backbuffer->Rtv(), m_depth->Dsv(), m_backbuffer->Size());
        }

        void D3DDevice::BindTarget(ID3D11RenderTargetView* rtv, ID3D11DepthStencilView* dsv, Size2D size) noexcept
        {
            m_commands->SetRenderTarget(rtv, dsv);
            m_commands->SetViewport(static_cast<float>(size.width), static_cast<float>(size.height));
            m_boundSize = size;
        }

        Size2D D3DDevice::Size() const noexcept { return m_boundSize; }

        D3DCommonStates& D3DDevice::States() noexcept
        {
            NS_ASSERT(m_states, "共通ステートが null");
            return *m_states;
        }

        D3DCommandList& D3DDevice::Commands() noexcept
        {
            NS_ASSERT(m_commands, "コマンドリストが null");
            return *m_commands;
        }

        void D3DDevice::BindCustomConstantBuffer(uint slot, const void* data, std::size_t size) noexcept
        {
            if (!IsValid() || !m_commands || data == nullptr || size == 0u)
            {
                return;
            }
            if (slot < FIRST_CUSTOM_CONSTANT_SLOT || slot >= MAX_CONSTANT_BUFFER_SLOTS || (size % 16u) != 0u)
            {
                NS_LOG_ERROR("カスタム定数のスロットか大きさが不正 (slot={}, size={})", slot, size);
                return;
            }
            std::unique_ptr<D3DBuffer>& buffer = m_customConstantBuffers[slot];
            if (!buffer || !buffer->IsValid() || buffer->ByteSize() < size)
            {
                buffer = D3DBuffer::Create(MakeConstantBufferDesc(size));
                if (!buffer || !buffer->IsValid())
                {
                    buffer.reset();
                    return;
                }
            }
            m_commands->UpdateSubresource(*buffer, data, size);
            m_commands->VSSetConstantBuffer(*buffer, slot);
            m_commands->PSSetConstantBuffer(*buffer, slot);
        }

        void D3DDevice::UnbindCustomConstantBuffer(uint slot) noexcept
        {
            if (!IsValid() || !m_commands)
            {
                return;
            }
            if (slot < FIRST_CUSTOM_CONSTANT_SLOT || slot >= MAX_CONSTANT_BUFFER_SLOTS)
            {
                return;
            }
            m_commands->UnbindConstantBuffer(slot);
        }
    }
}
