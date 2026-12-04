#include "Game/HitReaction/BodyShake.h"
#include "Game/HitReaction/ReboundActionItems.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Gfx/D3DShader.h"
#include "NSlib/Gfx/Render/DrawConstants.h"

#include <gtest/gtest.h>

#include <d3d11.h>
#include <d3d11shader.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

// 衝撃の震えは、Game のシェーダーフックが頂点のシェーダーの描く形をずらす

namespace
{
    using Microsoft::WRL::ComPtr;

    constexpr float k_Pi = 3.14159265358979f;

    struct TestVertex
    {
        NS::Vector3 pos;
        float u = 0.0f;
        float v = 0.0f;
        NS::Vector3 normal{0.0f, 1.0f, 0.0f};
    };

    NS::Vector3 ExpectedOffset(const BodyTremor& tremor, const NS::Vector3& origin, const NS::Vector3& pos)
    {
        if (!(tremor.amplitude > 0.0f) || !(tremor.ringFrames > 0.0f))
        {
            return NS::Vector3{0.0f, 0.0f, 0.0f};
        }
        const float t = tremor.elapsedFrames - (pos - origin - tremor.contactOffset).Length() * tremor.framesPerMeter;
        if (t < 0.0f || t >= tremor.ringFrames)
        {
            return NS::Vector3{0.0f, 0.0f, 0.0f};
        }
        const float envelope = 1.0f - t / tremor.ringFrames;
        return (tremor.right * std::cos(k_Pi * t) + tremor.up * std::sin(k_Pi * t * 0.5f)) * tremor.amplitude *
               envelope;
    }

