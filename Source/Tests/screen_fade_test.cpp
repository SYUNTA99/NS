#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/MaterialFile.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/System/SceneRenderer.h"
#include "NSlib/CoreObject/System/UIDirector.h"
#include "NSlib/CoreObject/UIActor.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Gfx/D3DRenderTarget.h"
#include "NSlib/Gfx/Render/ScreenOverlay.h"
#include "NSlib/Gfx/Render/ScreenFade.h"
#include "NSlib/Gfx/Render/ScreenPasses.h"
#include "NSlib/Gfx/D3DTexture.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "TestSpawn.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <type_traits>
#include <vector>

namespace
{
    class WhiteScreen final : public NS::UIActor
    {
    public:
        int DrawOrder() const noexcept override { return 10000; }
        void OnDraw(const NS::Gfx::RenderContext& context) override
        {
            context.overlay->DrawFullscreenColor(NS::Color{1.0f, 1.0f, 1.0f, 1.0f});
        }
    };

    class HalfBlackScreen final : public NS::UIActor
    {
    public:
        void OnDraw(const NS::Gfx::RenderContext& context) override
        {
            context.overlay->DrawFullscreenColor(NS::Color{0.0f, 0.0f, 0.0f, 0.5f});
        }
    };

    void ExpectEveryPixel(const NS::Gfx::D3DTexture& texture, int expected)
    {
        D3D11_TEXTURE2D_DESC desc{};
        texture.Native()->GetDesc(&desc);
        ASSERT_EQ(desc.Format, DXGI_FORMAT_R8G8B8A8_UNORM);
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.MiscFlags = 0;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
        ASSERT_TRUE(SUCCEEDED(NS::Gfx::D3DDevice::Current()->Native()->CreateTexture2D(&desc, nullptr, staging.GetAddressOf())));
        NS::Gfx::D3DDevice::Current()->NativeContext()->CopyResource(staging.Get(), texture.Native());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        ASSERT_TRUE(SUCCEEDED(NS::Gfx::D3DDevice::Current()->NativeContext()->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)));
        int mismatches = 0;
        for (UINT y = 0; y < desc.Height; ++y)
        {
            const NS::uint8* row = static_cast<const NS::uint8*>(mapped.pData) + y * mapped.RowPitch;
            for (UINT x = 0; x < desc.Width; ++x)
            {
                for (UINT channel = 0; channel < 3; ++channel)
                {
                    const int value = row[x * 4 + channel];
                    if (value < expected - 1 || value > expected + 1)
                    {
                        ++mismatches;
                    }
                }
            }
        }
        NS::Gfx::D3DDevice::Current()->NativeContext()->Unmap(staging.Get(), 0);
        EXPECT_EQ(mismatches, 0);
    }

    struct ReadPixels
    {
        NS::uint width = 0;
        NS::uint height = 0;
        std::vector<int> red;

        [[nodiscard]] int At(NS::uint x, NS::uint y) const { return red[y * width + x]; }

        // y 行目で、左から見て初めて明るさが半分を超える列。無ければ幅
        [[nodiscard]] NS::uint FirstBrightColumn(NS::uint y) const
        {
            for (NS::uint x = 0; x < width; ++x)
            {
                if (At(x, y) > 128)
                {
                    return x;
                }
            }
            return width;
        }

        // y 行目で、左から見て初めて明るさが半分より下になる列。無ければ幅
        [[nodiscard]] NS::uint FirstDarkColumn(NS::uint y) const
        {
            for (NS::uint x = 0; x < width; ++x)
            {
                if (At(x, y) < 128)
                {
                    return x;
                }
            }
            return width;
        }
    };

    ReadPixels ReadRed(const NS::Gfx::D3DTexture& texture)
    {
        ReadPixels result;
        D3D11_TEXTURE2D_DESC desc{};
        texture.Native()->GetDesc(&desc);
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.MiscFlags = 0;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
        if (FAILED(NS::Gfx::D3DDevice::Current()->Native()->CreateTexture2D(&desc, nullptr, staging.GetAddressOf())))
        {
            return result;
        }
        NS::Gfx::D3DDevice::Current()->NativeContext()->CopyResource(staging.Get(), texture.Native());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(NS::Gfx::D3DDevice::Current()->NativeContext()->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
        {
            return result;
        }
        result.width = desc.Width;
        result.height = desc.Height;
        result.red.resize(static_cast<std::size_t>(desc.Width) * desc.Height);
        for (UINT y = 0; y < desc.Height; ++y)
        {
            const NS::uint8* row = static_cast<const NS::uint8*>(mapped.pData) + y * mapped.RowPitch;
            for (UINT x = 0; x < desc.Width; ++x)
            {
                result.red[y * desc.Width + x] = row[x * 4];
            }
        }
        NS::Gfx::D3DDevice::Current()->NativeContext()->Unmap(staging.Get(), 0);
        return result;
    }

    constexpr NS::Gfx::FadeShape TEST_WIPE{.kind = NS::Gfx::FadeShapeKind::Wipe, .angleDegrees = 20.0f, .softness = 0.08f};
}

