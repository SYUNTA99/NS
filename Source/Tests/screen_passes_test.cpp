#include "NSlib/Gfx/Render/ScreenPasses.h"
#include "NSlib/Core/Windows/Window.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Gfx/D3DTexture.h"
#include "NSlib/Gfx/Render/BuiltinShaders.h"

#include <gtest/gtest.h>

#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

#include "NSlib/Core/Types.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <vector>

// WARP の描画装置で fade.vs.hlsl と screen_distortion.ps.hlsl をコンパイルし、
// 模様の絵を入れて書いた画素を読む

namespace
{
    using Microsoft::WRL::ComPtr;

    constexpr UINT k_Size = 32;

    struct Rgba
    {
        int r = 0;
        int g = 0;
        int b = 0;
    };

    struct RingPixels
    {
        float ring[4]{};
        float ringHalfWidth = 0.0f;
    };

    // 入れる絵の模様。押した先の色が線形に拾われても比べられるよう、x と y で滑らかに変える
    Rgba Pattern(int x, int y)
    {
        return Rgba{x * 8, y * 8, 128};
    }

    Rgba SampleLinear(float px, float py)
    {
        const float fx = px - 0.5f;
        const float fy = py - 0.5f;
        const float x0f = std::floor(fx);
        const float y0f = std::floor(fy);
        const float tx = fx - x0f;
        const float ty = fy - y0f;
        const int maxIndex = static_cast<int>(k_Size) - 1;
        const int x0 = std::clamp(static_cast<int>(x0f), 0, maxIndex);
        const int x1 = std::clamp(static_cast<int>(x0f) + 1, 0, maxIndex);
        const int y0 = std::clamp(static_cast<int>(y0f), 0, maxIndex);
        const int y1 = std::clamp(static_cast<int>(y0f) + 1, 0, maxIndex);
        const auto mix = [&](int Rgba::* channel) {
            const float top = (Pattern(x0, y0).*channel) * (1.0f - tx) + (Pattern(x1, y0).*channel) * tx;
            const float bottom = (Pattern(x0, y1).*channel) * (1.0f - tx) + (Pattern(x1, y1).*channel) * tx;
            return static_cast<int>(std::lround(top * (1.0f - ty) + bottom * ty));
        };
        return Rgba{mix(&Rgba::r), mix(&Rgba::g), mix(&Rgba::b)};
    }

    Rgba ExpectedPixel(const RingPixels& constants, int x, int y, bool& distorted)
    {
        distorted = false;
        float px = static_cast<float>(x) + 0.5f;
        float py = static_cast<float>(y) + 0.5f;
        if (constants.ring[3] > 0.0f && constants.ringHalfWidth > 0.0f)
        {
            const float dx = px - constants.ring[0];
            const float dy = py - constants.ring[1];
            const float distance = std::sqrt(dx * dx + dy * dy);
            const float slot = (distance - constants.ring[2]) / constants.ringHalfWidth;
            if (std::abs(slot) < 1.0f && distance > 1.0e-3f)
            {
                const float crest = 1.0f - slot * slot;
                px -= dx / distance * constants.ring[3] * crest * crest;
                py -= dy / distance * constants.ring[3] * crest * crest;
                distorted = true;
            }
        }
        if (distorted)
        {
            return SampleLinear(px, py);
        }
        return Pattern(x, y);
    }