    class TremorShaderRig
    {
    public:
        explicit TremorShaderRig(const std::vector<std::string>& includeDirectories)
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
                return;
            }
            m_blob = NS::Gfx::CompileShaderFile("Shaders/standard.vs.hlsl", "VSMain", "vs_5_0", includeDirectories);
            if (m_blob == nullptr)
            {
                m_compileError = "standard.vs.hlsl をコンパイルできなかった。中身はログの ERROR にある";
                return;
            }
            (void)m_device->CreateVertexShader(
                m_blob->GetBufferPointer(), m_blob->GetBufferSize(), nullptr, m_vs.GetAddressOf());
            const D3D11_SO_DECLARATION_ENTRY entry{0, "SV_POSITION", 0, 0, 4, 0};
            const UINT stride = sizeof(float) * 4;
            (void)m_device->CreateGeometryShaderWithStreamOutput(m_blob->GetBufferPointer(),
                                                                 m_blob->GetBufferSize(),
                                                                 &entry,
                                                                 1,
                                                                 &stride,
                                                                 1,
                                                                 D3D11_SO_NO_RASTERIZED_STREAM,
                                                                 nullptr,
                                                                 m_gs.GetAddressOf());
            const D3D11_INPUT_ELEMENT_DESC layout[] = {
                {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
                {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
                {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0},
            };
            (void)m_device->CreateInputLayout(
                layout, 3, m_blob->GetBufferPointer(), m_blob->GetBufferSize(), m_layout.GetAddressOf());
        }

        [[nodiscard]] bool Valid() const { return m_vs != nullptr && m_gs != nullptr && m_layout != nullptr; }
        [[nodiscard]] bool HasDevice() const { return m_device != nullptr; }
        [[nodiscard]] const std::string& CompileError() const { return m_compileError; }

        std::vector<NS::Vector3> Run(const BodyTremor& tremor,
                                     const NS::Vector3& origin,
                                     const std::vector<NS::Vector3>& points)
        {
            std::vector<NS::Vector3> out;
            NS::Gfx::ObjectConstants constants{};
            constants.world = NS::Matrix::CreateTranslation(origin).ToFloat4x4();
            const BodyTremorCB tremorCb = tremor.ToConstantBuffer();
            NS::Gfx::ViewConstants view{};
            view.viewProj = NS::Matrix::Identity.ToFloat4x4();

            D3D11_BUFFER_DESC cbDesc{};
            cbDesc.ByteWidth = sizeof(constants);
            cbDesc.Usage = D3D11_USAGE_DEFAULT;
            cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            const D3D11_SUBRESOURCE_DATA cbData{&constants, 0, 0};
            ComPtr<ID3D11Buffer> cb;
            if (FAILED(m_device->CreateBuffer(&cbDesc, &cbData, cb.GetAddressOf())))
            {
                return out;
            }
            D3D11_BUFFER_DESC viewDesc = cbDesc;
            viewDesc.ByteWidth = sizeof(view);
            const D3D11_SUBRESOURCE_DATA viewData{&view, 0, 0};
            ComPtr<ID3D11Buffer> viewCb;
            if (FAILED(m_device->CreateBuffer(&viewDesc, &viewData, viewCb.GetAddressOf())))
            {
                return out;
            }
            D3D11_BUFFER_DESC tremorDesc = cbDesc;
            tremorDesc.ByteWidth = sizeof(tremorCb);
            const D3D11_SUBRESOURCE_DATA tremorData{&tremorCb, 0, 0};
            ComPtr<ID3D11Buffer> tremorGpuCb;
            if (FAILED(m_device->CreateBuffer(&tremorDesc, &tremorData, tremorGpuCb.GetAddressOf())))
            {
                return out;
            }

            std::vector<TestVertex> vertices;
            for (const NS::Vector3& point : points)
            {
                TestVertex vertex;
                vertex.pos = point;
                vertices.push_back(vertex);
            }
            D3D11_BUFFER_DESC vbDesc{};
            vbDesc.ByteWidth = static_cast<UINT>(sizeof(TestVertex) * vertices.size());
            vbDesc.Usage = D3D11_USAGE_DEFAULT;
            vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
            const D3D11_SUBRESOURCE_DATA vbData{vertices.data(), 0, 0};
            ComPtr<ID3D11Buffer> vb;
            if (FAILED(m_device->CreateBuffer(&vbDesc, &vbData, vb.GetAddressOf())))
            {
                return out;
            }

            D3D11_BUFFER_DESC soDesc{};
            soDesc.ByteWidth = static_cast<UINT>(sizeof(float) * 4 * points.size());
            soDesc.Usage = D3D11_USAGE_DEFAULT;
            soDesc.BindFlags = D3D11_BIND_STREAM_OUTPUT;
            ComPtr<ID3D11Buffer> so;
            if (FAILED(m_device->CreateBuffer(&soDesc, nullptr, so.GetAddressOf())))
            {
                return out;
            }
            D3D11_BUFFER_DESC stagingDesc = soDesc;
            stagingDesc.Usage = D3D11_USAGE_STAGING;
            stagingDesc.BindFlags = 0;
            stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            ComPtr<ID3D11Buffer> staging;
            if (FAILED(m_device->CreateBuffer(&stagingDesc, nullptr, staging.GetAddressOf())))
            {
                return out;
            }

            const UINT stride = sizeof(TestVertex);
            const UINT offset = 0;
            ID3D11Buffer* vbs[] = {vb.Get()};
            ID3D11Buffer* sos[] = {so.Get()};
            ID3D11Buffer* cbs[] = {cb.Get()};
            ID3D11Buffer* viewCbs[] = {viewCb.Get()};
            ID3D11Buffer* tremorCbs[] = {tremorGpuCb.Get()};
            m_context->IASetInputLayout(m_layout.Get());
            m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_POINTLIST);
            m_context->IASetVertexBuffers(0, 1, vbs, &stride, &offset);
            m_context->VSSetShader(m_vs.Get(), nullptr, 0);
            m_context->VSSetConstantBuffers(NS::Gfx::k_DrawConstantsSlot, 1, cbs);
            m_context->VSSetConstantBuffers(NS::Gfx::k_ViewConstantsSlot, 1, viewCbs);
            m_context->VSSetConstantBuffers(k_TremorConstantSlot, 1, tremorCbs);
            m_context->GSSetShader(m_gs.Get(), nullptr, 0);
            m_context->PSSetShader(nullptr, nullptr, 0);
            m_context->SOSetTargets(1, sos, &offset);
            m_context->Draw(static_cast<UINT>(points.size()), 0);
            ID3D11Buffer* none[] = {nullptr};
            m_context->SOSetTargets(1, none, &offset);
            m_context->CopyResource(staging.Get(), so.Get());

            D3D11_MAPPED_SUBRESOURCE mapped{};
            if (FAILED(m_context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
            {
                return out;
            }
            const float* values = static_cast<const float*>(mapped.pData);
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                out.push_back(NS::Vector3{values[i * 4 + 0], values[i * 4 + 1], values[i * 4 + 2]});
            }
            m_context->Unmap(staging.Get(), 0);
            return out;
        }

    private:
        ComPtr<ID3D11Device> m_device;
        ComPtr<ID3D11DeviceContext> m_context;
        ComPtr<ID3DBlob> m_blob;
        ComPtr<ID3D11VertexShader> m_vs;
        ComPtr<ID3D11GeometryShader> m_gs;
        ComPtr<ID3D11InputLayout> m_layout;
        std::string m_compileError;
    };

