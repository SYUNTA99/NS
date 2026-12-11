#include "NSlib/D3D11/D3DShader.h"
#include "NSlib/D3D11/D3DSkeletalMesh.h"
#include "NSlib/CoreRender/Outline.h"
#include "NSlib/CoreRender/Bloom.h"
#include "NSlib/CoreRender/DrawItem.h"
#include "NSlib/CoreRender/DrawConstants.h"
#include "NSlib/CoreRender/ScreenOverlay.h"
#include "NSlib/CoreRender/ScreenPasses.h"
#include "NSlib/CoreRender/Skybox.h"

#include <gtest/gtest.h>

#include <d3d11.h>
#include <d3d11shader.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

#include <string>


namespace
{
    using Microsoft::WRL::ComPtr;

    struct ReflectedShader
    {
        ComPtr<ID3D11ShaderReflection> reflection;
        std::string error;
    };

    ReflectedShader Reflect(const wchar_t* path, const char* entry, const char* target)
    {
        ReflectedShader out;
        ComPtr<ID3DBlob> blob;
        ComPtr<ID3DBlob> errors;
        HRESULT hr = ::D3DCompileFromFile(path,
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
                out.error.assign(static_cast<const char*>(errors->GetBufferPointer()), errors->GetBufferSize());
            }
            else
            {
                out.error = "コンパイルに失敗した";
            }
            return out;
        }
        hr = ::D3DReflect(blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(out.reflection.GetAddressOf()));
        if (FAILED(hr))
        {
            out.reflection.Reset();
            out.error = "バイトコードを反射で読めない";
        }
        return out;
    }

    // 名前の cbuffer が、場所 slot にあって大きさが size か
    ::testing::AssertionResult HasConstantBuffer(ID3D11ShaderReflection& reflection,
                                                 const char* name,
                                                 NS::uint slot,
                                                 std::size_t size)
    {
        D3D11_SHADER_INPUT_BIND_DESC bind{};
        if (FAILED(reflection.GetResourceBindingDescByName(name, &bind)))
        {
            return ::testing::AssertionFailure() << name << " がシェーダーの資源に無い";
        }
        if (bind.Type != D3D_SIT_CBUFFER)
        {
            return ::testing::AssertionFailure() << name << " が cbuffer でない";
        }
        D3D11_SHADER_BUFFER_DESC buffer{};
        if (FAILED(reflection.GetConstantBufferByName(name)->GetDesc(&buffer)))
        {
            return ::testing::AssertionFailure() << name << " の記述を読めない";
        }
        if (bind.BindPoint != slot || buffer.Size != size)
        {
            return ::testing::AssertionFailure() << name << " は b" << bind.BindPoint << " で " << buffer.Size
                                                 << " バイト。C++ は b" << slot << " で " << size << " バイト";
        }
        return ::testing::AssertionSuccess();
    }

    // ビューごとの定数 ViewCB と物ごとの定数 ObjectCB が、どちらも C++ の場所と大きさにあるか
    ::testing::AssertionResult HasDrawConstants(ID3D11ShaderReflection& reflection)
    {
        const ::testing::AssertionResult view =
            HasConstantBuffer(reflection, "ViewCB", NS::VIEW_CONSTANTS_SLOT, sizeof(NS::ViewConstants));
        if (!view)
        {
            return view;
        }
        return HasConstantBuffer(reflection, "ObjectCB", NS::DRAW_CONSTANTS_SLOT, sizeof(NS::ObjectConstants));
    }

    // 材質の値の cbuffer は持たないシェーダーもある
    ::testing::AssertionResult MaterialParamsAtItsSlot(ID3D11ShaderReflection& reflection)
    {
        D3D11_SHADER_INPUT_BIND_DESC bind{};
        if (FAILED(reflection.GetResourceBindingDescByName("MaterialParams", &bind)))
        {
            return ::testing::AssertionSuccess();
        }
        if (bind.BindPoint != NS::MATERIAL_PARAMS_SLOT)
        {
            return ::testing::AssertionFailure() << "MaterialParams は b" << bind.BindPoint << "。C++ は b"
                                                 << NS::MATERIAL_PARAMS_SLOT;
        }
        return ::testing::AssertionSuccess();
    }
}

TEST(ShaderConstants, StandardVertexShaderMatchesTheDrawConstants)
{
    const ReflectedShader shader = Reflect(L"Shaders/standard.vs.hlsl", "VSMain", "vs_5_0");
    ASSERT_NE(shader.reflection, nullptr) << shader.error;
    EXPECT_TRUE(HasDrawConstants(*shader.reflection.Get()));
    EXPECT_TRUE(MaterialParamsAtItsSlot(*shader.reflection.Get()));
}

