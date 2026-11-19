#include "Game/Level/CameraHitModifiers.h"
#include "NSlib/Core/CameraData.h"
#include "NSlib/CoreObject/ClassObjs/CameraModifier.h"
#include "NSlib/CoreObject/IGet/IGetCamera.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "Tests/TestViewCamera.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <optional>

// 真ん中のカメラの揺れ: 画面ごと下へ沈み、底で震え、こらえ、反動の頭で跳ね返る 4 拍
// 揺れは射影の画面のずれで掛け、カメラの位置と向きは変えない

namespace
{
    constexpr float k_PixelToScreen = 2.0f / 1080.0f; // 高さ 1080 の画面の 1 画素の、画面の座標 (縦 -1〜1) での幅

    GL::Level::CameraSinkDesc SinkOf()
    {
        GL::Level::CameraSinkDesc desc;
        desc.bottomPixels = 8.0f;
        desc.sinkFrames = 2;
        desc.tremblePixels = 5.0f;
        desc.trembleFrames = 6;
        desc.tremblePeriodFrames = 2;
        desc.bounceStartFrame = 12;
        desc.overshootRatio = 0.5f;
        desc.bouncePeriodFrames = 8;
        desc.frames = 32;
        desc.referenceHeightPixels = 1080.0f;
        return desc;
    }

    // 世界の点を射影して、画面の座標 (縦横 -1〜1) を返す
    NS::Vector2 Project(const NS::CameraData& camera, const NS::Vector3& point)
    {
        const NS::Vector4 clip =
            NS::Vector4::Transform(NS::Vector4{point.x, point.y, point.z, 1.0f}, camera.ViewProjection());
        return NS::Vector2{clip.x / clip.w, clip.y / clip.w};
    }
} // namespace

// 画面のずれは、どの奥行きの点も同じだけずらす。カメラとの距離で揺れの画素数が変わらない
TEST(CameraSink, ScreenOffsetShiftsEveryDepthByTheSameAmount)
{
    NS::CameraData camera;
    camera.SetPosition(NS::Vector3{0.0f, 2.0f, -6.0f});
    camera.SetTarget(NS::Vector3{0.0f, 1.0f, 0.0f});
    const NS::Matrix viewBefore = camera.View();
    const NS::Vector3 nearPoint{0.5f, 1.0f, 0.0f};
    const NS::Vector3 farPoint{-3.0f, 0.0f, 40.0f};
    const NS::Vector2 nearBefore = Project(camera, nearPoint);
    const NS::Vector2 farBefore = Project(camera, farPoint);
    camera.SetScreenOffset(NS::Vector2{0.01f, -0.02f});
    EXPECT_EQ(camera.View(), viewBefore);
    const NS::Vector2 nearAfter = Project(camera, nearPoint);
    const NS::Vector2 farAfter = Project(camera, farPoint);
    EXPECT_NEAR(nearAfter.x - nearBefore.x, 0.01f, 1.0e-5f);
    EXPECT_NEAR(nearAfter.y - nearBefore.y, -0.02f, 1.0e-5f);
    EXPECT_NEAR(farAfter.x - farBefore.x, 0.01f, 1.0e-5f);
    EXPECT_NEAR(farAfter.y - farBefore.y, -0.02f, 1.0e-5f);
}

// 沈む: 2 フレーム目で底に届く。震える: 底を中心に揺れて弱まる。こらえる: 跳ね返りの頭まで底のまま
TEST(CameraSink, SinksTremblesAndHoldsAtTheBottom)
{
    const GL::Level::CameraSinkDesc desc = SinkOf();
    const float bottom = -desc.bottomPixels;
    EXPECT_NEAR(GL::Level::CameraSinkPixelsAt(desc, 0), bottom * std::sin(std::numbers::pi_v<float> * 0.25f), 1.0e-4f);
    EXPECT_FLOAT_EQ(GL::Level::CameraSinkPixelsAt(desc, 1), bottom);
    EXPECT_FLOAT_EQ(GL::Level::CameraSinkPixelsAt(desc, 2), bottom + desc.tremblePixels);
    EXPECT_NEAR(GL::Level::CameraSinkPixelsAt(desc, 3), bottom - desc.tremblePixels * 5.0f / 6.0f, 1.0e-4f);
    for (int frame = desc.sinkFrames + desc.trembleFrames; frame <= desc.bounceStartFrame; ++frame)
    {
        SCOPED_TRACE(frame);
        EXPECT_FLOAT_EQ(GL::Level::CameraSinkPixelsAt(desc, frame), bottom);
    }
}

// 跳ね返る: 跳ね返りの頭から上へ戻り、半周期で行き過ぎの割合だけ上へ出て、収まる。描き終えたら 0
TEST(CameraSink, BouncesPastZeroByTheOvershootRatio)
{
    const GL::Level::CameraSinkDesc desc = SinkOf();
    const int peak = desc.bounceStartFrame + desc.bouncePeriodFrames / 2;
    EXPECT_GT(GL::Level::CameraSinkPixelsAt(desc, desc.bounceStartFrame + 1), -desc.bottomPixels);
    EXPECT_NEAR(GL::Level::CameraSinkPixelsAt(desc, peak), desc.bottomPixels * desc.overshootRatio, 1.0e-3f);
    EXPECT_LT(std::abs(GL::Level::CameraSinkPixelsAt(desc, desc.frames - 1)), desc.bottomPixels * 0.1f);
    EXPECT_FLOAT_EQ(GL::Level::CameraSinkPixelsAt(desc, desc.frames), 0.0f);
}