    BodyTremor BallTremor(float elapsedFrames)
    {
        BodyTremor tremor;
        tremor.contactOffset = NS::Vector3{-0.5f, 0.0f, 0.0f};
        tremor.amplitude = 0.01f;
        tremor.right = NS::Vector3{0.0f, 0.0f, -1.0f};
        tremor.up = NS::Vector3{0.0f, 1.0f, 0.0f};
        tremor.elapsedFrames = elapsedFrames;
        tremor.framesPerMeter = 6.0f;
        tremor.ringFrames = 8.0f;
        return tremor;
    }

    // Game のシェーダーフックを先に探すフォルダ
    const std::vector<std::string> k_GameShaders{"Shaders/Game"};

    std::vector<NS::Vector3> BallPoints()
    {
        std::vector<NS::Vector3> points;
        for (int i = 0; i < 24; ++i)
        {
            const float a = static_cast<float>(i) * k_Pi / 12.0f;
            points.push_back(NS::Vector3{0.5f * std::cos(a), 0.5f * std::sin(a) * 0.6f, 0.5f * std::sin(a) * 0.8f});
        }
        return points;
    }
}

// 共通定数 (ObjectConstants / ViewConstants) はエンジン固有データのみを持ち、ゲーム固有 CB は b4 / b5 へ分離する
TEST(TremorShader, ConstantsSitAfterTheColorInTheObjectConstants)
{
    EXPECT_EQ(offsetof(NS::Gfx::ObjectConstants, opacity), 76u);
    EXPECT_EQ(sizeof(NS::Gfx::ObjectConstants), 80u);
    EXPECT_EQ(sizeof(NS::Gfx::ViewConstants), 144u);
    EXPECT_EQ(sizeof(BodyTremorCB), 64u);
    EXPECT_EQ(sizeof(GroundWaveCB), 16u);
    const NS::Gfx::ObjectConstants constants{};
    EXPECT_FLOAT_EQ(constants.opacity, 1.0f);
    const BodyTremorCB tremor{};
    EXPECT_FLOAT_EQ(tremor.amplitude, 0.0f);
}

TEST(TremorShader, VertexShaderDelaysTheTremorByTheDistanceFromTheContact)
{
    TremorShaderRig rig(k_GameShaders);
    if (!rig.HasDevice())
    {
        GTEST_SKIP() << "WARP の描画装置を作れなかった";
    }
    ASSERT_TRUE(rig.Valid()) << rig.CompileError();

    // 玉は世界の原点から離して置き、衝突点が world 行列の位置に付いていくのも見る
    const NS::Vector3 origin{2.0f, 1.0f, -3.0f};
    const NS::Vector3 contact{-0.5f, 0.0f, 0.0f};
    const NS::Vector3 farSide{0.5f, 0.0f, 0.0f};
    std::vector<NS::Vector3> points = BallPoints();
    points.push_back(contact);
    points.push_back(farSide);
    for (int frame = 0; frame <= 16; ++frame)
    {
        SCOPED_TRACE(frame);
        const BodyTremor tremor = BallTremor(static_cast<float>(frame));
        const std::vector<NS::Vector3> moved = rig.Run(tremor, origin, points);
        ASSERT_EQ(moved.size(), points.size());
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            const NS::Vector3 world = origin + points[i];
            const NS::Vector3 expected = world + ExpectedOffset(tremor, origin, world);
            EXPECT_NEAR(moved[i].x, expected.x, 1.0e-5f);
            EXPECT_NEAR(moved[i].y, expected.y, 1.0e-5f);
            EXPECT_NEAR(moved[i].z, expected.z, 1.0e-5f);
            const NS::Vector3 offset = moved[i] - world;
            EXPECT_LE(std::abs(offset.Dot(tremor.right)), tremor.amplitude + 1.0e-6f);
            EXPECT_LE(std::abs(offset.Dot(tremor.up)), tremor.amplitude + 1.0e-6f);
            EXPECT_NEAR(offset.x, 0.0f, 1.0e-6f);
        }
        const NS::Vector3 atContact = moved[points.size() - 2] - origin - contact;
        const NS::Vector3 atFar = moved[points.size() - 1] - origin - farSide;
        if (frame == 0)
        {
            // 衝突点は始まりのフレームから画面の横へ振れ幅いっぱいに動き、一番遠い所はまだ動かない
            EXPECT_NEAR(atContact.Dot(tremor.right), tremor.amplitude, 1.0e-6f);
            EXPECT_FLOAT_EQ(atFar.Length(), 0.0f);
        }
        if (frame == 6)
        {
            EXPECT_NEAR(atFar.Dot(tremor.right), tremor.amplitude, 1.0e-6f);
        }
        if (frame >= 14)
        {
            EXPECT_FLOAT_EQ(atContact.Length(), 0.0f);
            EXPECT_FLOAT_EQ(atFar.Length(), 0.0f);
        }
    }

    BodyTremor still = BallTremor(2.0f);
    still.amplitude = 0.0f;
    const std::vector<NS::Vector3> unmoved = rig.Run(still, origin, points);
    ASSERT_EQ(unmoved.size(), points.size());
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        EXPECT_FLOAT_EQ(unmoved[i].x, origin.x + points[i].x);
        EXPECT_FLOAT_EQ(unmoved[i].y, origin.y + points[i].y);
        EXPECT_FLOAT_EQ(unmoved[i].z, origin.z + points[i].z);
    }
}

