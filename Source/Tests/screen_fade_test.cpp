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

#include <memory>
#include <type_traits>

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

    // 画面を半分の濃さの黒で覆う UI。白い光より後に描かれれば、白の上が灰色になる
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
} // namespace

static_assert(!std::is_base_of_v<NS::Object, NS::Gfx::ScreenFade>);

TEST(ScreenFade, HoldsBlackUntilFadeInAndCanCancel)
{
    NS::Gfx::ScreenFade fade;
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.0f);
    fade.BeginOut(0.4f);
    fade.Advance(0.1f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.25f);
    fade.Advance(0.3f);
    ASSERT_TRUE(fade.IsBlack());
    fade.Advance(1.0f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 1.0f);
    fade.BeginIn(0.4f);
    fade.Advance(0.1f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.75f);
    fade.Cancel();
    EXPECT_FALSE(fade.IsFading());
    EXPECT_FALSE(fade.IsBlack());
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.0f);
    fade.BeginOut(0.4f);
    fade.Advance(0.1f);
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
    fade.Advance(0.1f);
    fade.BeginOut(1.0f);
    fade.BeginIn(1.0f);
    fade.Advance(0.1f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.5f);
    fade.Advance(0.2f);
    fade.BeginIn(0.4f);
    fade.Advance(0.1f);
    fade.BeginIn(1.0f);
    fade.Advance(0.3f);
    EXPECT_FLOAT_EQ(fade.Alpha(), 0.0f);
    EXPECT_FALSE(fade.IsFading());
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
    fade.Advance(0.2f);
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