TEST(ShaderConstants, WaterShadersMatchTheDrawConstantsAndExposeTheViewAndTime)
{
    const ReflectedShader vertex = Reflect(L"Shaders/water.vs.hlsl", "VSMain", "vs_5_0");
    const ReflectedShader pixel = Reflect(L"Shaders/water.ps.hlsl", "PSMain", "ps_5_0");
    ASSERT_NE(pixel.reflection, nullptr) << pixel.error;
    D3D11_SHADER_INPUT_BIND_DESC depthBind{};
    D3D11_SHADER_INPUT_BIND_DESC skyBind{};
    D3D11_SHADER_INPUT_BIND_DESC samplerBind{};
    ASSERT_TRUE(SUCCEEDED(pixel.reflection->GetResourceBindingDescByName("g_sceneDepth", &depthBind)));
    ASSERT_TRUE(SUCCEEDED(pixel.reflection->GetResourceBindingDescByName("g_skyCube", &skyBind)));
    ASSERT_TRUE(SUCCEEDED(pixel.reflection->GetResourceBindingDescByName("g_skySampler", &samplerBind)));
    EXPECT_EQ(depthBind.BindPoint, NS::SCENE_DEPTH_SLOT);
    EXPECT_EQ(skyBind.BindPoint, NS::SKY_CUBE_SLOT);
    EXPECT_EQ(samplerBind.BindPoint, NS::SKY_SAMPLER_SLOT);
    ASSERT_NE(vertex.reflection, nullptr) << vertex.error;
    ASSERT_NE(pixel.reflection, nullptr) << pixel.error;
    EXPECT_TRUE(HasDrawConstants(*vertex.reflection.Get()));
    // 水の色は物ごとの値を読まないので、ピクセルシェーダーにはビューごとの定数だけがある
    EXPECT_TRUE(HasConstantBuffer(*pixel.reflection.Get(), "ViewCB", NS::VIEW_CONSTANTS_SLOT, sizeof(NS::ViewConstants)));
    EXPECT_TRUE(MaterialParamsAtItsSlot(*vertex.reflection.Get()));
    EXPECT_TRUE(MaterialParamsAtItsSlot(*pixel.reflection.Get()));
    ID3D11ShaderReflectionConstantBuffer* constants = pixel.reflection->GetConstantBufferByName("ViewCB");
    D3D11_SHADER_VARIABLE_DESC camera{};
    D3D11_SHADER_VARIABLE_DESC time{};
    ASSERT_TRUE(SUCCEEDED(constants->GetVariableByName("g_cameraPosition")->GetDesc(&camera)));
    ASSERT_TRUE(SUCCEEDED(constants->GetVariableByName("g_sceneTimeSeconds")->GetDesc(&time)));
    EXPECT_EQ(camera.StartOffset, offsetof(NS::ViewConstants, cameraPosition));
    EXPECT_EQ(time.StartOffset, offsetof(NS::ViewConstants, sceneTimeSeconds));
}

// 物を描くピクセルシェーダーも、ビューごとと物ごとの 2 つの定数を C++ と同じ場所と大きさで読む
TEST(ShaderConstants, SurfacePixelShadersMatchTheViewAndObjectConstants)
{
    for (const wchar_t* path : {L"Shaders/lit.ps.hlsl", L"Shaders/unlit.ps.hlsl", L"Shaders/soft_circle.ps.hlsl"})
    {
        const ReflectedShader shader = Reflect(path, "PSMain", "ps_5_0");
        ASSERT_NE(shader.reflection, nullptr) << shader.error;
        EXPECT_TRUE(HasDrawConstants(*shader.reflection.Get()));
        EXPECT_TRUE(MaterialParamsAtItsSlot(*shader.reflection.Get()));
    }
}

TEST(ShaderConstants, SkinnedVertexShaderMatchesTheDrawConstantsAndTheBones)
{
    const ReflectedShader shader = Reflect(L"Shaders/skinned.vs.hlsl", "VSMain", "vs_5_0");
    ASSERT_NE(shader.reflection, nullptr) << shader.error;
    EXPECT_TRUE(HasDrawConstants(*shader.reflection.Get()));
    EXPECT_TRUE(HasConstantBuffer(
        *shader.reflection.Get(), "BonePalette", NS::BONE_PALETTE_SLOT, sizeof(NS::BonePaletteCB)));
    EXPECT_TRUE(MaterialParamsAtItsSlot(*shader.reflection.Get()));
}