static_assert(!std::is_base_of_v<NS::Object, NS::Gfx::ScreenFade>);

TEST(ScreenFade, HoldsBlackUntilFadeInAndCanCancel)
{
    NS::Gfx::ScreenFade fade;
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.0f);
    fade.BeginOut(0.4f);
    fade.Update(0.1f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.25f);
    fade.Update(0.3f);
    ASSERT_TRUE(fade.IsBlack());
    fade.Update(1.0f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 1.0f);
    fade.BeginIn(0.4f);
    fade.Update(0.1f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.75f);
    fade.Cancel();
    EXPECT_FALSE(fade.IsFading());
    EXPECT_FALSE(fade.IsBlack());
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.0f);
    fade.BeginOut(0.4f);
    fade.Update(0.1f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.25f);
}

TEST(ScreenFade, ZeroDurationChangesImmediately)
{
    NS::Gfx::ScreenFade fade;
    fade.BeginOut(0.0f);
    EXPECT_TRUE(fade.IsBlack());
    EXPECT_FLOAT_EQ(fade.Alpha(), 1.0f);
    fade.BeginIn(0.0f);
    EXPECT_FALSE(fade.IsFading());
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.0f);
}

TEST(ScreenFade, RepeatedRequestsDoNotRestartTheTransition)
{
    NS::Gfx::ScreenFade fade;
    fade.BeginIn(1.0f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.0f);
    fade.BeginOut(0.4f);
    fade.Update(0.1f);
    fade.BeginOut(1.0f);
    fade.BeginIn(1.0f);
    fade.Update(0.1f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.5f);
    fade.Update(0.2f);
    fade.BeginIn(0.4f);
    fade.Update(0.1f);
    fade.BeginIn(1.0f);
    fade.Update(0.3f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.0f);
    EXPECT_FALSE(fade.IsFading());
}

// 明けている途中の暗転は、透明へ戻さずに今覆っている割合から黒へ進む
TEST(ScreenFade, FadeOutDuringFadeInContinuesFromTheCurrentCoverage)
{
    NS::Gfx::ScreenFade fade;
    fade.BeginOut(0.0f);
    fade.BeginIn(1.0f);
    fade.Update(0.25f);
    ASSERT_FLOAT_EQ(fade.Alpha(), 0.75f);
    fade.BeginOut(2.0f);
    EXPECT_TRUE(fade.IsFading());
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.75f);
    fade.Update(0.25f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.875f);
    fade.Update(0.5f);
    EXPECT_TRUE(fade.IsBlack());
}

TEST(ScreenFade, SceneAdvancesOncePerStepWhileTheSceneIsStopped)
{
    NS::Scene scene;
    const NS::SceneActor* holder = SpawnFromActorFile<TestEmptyActor>(scene, "TestEmptyActor", "Holder");
    ASSERT_NE(holder, nullptr);
    scene.RequestStopScene(holder, 10);
    scene.Fade().BeginOut(NS::OS::FrameTimer::FixedDelta() * 4.0f);
    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.25f);
    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.5f);
    EXPECT_EQ(scene.Actors().ActorCount(), 1u);
}

TEST(ScreenFade, ScenePauseAndDisabledSimulationFreezeTheFade)
{
    NS::Scene scene;
    scene.Fade().BeginOut(NS::OS::FrameTimer::FixedDelta() * 4.0f);
    scene.OnUpdate();
    scene.SetSimulationPaused(true);
    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.25f);
    scene.StepSimulation();
    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.5f);
    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.5f);
    scene.SetSimulationEnabled(false);
    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.5f);
    scene.SetSimulationEnabled(true);
    scene.OnUpdate();
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.75f);
}

TEST(ScreenFade, SceneReloadAndShutdownCancelTheFade)
{
    NS::Scene scene;
    scene.Fade().BeginOut(0.0f);
    scene.ResetFromJson(NS::MakeSceneJson());
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.0f);
    scene.Fade().BeginOut(0.0f);
    scene.OnShutdown();
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.0f);

    NS::Scene other;
    other.Fade().BeginOut(0.0f);
    EXPECT_FLOAT_EQ(scene.Fade().Alpha(), 0.0f);
    EXPECT_TRUE(other.Fade().IsBlack());
}