    // 歪みのシェーダーで全画面を 1 回描き、書いた画素を返す。描画装置かコンパイルが無い時は空
    class DistortionRig
    {
    public:
        DistortionRig()
        {
            HRESULT hr = ::D3D11CreateDevice(nullptr,
                                             D3D_DRIVER_TYPE_WARP,
                                             nullptr,
                                             0,
                                             nullptr,
                                             0,
                                             D3D11_SDK_VERSION,
                                             m_device.GetAddressOf(),
                                             nullptr,
                                             m_context.GetAddressOf());
            if (FAILED(hr))
            {
                m_device.Reset();
                return;
            }
            ComPtr<ID3DBlob> vsBlob = Compile(L"Shaders/fade.vs.hlsl", "VSMain", "vs_5_0");
            ComPtr<ID3DBlob> psBlob = Compile(L"Shaders/screen_distortion.ps.hlsl", "PSMain", "ps_5_0");
            if (vsBlob == nullptr || psBlob == nullptr)
            {
                return;
            }
            m_layout = NS::Gfx::ReflectMaterialParams(std::span(
                static_cast<const std::byte*>(psBlob->GetBufferPointer()), psBlob->GetBufferSize()));
            (void)m_device->CreateVertexShader(
                vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, m_vs.GetAddressOf());
            (void)m_device->CreatePixelShader(
                psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, m_ps.GetAddressOf());
            D3D11_SAMPLER_DESC samplerDesc{};
            samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
            samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
            samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
            samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
            samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
            (void)m_device->CreateSamplerState(&samplerDesc, m_sampler.GetAddressOf());
            // 全画面三角形は裏向きなので面を捨てない。段のパイプラインと同じ
            D3D11_RASTERIZER_DESC rasterizerDesc{};
            rasterizerDesc.FillMode = D3D11_FILL_SOLID;
            rasterizerDesc.CullMode = D3D11_CULL_NONE;
            rasterizerDesc.DepthClipEnable = TRUE;
            (void)m_device->CreateRasterizerState(&rasterizerDesc, m_rasterizer.GetAddressOf());
        }

        [[nodiscard]] bool HasDevice() const { return m_device != nullptr; }
        [[nodiscard]] bool Valid() const
        {
            return m_vs != nullptr && m_ps != nullptr && m_sampler != nullptr && m_rasterizer != nullptr &&
                   m_layout.has_value();
        }
        [[nodiscard]] const std::string& CompileError() const { return m_compileError; }