namespace
{
    // シェーダーの入力か出力のシグネチャに、名前の意味と成分の数を持つ要素があるか
    ::testing::AssertionResult HasSignatureElement(ID3D11ShaderReflection& reflection,
                                                   bool input,
                                                   const char* semantic,
                                                   BYTE mask)
    {
        D3D11_SHADER_DESC desc{};
        if (FAILED(reflection.GetDesc(&desc)))
        {
            return ::testing::AssertionFailure() << "シェーダーの記述を読めない";
        }
        UINT count = desc.OutputParameters;
        if (input)
        {
            count = desc.InputParameters;
        }
        for (UINT i = 0; i < count; ++i)
        {
            D3D11_SIGNATURE_PARAMETER_DESC parameter{};
            HRESULT hr = S_OK;
            if (input)
            {
                hr = reflection.GetInputParameterDesc(i, &parameter);
            }
            else
            {
                hr = reflection.GetOutputParameterDesc(i, &parameter);
            }
            if (SUCCEEDED(hr) && std::string{parameter.SemanticName} == semantic)
            {
                if (parameter.Mask != mask)
                {
                    return ::testing::AssertionFailure() << semantic << " の成分が " << int{parameter.Mask};
                }
                return ::testing::AssertionSuccess();
            }
        }
        return ::testing::AssertionFailure() << semantic << " がシグネチャに無い";
    }
}

// 法線テクスチャを貼る組も、物ごとの定数・骨・材質の値を C++ と同じ場所で読み、接線を頂点から PS まで渡す
TEST(ShaderConstants, MappedShadersMatchTheConstantsAndCarryTheTangentToTheNormalMap)
{
    const ReflectedShader vertex = Reflect(L"Shaders/skinned_mapped.vs.hlsl", "VSMain", "vs_5_0");
    const ReflectedShader pixel = Reflect(L"Shaders/lit_mapped.ps.hlsl", "PSMain", "ps_5_0");
    ASSERT_NE(vertex.reflection, nullptr) << vertex.error;
    ASSERT_NE(pixel.reflection, nullptr) << pixel.error;

    EXPECT_TRUE(HasDrawConstants(*vertex.reflection.Get()));
    EXPECT_TRUE(HasConstantBuffer(
        *vertex.reflection.Get(), "BonePalette", NS::BONE_PALETTE_SLOT, sizeof(NS::BonePaletteCB)));
    EXPECT_TRUE(MaterialParamsAtItsSlot(*vertex.reflection.Get()));
    EXPECT_TRUE(HasDrawConstants(*pixel.reflection.Get()));
    EXPECT_TRUE(MaterialParamsAtItsSlot(*pixel.reflection.Get()));

    // 頂点の接線は xyz と向きの w の 4 成分で、骨付きの入力レイアウトにも同じ名前で並ぶ
    EXPECT_TRUE(HasSignatureElement(*vertex.reflection.Get(), true, "TANGENT", 0xF));
    bool layoutHasTangent = false;
    for (const NS::InputElement& element : NS::D3DSkeletalMesh::SkinnedInputLayout())
    {
        if (element.semanticName == "TANGENT")
        {
            layoutHasTangent = element.format == NS::InputElementFormat::Float4 &&
                               element.byteOffset == offsetof(NS::SkinnedVertex, tangent);
        }
    }
    EXPECT_TRUE(layoutHasTangent);
    EXPECT_TRUE(HasSignatureElement(*vertex.reflection.Get(), false, "TANGENT", 0xF));
    EXPECT_TRUE(HasSignatureElement(*pixel.reflection.Get(), true, "TANGENT", 0xF));

    // 色は t0、法線テクスチャは t1 で、.mat のテクスチャ 1・2 の並びと同じ
    D3D11_SHADER_INPUT_BIND_DESC diffuseBind{};
    D3D11_SHADER_INPUT_BIND_DESC normalBind{};
    ASSERT_TRUE(SUCCEEDED(pixel.reflection->GetResourceBindingDescByName("diffuse", &diffuseBind)));
    ASSERT_TRUE(SUCCEEDED(pixel.reflection->GetResourceBindingDescByName("normalMap", &normalBind)));
    EXPECT_EQ(diffuseBind.BindPoint, 0u);
    EXPECT_EQ(normalBind.BindPoint, 1u);

    // メッシュの素材の発光は材質の値 emissive に 3 成分の float で入る
    ID3D11ShaderReflectionConstantBuffer* params = pixel.reflection->GetConstantBufferByName("MaterialParams");
    D3D11_SHADER_TYPE_DESC emissiveType{};
    ASSERT_TRUE(SUCCEEDED(params->GetVariableByName("emissive")->GetType()->GetDesc(&emissiveType)));
    EXPECT_EQ(emissiveType.Type, D3D_SVT_FLOAT);
    EXPECT_EQ(emissiveType.Columns, 3u);
}