// 揺れは描く姿の画面のずれだけを動かし、位置・注視点・遊びが読む前の向きは変えない。設定の倍率も掛かる
TEST(CameraSink, ShiftsTheDrawnScreenOnlyAndScalesBySetting)
{
    NS::Scene scene;
    ASSERT_NE(PlaceViewCamera(scene, NS::Vector3{0.0f, 0.0f, -5.0f}, NS::Vector3{}), nullptr);
    NS::CameraManager* cameras = scene.GetCameraManager();
    ASSERT_NE(cameras, nullptr);
    cameras->OnTick();
    const NS::Vector3 forwardBefore = cameras->ForwardHorizontal();
    const std::optional<NS::CameraPose> calm = cameras->ComposePose(1.0f);
    ASSERT_TRUE(calm.has_value());

    GL::Level::CameraSinkDesc desc = SinkOf();
    desc.sinkFrames = 1;
    ASSERT_TRUE(cameras->AddModifier(GL::Level::CameraSinkModifier::Create(desc)));
    const std::optional<NS::CameraPose> shaken = cameras->ComposePose(1.0f);
    ASSERT_TRUE(shaken.has_value());
    EXPECT_EQ(shaken->position, calm->position);
    EXPECT_EQ(shaken->target, calm->target);
    EXPECT_NEAR(shaken->screenOffset.y, -desc.bottomPixels * k_PixelToScreen, 1.0e-6f);
    EXPECT_FLOAT_EQ(shaken->screenOffset.x, 0.0f);
    EXPECT_EQ(cameras->ForwardHorizontal(), forwardBefore);

    cameras->SetShakeScale(0.5f);
    const std::optional<NS::CameraPose> half = cameras->ComposePose(1.0f);
    ASSERT_TRUE(half.has_value());
    EXPECT_NEAR(half->screenOffset.y, -desc.bottomPixels * k_PixelToScreen * 0.5f, 1.0e-6f);
}

namespace
{
    // (0, 0, -5) から原点を見るカメラ (右は +X、上は +Y) に、1 フレームで底へ届く沈みを積んだ時の画面のずれ
    NS::Vector2 SinkOffsetToward(const NS::Vector3& towardContact)
    {
        NS::Scene scene;
        EXPECT_NE(PlaceViewCamera(scene, NS::Vector3{0.0f, 0.0f, -5.0f}, NS::Vector3{}), nullptr);
        NS::CameraManager* cameras = scene.GetCameraManager();
        cameras->OnTick();
        GL::Level::CameraSinkDesc desc = SinkOf();
        desc.sinkFrames = 1;
        desc.towardContact = towardContact;
        desc.minScreenShare = 0.5f;
        EXPECT_TRUE(cameras->AddModifier(GL::Level::CameraSinkModifier::Create(desc)));
        const std::optional<NS::CameraPose> shaken = cameras->ComposePose(1.0f);
        EXPECT_TRUE(shaken.has_value());
        return shaken->screenOffset;
    }
} // namespace

// 衝突点への向きがカメラの右を向く時は、画面が右へ底の深さだけずれる。斜めの奥を向いていても、画面の向きは長さ 1 にする
TEST(CameraSink, SinksTowardTheContactOnTheScreen)
{
    const float bottom = SinkOf().bottomPixels * k_PixelToScreen;
    const NS::Vector2 right = SinkOffsetToward(NS::Vector3{1.0f, 0.0f, 0.0f});
    EXPECT_NEAR(right.x, bottom, 1.0e-6f);
    EXPECT_NEAR(right.y, 0.0f, 1.0e-6f);

    const NS::Vector2 rightAndAway = SinkOffsetToward(NS::Vector3{0.8f, 0.0f, 0.6f});
    EXPECT_NEAR(rightAndAway.x, bottom, 1.0e-6f);
    EXPECT_NEAR(rightAndAway.y, 0.0f, 1.0e-6f);

    const NS::Vector2 up = SinkOffsetToward(NS::Vector3{0.0f, 1.0f, 0.0f});
    EXPECT_NEAR(up.x, 0.0f, 1.0e-6f);
    EXPECT_NEAR(up.y, bottom, 1.0e-6f);
}

// 衝突点への向きが奥行きだけの時と、画面へ映した長さが下限以下の時は、向きが空の時と同じ下向きにずれる
TEST(CameraSink, SinksDownWhenTheContactIsAlongTheView)
{
    const float bottom = SinkOf().bottomPixels * k_PixelToScreen;
    const NS::Vector2 away = SinkOffsetToward(NS::Vector3{0.0f, 0.0f, 1.0f});
    EXPECT_FLOAT_EQ(away.x, 0.0f);
    EXPECT_NEAR(away.y, -bottom, 1.0e-6f);

    const NS::Vector2 mostlyAway = SinkOffsetToward(NS::Vector3{0.3f, 0.0f, 0.953939f});
    EXPECT_FLOAT_EQ(mostlyAway.x, 0.0f);
    EXPECT_NEAR(mostlyAway.y, -bottom, 1.0e-6f);
}

// 壊れた設定は積まない
TEST(CameraSink, BrokenSettingsAreRefused)
{
    GL::Level::CameraSinkDesc desc = SinkOf();
    desc.overshootRatio = 1.0f;
    EXPECT_EQ(GL::Level::CameraSinkModifier::Create(desc), nullptr);
    desc = SinkOf();
    desc.frames = 0;
    EXPECT_EQ(GL::Level::CameraSinkModifier::Create(desc), nullptr);
    desc = SinkOf();
    desc.bottomPixels = std::nanf("");
    EXPECT_EQ(GL::Level::CameraSinkModifier::Create(desc), nullptr);
}