        // bodyMask は行の順に 1 画素 1 バイト。空なら型を差さない
        std::vector<Rgba> Run(const RingPixels& constants, const std::vector<NS::uint8>& bodyMask = {})
        {
            std::vector<Rgba> out;
            std::vector<NS::uint8> pixels(k_Size * k_Size * 4);
            for (UINT y = 0; y < k_Size; ++y)
            {
                for (UINT x = 0; x < k_Size; ++x)
                {
                    const Rgba color = Pattern(static_cast<int>(x), static_cast<int>(y));
                    NS::uint8* pixel = &pixels[(y * k_Size + x) * 4];
                    pixel[0] = static_cast<NS::uint8>(color.r);
                    pixel[1] = static_cast<NS::uint8>(color.g);
                    pixel[2] = static_cast<NS::uint8>(color.b);
                    pixel[3] = 255;
                }
            }
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width = k_Size;
            desc.Height = k_Size;
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            const D3D11_SUBRESOURCE_DATA initial{pixels.data(), k_Size * 4, 0};
            ComPtr<ID3D11Texture2D> source;
            ComPtr<ID3D11ShaderResourceView> sourceView;
            if (FAILED(m_device->CreateTexture2D(&desc, &initial, source.GetAddressOf())) ||
                FAILED(m_device->CreateShaderResourceView(source.Get(), nullptr, sourceView.GetAddressOf())))
            {
                return out;
            }
            desc.BindFlags = D3D11_BIND_RENDER_TARGET;
            ComPtr<ID3D11Texture2D> target;
            ComPtr<ID3D11RenderTargetView> targetView;
            if (FAILED(m_device->CreateTexture2D(&desc, nullptr, target.GetAddressOf())) ||
                FAILED(m_device->CreateRenderTargetView(target.Get(), nullptr, targetView.GetAddressOf())))
            {
                return out;
            }
            D3D11_BUFFER_DESC cbDesc{};
            const NS::Gfx::ScreenPassCB pass{.screenSize = {k_Size, k_Size},
                                             .originPixel = {constants.ring[0], constants.ring[1]},
                                             .originValid = 1.0f};
            cbDesc.ByteWidth = sizeof(pass);
            cbDesc.Usage = D3D11_USAGE_DEFAULT;
            cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            const D3D11_SUBRESOURCE_DATA cbData{&pass, 0, 0};
            ComPtr<ID3D11Buffer> cb;
            if (FAILED(m_device->CreateBuffer(&cbDesc, &cbData, cb.GetAddressOf())))
            {
                return out;
            }
            const NS::MaterialParamValues fields{{"radius", {.numbers = {constants.ring[2] / k_Size}}},
                                                 {"push", {.numbers = {constants.ring[3] / k_Size}}},
                                                 {"halfWidth", {.numbers = {constants.ringHalfWidth / k_Size}}}};
            const auto packed = NS::PackMaterialParams(*m_layout, fields);
            cbDesc.ByteWidth = static_cast<UINT>(packed.size());
            const D3D11_SUBRESOURCE_DATA paramsData{packed.data(), 0, 0};
            ComPtr<ID3D11Buffer> params;
            if (FAILED(m_device->CreateBuffer(&cbDesc, &paramsData, params.GetAddressOf())))
            {
                return out;
            }

            ComPtr<ID3D11ShaderResourceView> maskView;
            if (!bodyMask.empty())
            {
                D3D11_TEXTURE2D_DESC maskDesc = desc;
                maskDesc.Format = DXGI_FORMAT_R8_UNORM;
                maskDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                const D3D11_SUBRESOURCE_DATA maskData{bodyMask.data(), k_Size, 0};
                ComPtr<ID3D11Texture2D> mask;
                if (FAILED(m_device->CreateTexture2D(&maskDesc, &maskData, mask.GetAddressOf())) ||
                    FAILED(m_device->CreateShaderResourceView(mask.Get(), nullptr, maskView.GetAddressOf())))
                {
                    return out;
                }
            }

            ID3D11RenderTargetView* targets[] = {targetView.Get()};
            ID3D11ShaderResourceView* views[] = {sourceView.Get(), maskView.Get()};
            ID3D11SamplerState* samplers[] = {m_sampler.Get()};
            ID3D11Buffer* cbs[] = {cb.Get()};
            ID3D11Buffer* material[] = {params.Get()};
            const D3D11_VIEWPORT viewport{
                0.0f, 0.0f, static_cast<float>(k_Size), static_cast<float>(k_Size), 0.0f, 1.0f};
            m_context->OMSetRenderTargets(1, targets, nullptr);
            m_context->RSSetViewports(1, &viewport);
            m_context->RSSetState(m_rasterizer.Get());
            m_context->IASetInputLayout(nullptr);
            m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            m_context->VSSetShader(m_vs.Get(), nullptr, 0);
            m_context->PSSetShader(m_ps.Get(), nullptr, 0);
            m_context->PSSetShaderResources(0, 2, views);
            m_context->PSSetSamplers(0, 1, samplers);
            m_context->PSSetConstantBuffers(0, 1, cbs);
            m_context->PSSetConstantBuffers(2, 1, material);
            m_context->Draw(3, 0);
            m_context->OMSetRenderTargets(0, nullptr, nullptr);

            desc.BindFlags = 0;
            desc.Usage = D3D11_USAGE_STAGING;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            ComPtr<ID3D11Texture2D> staging;
            if (FAILED(m_device->CreateTexture2D(&desc, nullptr, staging.GetAddressOf())))
            {
                return out;
            }
            m_context->CopyResource(staging.Get(), target.Get());
            D3D11_MAPPED_SUBRESOURCE mapped{};
            if (FAILED(m_context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
            {
                return out;
            }
            for (UINT y = 0; y < k_Size; ++y)
            {
                const NS::uint8* row = static_cast<const NS::uint8*>(mapped.pData) + y * mapped.RowPitch;
                for (UINT x = 0; x < k_Size; ++x)
                {
                    out.push_back(Rgba{row[x * 4], row[x * 4 + 1], row[x * 4 + 2]});
                }
            }
            m_context->Unmap(staging.Get(), 0);
            return out;
        }

    private:
        ComPtr<ID3DBlob> Compile(const wchar_t* path, const char* entry, const char* target)
        {
            ComPtr<ID3DBlob> blob;
            ComPtr<ID3DBlob> errors;
            const HRESULT hr = ::D3DCompileFromFile(path,
                                                    nullptr,
                                                    D3D_COMPILE_STANDARD_FILE_INCLUDE,
                                                    entry,
                                                    target,
                                                    0,
                                                    0,
                                                    blob.GetAddressOf(),
                                                    errors.GetAddressOf());
            if (FAILED(hr))
            {
                if (errors != nullptr)
                {
                    m_compileError.assign(static_cast<const char*>(errors->GetBufferPointer()),
                                          errors->GetBufferSize());
                }
                return nullptr;
            }
            return blob;
        }

        ComPtr<ID3D11Device> m_device;
        ComPtr<ID3D11DeviceContext> m_context;
        ComPtr<ID3D11VertexShader> m_vs;
        ComPtr<ID3D11PixelShader> m_ps;
        ComPtr<ID3D11SamplerState> m_sampler;
        ComPtr<ID3D11RasterizerState> m_rasterizer;
        std::optional<NS::Gfx::ShaderParamLayout> m_layout;
        std::string m_compileError;
    };

    // 絵の真ん中に置いた輪。半径 8、半分の幅 4。単位は画素
    RingPixels CenterRing(float push)
    {
        RingPixels constants{};
        constants.ring[0] = 16.0f;
        constants.ring[1] = 16.0f;
        constants.ring[2] = 8.0f;
        constants.ring[3] = push;
        constants.ringHalfWidth = 4.0f;
        return constants;
    }
} // namespace

// 定数はシェーダーの cbuffer と並びを揃える
TEST(ScreenDistortion, ConstantsMatchTheShaderLayout)
{
    EXPECT_EQ(sizeof(NS::Gfx::ScreenPassCB), 48u);
    EXPECT_EQ(offsetof(NS::Gfx::ScreenPassCB, originValid), 28u);
    EXPECT_EQ(offsetof(NS::Gfx::ScreenPassCB, scale), 44u);
}

// 型の上は押さないにすると、型が 1 の画素は入れた絵のまま。型が 0 の画素は輪の式どおり押す
TEST(ScreenDistortion, KeepsThePixelsOnTheBodyMask)
{
    DistortionRig rig;
    if (!rig.HasDevice())
    {
        GTEST_SKIP() << "WARP の描画装置を作れなかった";
    }
    ASSERT_TRUE(rig.Valid()) << rig.CompileError();

    std::vector<NS::uint8> mask(k_Size * k_Size, 0);
    for (UINT y = 0; y < k_Size; ++y)
    {
        for (UINT x = 0; x < k_Size / 2; ++x)
        {
            mask[y * k_Size + x] = 255;
        }
    }
    const RingPixels constants = CenterRing(3.0f);
    const std::vector<Rgba> written = rig.Run(constants, mask);
    ASSERT_EQ(written.size(), static_cast<std::size_t>(k_Size * k_Size));
    int keptOnRing = 0;
    int pushedOnRing = 0;
    for (int y = 0; y < static_cast<int>(k_Size); ++y)
    {
        for (int x = 0; x < static_cast<int>(k_Size); ++x)
        {
            SCOPED_TRACE(testing::Message() << "x=" << x << " y=" << y);
            bool distorted = false;
            const Rgba pushed = ExpectedPixel(constants, x, y, distorted);
            const Rgba original = Pattern(x, y);
            const Rgba& actual = written[static_cast<std::size_t>(y) * k_Size + static_cast<std::size_t>(x)];
            if (mask[static_cast<std::size_t>(y) * k_Size + static_cast<std::size_t>(x)] != 0)
            {
                EXPECT_EQ(actual.r, original.r);
                EXPECT_EQ(actual.g, original.g);
                EXPECT_EQ(actual.b, original.b);
                if (distorted && (pushed.r != original.r || pushed.g != original.g))
                {
                    ++keptOnRing;
                }
            }
            else if (distorted)
            {
                EXPECT_LE(std::abs(actual.r - pushed.r), 2);
                EXPECT_LE(std::abs(actual.g - pushed.g), 2);
                EXPECT_LE(std::abs(actual.b - pushed.b), 2);
                ++pushedOnRing;
            }
        }
    }
    // 型の上にも、型の外にも、押せば色が動く輪の画素がある
    EXPECT_GT(keptOnRing, 20);
    EXPECT_GT(pushedOnRing, 50);
}

// 輪の上の画素は、輪の外へ押し出した所の色を線形に拾う。輪の外の画素は入れた絵のまま
TEST(ScreenDistortion, PushesThePixelsOnTheRingOutward)
{
    DistortionRig rig;
    if (!rig.HasDevice())
    {
        GTEST_SKIP() << "WARP の描画装置を作れなかった";
    }
    ASSERT_TRUE(rig.Valid()) << rig.CompileError();

    const RingPixels constants = CenterRing(3.0f);
    const std::vector<Rgba> written = rig.Run(constants);
    ASSERT_EQ(written.size(), static_cast<std::size_t>(k_Size * k_Size));
    int distortedCount = 0;
    int movedCount = 0;
    for (int y = 0; y < static_cast<int>(k_Size); ++y)
    {
        for (int x = 0; x < static_cast<int>(k_Size); ++x)
        {
            SCOPED_TRACE(testing::Message() << "x=" << x << " y=" << y);
            bool distorted = false;
            const Rgba expected = ExpectedPixel(constants, x, y, distorted);
            const Rgba& actual = written[static_cast<std::size_t>(y) * k_Size + static_cast<std::size_t>(x)];
            if (distorted)
            {
                // 線形に拾う所は描画装置の丸めの誤差を許す
                EXPECT_LE(std::abs(actual.r - expected.r), 2);
                EXPECT_LE(std::abs(actual.g - expected.g), 2);
                EXPECT_LE(std::abs(actual.b - expected.b), 2);
                ++distortedCount;
                const Rgba original = Pattern(x, y);
                if (actual.r != original.r || actual.g != original.g)
                {
                    ++movedCount;
                }
            }
            else
            {
                EXPECT_EQ(actual.r, expected.r);
                EXPECT_EQ(actual.g, expected.g);
                EXPECT_EQ(actual.b, expected.b);
            }
        }
    }
    // 輪が絵の上にあり、色が実際に動いた画素がある
    EXPECT_GT(distortedCount, 100);
    EXPECT_GT(movedCount, 50);
}

TEST(ScreenPass, AppliesFlashAndSkipsInvalidMaterialDataAndFallback)
{
    using namespace NS::Gfx;
    NS::OS::Window window(NS::OS::WindowDesc{.size = {32, 32}, .visible = false});
    D3DDevice device(D3DDeviceDesc{}, window);
    if (!device.IsValid())
    {
        GTEST_SKIP() << "描画装置を作れなかった";
    }
    const auto vertex = D3DShader::Create("Shaders/fade.vs.hlsl");
    const auto flash = D3DShader::Create("Shaders/screen_flash.ps.hlsl");
    const auto fallback = D3DShader::Create("Shaders/missing_screen_test.ps.hlsl");
    ScreenPasses passes(BuiltinShaders{.fullscreenVs = vertex.get()});
    ASSERT_TRUE(passes.IsValid());
    ASSERT_FALSE(flash->IsUsingFallback());
    ASSERT_TRUE(fallback->IsUsingFallback());
    const auto target = D3DTexture::Create(D3DTextureDesc{.width = 32, .height = 32,
                                                          .bindFlags = D3D11_BIND_RENDER_TARGET});
    ASSERT_TRUE(target->IsValid());
    auto& cmd = device.Commands();
    const SavedTargets saved = cmd.SaveTargets();
    cmd.SetRenderTarget(target->Rtv(), nullptr);
    cmd.ClearRenderTarget(target->Rtv(), 0.0f, 0.0f, 0.0f, 1.0f);

    const NS::MaterialParamValues values{{"color", {.numbers = {1.0, 0.0, 0.0, 1.0}}},
                                         {"alpha", {.numbers = {0.5}}}};
    const auto packed = NS::PackMaterialParams(flash->MaterialParams(), values);
    const ScreenPassCB constants{.totalFrames = 4.0f, .scale = 0.5f};
    EXPECT_TRUE(passes.ApplyPass(device, flash.get(), constants, packed));
    EXPECT_FALSE(passes.ApplyPass(device, flash.get(), constants, {}));
    EXPECT_FALSE(passes.ApplyPass(device, fallback.get(), constants, {}));
    cmd.RestoreTargets(saved);

    D3D11_TEXTURE2D_DESC desc{};
    target->Native()->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
    ASSERT_TRUE(SUCCEEDED(device.Native()->CreateTexture2D(&desc, nullptr, staging.GetAddressOf())));
    device.NativeContext()->CopyResource(staging.Get(), target->Native());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    ASSERT_TRUE(SUCCEEDED(device.NativeContext()->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)));
    const auto* pixel = static_cast<const NS::uint8*>(mapped.pData);
    EXPECT_NEAR(pixel[0], 64, 1);
    EXPECT_EQ(pixel[1], 0);
    EXPECT_EQ(pixel[2], 0);
    device.NativeContext()->Unmap(staging.Get(), 0);
}

TEST(ScreenPass, AppliesAMaskOnlyToTheRequestedPass)
{
    using namespace NS::Gfx;
    NS::OS::Window window(NS::OS::WindowDesc{.size = {32, 32}, .visible = false});
    D3DDevice device(D3DDeviceDesc{}, window);
    if (!device.IsValid())
    {
        GTEST_SKIP() << "描画装置を作れなかった";
    }
    const auto vertex = D3DShader::Create("Shaders/fade.vs.hlsl");
    const auto shader = D3DShader::Create("Shaders/screen_distortion.ps.hlsl");
    ASSERT_FALSE(shader->IsUsingFallback());
    ScreenPasses passes(BuiltinShaders{.fullscreenVs = vertex.get()});
    const auto target = D3DTexture::Create(D3DTextureDesc{.width = k_Size, .height = k_Size,
                                                          .bindFlags = D3D11_BIND_RENDER_TARGET});
    const auto mask = D3DTexture::Create(D3DTextureDesc{.width = k_Size, .height = k_Size,
                                                        .format = DXGI_FORMAT_R8_UNORM});
    ASSERT_TRUE(target->IsValid());
    ASSERT_TRUE(mask->IsValid());
    std::vector<NS::uint8> colors(k_Size * k_Size * 4, 255);
    for (UINT y = 0; y < k_Size; ++y)
    {
        for (UINT x = 0; x < k_Size; ++x)
        {
            colors[(y * k_Size + x) * 4] = static_cast<NS::uint8>(x * 8);
        }
    }
    const std::vector<NS::uint8> maskPixels(k_Size * k_Size, 255);
    auto& cmd = device.Commands();
    cmd.UpdateSubresource(*target, colors.data(), k_Size * 4);
    cmd.UpdateSubresource(*mask, maskPixels.data(), k_Size);

    D3D11_TEXTURE2D_DESC desc{};
    target->Native()->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
    ASSERT_TRUE(SUCCEEDED(device.Native()->CreateTexture2D(&desc, nullptr, staging.GetAddressOf())));
    const auto readRed = [&]() -> int {
        device.NativeContext()->CopyResource(staging.Get(), target->Native());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(device.NativeContext()->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
        {
            return -1;
        }
        const auto* bytes = static_cast<const NS::uint8*>(mapped.pData);
        const int red = bytes[15 * mapped.RowPitch + 23 * 4];
        device.NativeContext()->Unmap(staging.Get(), 0);
        return red;
    };
    const NS::MaterialParamValues values{{"radius", {.numbers = {8.0 / k_Size}}},
                                         {"push", {.numbers = {3.0 / k_Size}}},
                                         {"halfWidth", {.numbers = {4.0 / k_Size}}}};
    const auto packed = NS::PackMaterialParams(shader->MaterialParams(), values);
    const SavedTargets saved = cmd.SaveTargets();
    cmd.SetRenderTarget(target->Rtv(), nullptr);
    const ScreenPassCB constants{.originPixel = {16.0f, 16.0f}, .originValid = 1.0f};
    EXPECT_TRUE(passes.ApplyPass(device, shader.get(), constants, packed, mask.get()));
    EXPECT_EQ(readRed(), 184);
    EXPECT_TRUE(passes.ApplyPass(device, shader.get(), constants, packed));
    EXPECT_NEAR(readRed(), 161, 2);
    cmd.RestoreTargets(saved);
}

TEST(ScreenDistortion, ZeroPushLeavesThePictureUnchanged)
{
    DistortionRig rig;
    if (!rig.HasDevice())
    {
        GTEST_SKIP() << "WARP の描画装置を作れなかった";
    }
    ASSERT_TRUE(rig.Valid()) << rig.CompileError();

    const std::vector<Rgba> written = rig.Run(CenterRing(0.0f));
    ASSERT_EQ(written.size(), static_cast<std::size_t>(k_Size * k_Size));
    for (int y = 0; y < static_cast<int>(k_Size); ++y)
    {
        for (int x = 0; x < static_cast<int>(k_Size); ++x)
        {
            SCOPED_TRACE(testing::Message() << "x=" << x << " y=" << y);
            const Rgba original = Pattern(x, y);
            const Rgba& actual = written[static_cast<std::size_t>(y) * k_Size + static_cast<std::size_t>(x)];
            EXPECT_EQ(actual.r, original.r);
            EXPECT_EQ(actual.g, original.g);
            EXPECT_EQ(actual.b, original.b);
        }
    }
}