TEST(ShaderConstants, MappedPixelShaderUsesTheRimLightStrength)
{
    const ReflectedShader pixel = Reflect(L"Shaders/lit_mapped.ps.hlsl", "PSMain", "ps_5_0");
    ASSERT_NE(pixel.reflection, nullptr) << pixel.error;

    ID3D11ShaderReflectionConstantBuffer* params = pixel.reflection->GetConstantBufferByName("MaterialParams");
    ID3D11ShaderReflectionVariable* rimLight = params->GetVariableByName("rimLight");
    D3D11_SHADER_VARIABLE_DESC rimDesc{};
    ASSERT_TRUE(SUCCEEDED(rimLight->GetDesc(&rimDesc)));
    D3D11_SHADER_TYPE_DESC rimType{};
    ASSERT_TRUE(SUCCEEDED(rimLight->GetType()->GetDesc(&rimType)));
    EXPECT_EQ(rimType.Type, D3D_SVT_FLOAT);
    EXPECT_EQ(rimType.Columns, 1u);
    EXPECT_NE(rimDesc.uFlags & D3D_SVF_USED, 0u);
}

// 頂点シェーダーへ足す定数を差す場所の既定は骨の場所
TEST(ShaderConstants, DrawItemExtraVertexConstantsDefaultToTheBoneSlot)
{
    EXPECT_EQ(NS::DrawItem{}.extraVsSlot, NS::BONE_PALETTE_SLOT);
}

TEST(ShaderConstants, BloomPixelShadersMatchTheBloomConstants)
{
    const wchar_t* const paths[] = {L"Shaders/bloom_threshold.ps.hlsl",
                                    L"Shaders/bloom_down.ps.hlsl",
                                    L"Shaders/bloom_up.ps.hlsl",
                                    L"Shaders/bloom_composite.ps.hlsl"};
    for (const wchar_t* path : paths)
    {
        const ReflectedShader shader = Reflect(path, "PSMain", "ps_5_0");
        ASSERT_NE(shader.reflection, nullptr) << shader.error;
        EXPECT_TRUE(
            HasConstantBuffer(*shader.reflection.Get(), "BloomCB", NS::DRAW_CONSTANTS_SLOT, sizeof(NS::BloomCB)));
    }
}

TEST(ShaderConstants, OutlinePixelShaderMatchesTheOutlineConstants)
{
    const ReflectedShader shader = Reflect(L"Shaders/outline.ps.hlsl", "PSMain", "ps_5_0");
    ASSERT_NE(shader.reflection, nullptr) << shader.error;
    EXPECT_TRUE(
        HasConstantBuffer(*shader.reflection.Get(), "OutlineCB", NS::DRAW_CONSTANTS_SLOT, sizeof(NS::OutlineCB)));
}

TEST(ShaderConstants, FadePixelShaderMatchesTheFullscreenColorConstants)
{
    const ReflectedShader shader = Reflect(L"Shaders/fade.ps.hlsl", "PSMain", "ps_5_0");
    ASSERT_NE(shader.reflection, nullptr) << shader.error;
    EXPECT_TRUE(HasConstantBuffer(
        *shader.reflection.Get(), "FadeCB", NS::DRAW_CONSTANTS_SLOT, sizeof(NS::FullscreenColorCB)));
}

TEST(ShaderConstants, FadeWipePixelShaderMatchesTheFullscreenWipeConstants)
{
    const ReflectedShader shader = Reflect(L"Shaders/fade_wipe.ps.hlsl", "PSMain", "ps_5_0");
    ASSERT_NE(shader.reflection, nullptr) << shader.error;
    EXPECT_TRUE(HasConstantBuffer(
        *shader.reflection.Get(), "FadeWipeCB", NS::DRAW_CONSTANTS_SLOT, sizeof(NS::FullscreenWipeCB)));
}