// Game のフォルダを渡さなければ NSlib の何もしない口のファイルを読み、値を書いても形は動かない
TEST(TremorShader, WithoutTheGameHooksTheValuesMoveNothing)
{
    TremorShaderRig rig({});
    if (!rig.HasDevice())
    {
        GTEST_SKIP() << "WARP の描画装置を作れなかった";
    }
    ASSERT_TRUE(rig.Valid()) << rig.CompileError();
    const NS::Vector3 origin{2.0f, 1.0f, -3.0f};
    const std::vector<NS::Vector3> points = BallPoints();
    const std::vector<NS::Vector3> moved = rig.Run(BallTremor(0.0f), origin, points);
    ASSERT_EQ(moved.size(), points.size());
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        EXPECT_FLOAT_EQ(moved[i].x, origin.x + points[i].x);
        EXPECT_FLOAT_EQ(moved[i].y, origin.y + points[i].y);
        EXPECT_FLOAT_EQ(moved[i].z, origin.z + points[i].z);
    }
}

// 光を受ける面のピクセルシェーダーと頂点シェーダーは、Game 側フックで TremorCB(b4) / GroundWaveCB(b5) に一致する
TEST(SurfaceHooksShader, LitPixelShaderCompilesWithBothSurfaceHooks)
{
    EXPECT_NE(NS::Gfx::CompileShaderFile("Shaders/lit.ps.hlsl", "PSMain", "ps_5_0", {}), nullptr);
    ComPtr<ID3DBlob> psBlob = NS::Gfx::CompileShaderFile("Shaders/lit.ps.hlsl", "PSMain", "ps_5_0", k_GameShaders);
    ASSERT_NE(psBlob, nullptr);
    ComPtr<ID3D11ShaderReflection> psRefl;
    ASSERT_TRUE(SUCCEEDED(::D3DReflect(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), IID_PPV_ARGS(psRefl.GetAddressOf()))));
    D3D11_SHADER_INPUT_BIND_DESC gwBind{};
    ASSERT_TRUE(SUCCEEDED(psRefl->GetResourceBindingDescByName("GroundWaveCB", &gwBind)));
    EXPECT_EQ(gwBind.BindPoint, k_GroundWaveConstantSlot);
    D3D11_SHADER_BUFFER_DESC gwDesc{};
    ASSERT_TRUE(SUCCEEDED(psRefl->GetConstantBufferByName("GroundWaveCB")->GetDesc(&gwDesc)));
    EXPECT_EQ(gwDesc.Size, sizeof(GroundWaveCB));

    ComPtr<ID3DBlob> vsBlob = NS::Gfx::CompileShaderFile("Shaders/standard.vs.hlsl", "VSMain", "vs_5_0", k_GameShaders);
    ASSERT_NE(vsBlob, nullptr);
    ComPtr<ID3D11ShaderReflection> vsRefl;
    ASSERT_TRUE(SUCCEEDED(::D3DReflect(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), IID_PPV_ARGS(vsRefl.GetAddressOf()))));
    D3D11_SHADER_INPUT_BIND_DESC trBind{};
    ASSERT_TRUE(SUCCEEDED(vsRefl->GetResourceBindingDescByName("TremorCB", &trBind)));
    EXPECT_EQ(trBind.BindPoint, k_TremorConstantSlot);
    D3D11_SHADER_BUFFER_DESC trDesc{};
    ASSERT_TRUE(SUCCEEDED(vsRefl->GetConstantBufferByName("TremorCB")->GetDesc(&trDesc)));
    EXPECT_EQ(trDesc.Size, sizeof(BodyTremorCB));
}