TEST(ScreenFade, FullscreenDrawCoversUIAndTheResizedTarget)
{
    NS::OS::Window window(NS::OS::WindowDesc{.title = "全画面暗転の試し", .size = {64, 36}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::AssetManagerScope useAssets{assets};
    const std::unique_ptr<NS::Gfx::D3DRenderTarget> target = NS::Gfx::D3DRenderTarget::Create({64, 36});
    ASSERT_TRUE(target->IsValid());
    NS::SceneRenderer sceneRenderer;
    sceneRenderer.SetDevice(&device);
    NS::Gfx::ScreenPasses screenPasses(assets.LoadBuiltinShaders());
    NS::Gfx::ScreenFade fade;
    WhiteScreen ui;
    NS::UIDirector screens;
    screens.Add(ui);
    NS::Gfx::RenderContext context;
    context.device = &device;
    context.overlay = sceneRenderer.Overlay();
    ASSERT_NE(context.overlay, nullptr);

    device.SetSceneTarget(target.get());
    fade.BeginOut(0.0f);
    device.BeginFrame();
    sceneRenderer.DrawOverlays(context, screens, fade, screenPasses);
    ExpectEveryPixel(*target->Color(), 0);

    fade.BeginIn(0.4f);
    fade.Update(0.2f);
    target->Resize({37, 53});
    device.BeginFrame();
    sceneRenderer.DrawOverlays(context, screens, fade, screenPasses);
    ExpectEveryPixel(*target->Color(), 128);

    fade.Cancel();
    device.BeginFrame();
    sceneRenderer.DrawOverlays(context, screens, fade, screenPasses);
    ExpectEveryPixel(*target->Color(), 255);
    device.SetSceneTarget(nullptr);
    device.BindBackbuffer();
}

// UI の直前に置いた画面シェーダーは、UI と暗転の下に描く
TEST(ScreenFade, ScreenFlashDrawsUnderTheUIAndTheFade)
{
    NS::OS::Window window(NS::OS::WindowDesc{.title = "白い光の試し", .size = {32, 18}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::AssetManagerScope useAssets{assets};
    const std::unique_ptr<NS::Gfx::D3DRenderTarget> target = NS::Gfx::D3DRenderTarget::Create({32, 18});
    ASSERT_TRUE(target->IsValid());
    NS::SceneRenderer sceneRenderer;
    sceneRenderer.SetDevice(&device);
    NS::Gfx::ScreenPasses screenPasses(assets.LoadBuiltinShaders());
    NS::Gfx::ScreenFade fade;
    HalfBlackScreen ui;
    NS::UIDirector screens;
    screens.Add(ui);
    NS::Gfx::RenderContext context;
    context.device = &device;
    context.overlay = sceneRenderer.Overlay();
    ASSERT_NE(context.overlay, nullptr);
    const auto* shader = assets.LoadBuiltinShaders().screenFlashPs;
    ASSERT_NE(shader, nullptr);
    const NS::MaterialParamValues values{{"alpha", {.numbers = {1.0}}}};
    sceneRenderer.SetScreenItem(&sceneRenderer, {.shader = shader,
        .params = NS::PackMaterialParams(shader->MaterialParams(), values), .beforeUI = true});

    device.SetSceneTarget(target.get());
    device.BeginFrame();
    sceneRenderer.DrawOverlays(context, screens, fade, screenPasses);
    ExpectEveryPixel(*target->Color(), 128);

    fade.BeginOut(0.0f);
    device.BeginFrame();
    sceneRenderer.DrawOverlays(context, screens, fade, screenPasses);
    ExpectEveryPixel(*target->Color(), 0);
    device.SetSceneTarget(nullptr);
    device.BindBackbuffer();
}

TEST(ScreenFade, FillShapeIsTheDefaultAndWipeShapeIsKeptUntilTheFadeEnds)
{
    NS::Gfx::ScreenFade fade;
    fade.BeginOut(0.4f);
    EXPECT_EQ(fade.Shape().kind, NS::Gfx::FadeShapeKind::Fill);
    fade.Cancel();

    fade.BeginOut(0.4f, TEST_WIPE);
    EXPECT_EQ(fade.Shape().kind, NS::Gfx::FadeShapeKind::Wipe);
    EXPECT_FLOAT_EQ(fade.Shape().angleDegrees, 20.0f);
    EXPECT_FLOAT_EQ(fade.Shape().softness, 0.08f);
    fade.Update(0.1f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.25f);
    fade.Update(0.3f);
    ASSERT_TRUE(fade.IsBlack());
    fade.BeginIn(0.4f);
    EXPECT_EQ(fade.Shape().kind, NS::Gfx::FadeShapeKind::Wipe);
    fade.Update(0.1f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.75f);
    fade.Update(0.3f);
    EXPECT_FALSE(fade.IsFading());

    // 塗りで始め直すと形は塗りに戻る
    fade.BeginOut(0.4f);
    EXPECT_EQ(fade.Shape().kind, NS::Gfx::FadeShapeKind::Fill);
}

// ワイプは進み 0 で何も覆わず、進み 1 で全部を覆う。抜ける時は進み 0 で全部を覆い、進み 1 で何も覆わない
TEST(ScreenFade, WipeCoversNothingAtZeroAndEverythingAtOne)
{
    NS::OS::Window window(NS::OS::WindowDesc{.title = "ワイプの試し", .size = {64, 36}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::AssetManagerScope useAssets{assets};
    const std::unique_ptr<NS::Gfx::D3DRenderTarget> target = NS::Gfx::D3DRenderTarget::Create({64, 36});
    ASSERT_TRUE(target->IsValid());
    NS::Gfx::ScreenOverlay overlay(&device, assets.LoadBuiltinShaders());
    const NS::Color white{1.0f, 1.0f, 1.0f, 1.0f};
    const NS::Color black{0.0f, 0.0f, 0.0f, 1.0f};

    device.SetSceneTarget(target.get());
    const auto drawWipe = [&](float progress, bool leaving) {
        device.BeginFrame();
        overlay.DrawFullscreenColor(white);
        overlay.DrawFullscreenWipe(black, progress, leaving, TEST_WIPE.angleDegrees, TEST_WIPE.softness);
    };
    drawWipe(0.0f, false);
    ExpectEveryPixel(*target->Color(), 255);
    drawWipe(1.0f, false);
    ExpectEveryPixel(*target->Color(), 0);
    drawWipe(0.0f, true);
    ExpectEveryPixel(*target->Color(), 0);
    drawWipe(1.0f, true);
    ExpectEveryPixel(*target->Color(), 255);
    device.SetSceneTarget(nullptr);
    device.BindBackbuffer();
}

// 覆う時は左の端から黒が進み、抜ける時は同じ右の向きへ黒が出ていく。境界は角度の分だけ斜めになる
TEST(ScreenFade, WipeLeavesInTheDirectionItCovered)
{
    NS::OS::Window window(NS::OS::WindowDesc{.title = "ワイプの向きの試し", .size = {64, 36}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::AssetManagerScope useAssets{assets};
    const std::unique_ptr<NS::Gfx::D3DRenderTarget> target = NS::Gfx::D3DRenderTarget::Create({64, 36});
    ASSERT_TRUE(target->IsValid());
    NS::SceneRenderer sceneRenderer;
    sceneRenderer.SetDevice(&device);
    NS::Gfx::ScreenPasses screenPasses(assets.LoadBuiltinShaders());
    NS::Gfx::ScreenFade fade;
    WhiteScreen ui;
    NS::UIDirector screens;
    screens.Add(ui);
    NS::Gfx::RenderContext context;
    context.device = &device;
    context.overlay = sceneRenderer.Overlay();
    ASSERT_NE(context.overlay, nullptr);
    device.SetSceneTarget(target.get());

    fade.BeginOut(0.4f, TEST_WIPE);
    fade.Update(0.2f);
    device.BeginFrame();
    sceneRenderer.DrawOverlays(context, screens, fade, screenPasses);
    const ReadPixels covering = ReadRed(*target->Color());
    ASSERT_EQ(covering.width, 64u);
    for (NS::uint y = 0; y < covering.height; ++y)
    {
        EXPECT_EQ(covering.At(0, y), 0) << y;
        EXPECT_EQ(covering.At(63, y), 255) << y;
    }
    // 角度が正なので、下の行ほど境界が左へ寄る
    EXPECT_GE(static_cast<int>(covering.FirstBrightColumn(0)) - static_cast<int>(covering.FirstBrightColumn(35)), 8);

    fade.Update(0.2f);
    ASSERT_TRUE(fade.IsBlack());
    device.BeginFrame();
    sceneRenderer.DrawOverlays(context, screens, fade, screenPasses);
    ExpectEveryPixel(*target->Color(), 0);

    fade.BeginIn(0.4f);
    fade.Update(0.2f);
    device.BeginFrame();
    sceneRenderer.DrawOverlays(context, screens, fade, screenPasses);
    const ReadPixels leaving = ReadRed(*target->Color());
    ASSERT_EQ(leaving.width, 64u);
    for (NS::uint y = 0; y < leaving.height; ++y)
    {
        EXPECT_EQ(leaving.At(0, y), 255) << y;
        EXPECT_EQ(leaving.At(63, y), 0) << y;
    }
    EXPECT_GE(static_cast<int>(leaving.FirstDarkColumn(0)) - static_cast<int>(leaving.FirstDarkColumn(35)), 8);
    device.SetSceneTarget(nullptr);
    device.BindBackbuffer();
}

// ワイプが抜ける途中で暗転しても、黒い所を動かさずに同じ境界から覆い直す
TEST(ScreenFade, FadeOutDuringAWipeFadeInKeepsTheCoveredSide)
{
    NS::OS::Window window(NS::OS::WindowDesc{.title = "ワイプの途中の暗転の試し", .size = {64, 36}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::AssetManagerScope useAssets{assets};
    const std::unique_ptr<NS::Gfx::D3DRenderTarget> target = NS::Gfx::D3DRenderTarget::Create({64, 36});
    ASSERT_TRUE(target->IsValid());
    NS::SceneRenderer sceneRenderer;
    sceneRenderer.SetDevice(&device);
    NS::Gfx::ScreenPasses screenPasses(assets.LoadBuiltinShaders());
    NS::Gfx::ScreenFade fade;
    WhiteScreen ui;
    NS::UIDirector screens;
    screens.Add(ui);
    NS::Gfx::RenderContext context;
    context.device = &device;
    context.overlay = sceneRenderer.Overlay();
    ASSERT_NE(context.overlay, nullptr);
    device.SetSceneTarget(target.get());

    fade.BeginOut(0.0f, TEST_WIPE);
    fade.BeginIn(0.4f);
    fade.Update(0.1f);
    device.BeginFrame();
    sceneRenderer.DrawOverlays(context, screens, fade, screenPasses);
    const ReadPixels leaving = ReadRed(*target->Color());
    ASSERT_EQ(leaving.width, 64u);

    // 頼んだ形は塗りでも、覆い直す間は明けのワイプを反対に向けて描き、頼んだ形は次の明けに使う
    fade.BeginOut(0.4f);
    EXPECT_EQ(fade.Shape().kind, NS::Gfx::FadeShapeKind::Fill);
    device.BeginFrame();
    sceneRenderer.DrawOverlays(context, screens, fade, screenPasses);
    const ReadPixels turned = ReadRed(*target->Color());
    ASSERT_EQ(turned.red.size(), leaving.red.size());
    for (std::size_t i = 0; i < leaving.red.size(); ++i)
    {
        EXPECT_NEAR(turned.red[i], leaving.red[i], 1) << i;
    }

    // 覆い直す間は、黒かった所が明るくならない
    fade.Update(0.1f);
    device.BeginFrame();
    sceneRenderer.DrawOverlays(context, screens, fade, screenPasses);
    const ReadPixels covering = ReadRed(*target->Color());
    for (std::size_t i = 0; i < leaving.red.size(); ++i)
    {
        EXPECT_LE(covering.red[i], leaving.red[i] + 1) << i;
    }
    device.SetSceneTarget(nullptr);
    device.BindBackbuffer();
}

// 塗りの形は、覆う間も抜ける間も画面全体を同じ不透明度で塗る
TEST(ScreenFade, FillShapeStillDrawsTheWholeScreenEvenly)
{
    NS::OS::Window window(NS::OS::WindowDesc{.title = "塗りの試し", .size = {64, 36}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::AssetManagerScope useAssets{assets};
    const std::unique_ptr<NS::Gfx::D3DRenderTarget> target = NS::Gfx::D3DRenderTarget::Create({64, 36});
    ASSERT_TRUE(target->IsValid());
    NS::SceneRenderer sceneRenderer;
    sceneRenderer.SetDevice(&device);
    NS::Gfx::ScreenPasses screenPasses(assets.LoadBuiltinShaders());
    NS::Gfx::ScreenFade fade;
    WhiteScreen ui;
    NS::UIDirector screens;
    screens.Add(ui);
    NS::Gfx::RenderContext context;
    context.device = &device;
    context.overlay = sceneRenderer.Overlay();
    ASSERT_NE(context.overlay, nullptr);
    device.SetSceneTarget(target.get());

    fade.BeginOut(0.4f, NS::Gfx::FadeShape{});
    fade.Update(0.2f);
    device.BeginFrame();
    sceneRenderer.DrawOverlays(context, screens, fade, screenPasses);
    ExpectEveryPixel(*target->Color(), 128);
    device.SetSceneTarget(nullptr);
    device.BindBackbuffer();
}