TEST(ShaderConstants, ScreenRectShadersMatchTheScreenRectConstants)
{
    const ReflectedShader vs = Reflect(L"Shaders/ui_rect.vs.hlsl", "VSMain", "vs_5_0");
    ASSERT_NE(vs.reflection, nullptr) << vs.error;
    EXPECT_TRUE(
        HasConstantBuffer(*vs.reflection.Get(), "UiRectCB", NS::DRAW_CONSTANTS_SLOT, sizeof(NS::ScreenRectCB)));

    const ReflectedShader ps = Reflect(L"Shaders/ui_rect.ps.hlsl", "PSMain", "ps_5_0");
    ASSERT_NE(ps.reflection, nullptr) << ps.error;
    EXPECT_TRUE(
        HasConstantBuffer(*ps.reflection.Get(), "UiRectCB", NS::DRAW_CONSTANTS_SLOT, sizeof(NS::ScreenRectCB)));
}

TEST(ShaderConstants, ScreenLineShadersMatchTheScreenLineConstants)
{
    const ReflectedShader vs = Reflect(L"Shaders/ui_line.vs.hlsl", "VSMain", "vs_5_0");
    ASSERT_NE(vs.reflection, nullptr) << vs.error;
    EXPECT_TRUE(
        HasConstantBuffer(*vs.reflection.Get(), "UiLineCB", NS::DRAW_CONSTANTS_SLOT, sizeof(NS::ScreenLineCB)));

    const ReflectedShader ps = Reflect(L"Shaders/ui_line.ps.hlsl", "PSMain", "ps_5_0");
    ASSERT_NE(ps.reflection, nullptr) << ps.error;
    EXPECT_TRUE(
        HasConstantBuffer(*ps.reflection.Get(), "UiLineCB", NS::DRAW_CONSTANTS_SLOT, sizeof(NS::ScreenLineCB)));
}

TEST(ShaderConstants, ScreenImageShadersMatchTheScreenImageConstants)
{
    const ReflectedShader vs = Reflect(L"Shaders/ui_image.vs.hlsl", "VSMain", "vs_5_0");
    ASSERT_NE(vs.reflection, nullptr) << vs.error;
    EXPECT_TRUE(HasConstantBuffer(
        *vs.reflection.Get(), "UiImageCB", NS::DRAW_CONSTANTS_SLOT, sizeof(NS::ScreenImageCB)));

    const ReflectedShader ps = Reflect(L"Shaders/ui_image.ps.hlsl", "PSMain", "ps_5_0");
    ASSERT_NE(ps.reflection, nullptr) << ps.error;
    EXPECT_TRUE(HasConstantBuffer(
        *ps.reflection.Get(), "UiImageCB", NS::DRAW_CONSTANTS_SLOT, sizeof(NS::ScreenImageCB)));
}

TEST(ShaderConstants, SkyboxVertexShaderMatchesTheSkyboxConstants)
{
    const ReflectedShader shader = Reflect(L"Shaders/skybox.vs.hlsl", "VSMain", "vs_5_0");
    ASSERT_NE(shader.reflection, nullptr) << shader.error;
    EXPECT_TRUE(
        HasConstantBuffer(*shader.reflection.Get(), "SkyboxCB", NS::DRAW_CONSTANTS_SLOT, sizeof(NS::SkyboxCB)));
}

TEST(ShaderConstants, ScreenDistortionPixelShaderMatchesTheDistortionConstants)
{
    const ReflectedShader shader = Reflect(L"Shaders/screen_distortion.ps.hlsl", "PSMain", "ps_5_0");
    ASSERT_NE(shader.reflection, nullptr) << shader.error;
    EXPECT_TRUE(HasConstantBuffer(*shader.reflection.Get(),
                                  "ScreenPassConstants",
                                  NS::DRAW_CONSTANTS_SLOT,
                                  sizeof(NS::ScreenPassCB)));
    EXPECT_TRUE(HasConstantBuffer(*shader.reflection.Get(), "MaterialParams", NS::MATERIAL_PARAMS_SLOT, 16u));
}

// 開発用の線は定数の型を持たず、ビュー射影の行列 1 つをそのまま差す
TEST(ShaderConstants, DebugLineVertexShaderMatchesTheViewProjection)
{
    const ReflectedShader shader = Reflect(L"Shaders/debug_line.vs.hlsl", "VSMain", "vs_5_0");
    ASSERT_NE(shader.reflection, nullptr) << shader.error;
    EXPECT_TRUE(HasConstantBuffer(*shader.reflection.Get(), "DebugCB", NS::DRAW_CONSTANTS_SLOT, sizeof(NS::Float4x4)));
}
