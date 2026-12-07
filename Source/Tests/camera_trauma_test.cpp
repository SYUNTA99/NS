#include "Game/HitReaction/CameraHitModifiers.h"
#include "NSlib/CoreObject/SubObjs/CameraModifier.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "Tests/TestViewCamera.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>


namespace
{
    NS::CameraTraumaShape ShapeOf(float frequency, float decayPerSecond)
    {
        NS::CameraTraumaShape shape;
        shape.yawDegrees = 4.0f;
        shape.pitchDegrees = 2.0f;
        shape.rollDegrees = 1.0f;
        shape.frequency = frequency;
        shape.decayPerSecond = decayPerSecond;
        shape.exponent = 2.0f;
        return shape;
    }

    NS::CameraTraumaDesc TraumaOf(float trauma)
    {
        NS::CameraTraumaDesc desc;
        desc.trauma = trauma;
        desc.shape = ShapeOf(10.0f, 1.0f);
        desc.seed = 5u;
        return desc;
    }

    float AngleLength(const NS::Vector3& angles)
    {
        return std::sqrt(angles.x * angles.x + angles.y * angles.y + angles.z * angles.z);
    }
}

TEST(CameraTrauma, HalfTraumaShakesAQuarter)
{
    NS::CameraTraumaModifier trauma;
    trauma.AddTrauma(TraumaOf(0.5f));
    EXPECT_FLOAT_EQ(trauma.ShakeAmount(), 0.25f);
    for (int i = 0; i < 30; ++i)
    {
        trauma.Update();
        const NS::Vector3 angles = trauma.Angles();
        EXPECT_LE(std::fabs(angles.x), 4.0f * 0.25f + 1.0e-5f);
        EXPECT_LE(std::fabs(angles.y), 2.0f * 0.25f + 1.0e-5f);
        EXPECT_LE(std::fabs(angles.z), 1.0f * 0.25f + 1.0e-5f);
    }
}

TEST(CameraTrauma, AddsUpToOneThenDecaysLinearly)
{
    NS::CameraTraumaModifier trauma;
    trauma.AddTrauma(TraumaOf(0.6f));
    trauma.AddTrauma(TraumaOf(0.3f));
    EXPECT_FLOAT_EQ(trauma.Trauma(), 0.9f);
    trauma.AddTrauma(TraumaOf(0.6f));
    EXPECT_FLOAT_EQ(trauma.Trauma(), 1.0f);
    // 積んだ直後の Tick は進めない
    trauma.Update();
    EXPECT_FLOAT_EQ(trauma.Trauma(), 1.0f);
    trauma.Update();
    EXPECT_NEAR(trauma.Trauma(), 1.0f - 1.0f / 60.0f, 1.0e-5f);
    for (int i = 0; i < 60; ++i)
    {
        trauma.Update();
    }
    EXPECT_FLOAT_EQ(trauma.Trauma(), 0.0f);
    EXPECT_TRUE(trauma.IsFinished());
}

// 隣り合うフレームの角度の差は、振れ幅に対して小さい
TEST(CameraTrauma, NeighbouringFramesDoNotJump)
{
    NS::CameraTraumaModifier trauma;
    NS::CameraTraumaDesc desc = TraumaOf(1.0f);
    desc.shape.decayPerSecond = 0.5f;
    trauma.AddTrauma(desc);
    trauma.Update();
    NS::Vector3 previous = trauma.Angles();
    float largest = AngleLength(previous);
    float step = 0.0f;
    for (int i = 0; i < 90; ++i)
    {
        trauma.Update();
        const NS::Vector3 now = trauma.Angles();
        largest = std::max(largest, AngleLength(now));
        step = std::max(step, AngleLength(now - previous));
        previous = now;
    }
    ASSERT_GT(largest, 0.5f);
    EXPECT_LT(step / largest, 0.6f);
}

TEST(CameraTrauma, SameSeedGivesTheSameShake)
{
    NS::CameraTraumaModifier first;
    NS::CameraTraumaModifier second;
    first.AddTrauma(TraumaOf(0.8f));
    second.AddTrauma(TraumaOf(0.8f));
    for (int i = 0; i < 20; ++i)
    {
        first.Update();
        second.Update();
        EXPECT_EQ(first.Angles(), second.Angles());
    }
}

// 一撃は足したフレームに山を置けば、そのフレームが一番大きく、向きは渡した側
TEST(CameraTrauma, KickPeaksOnItsFrameTowardItsDirection)
{
    NS::CameraTraumaModifier trauma;
    NS::CameraTraumaDesc desc;
    desc.kick.degrees = 3.0f;
    desc.kick.peakFrames = 1;
    desc.kick.direction = NS::Vector2{-1.0f, 0.0f};
    trauma.AddTrauma(desc);
    const NS::Vector3 first = trauma.Angles();
    EXPECT_FLOAT_EQ(first.x, -3.0f);
    float previous = std::fabs(first.x);
    for (int i = 0; i < 6; ++i)
    {
        trauma.Update();
        if (i == 0)
        {
            continue;
        }
        EXPECT_LT(std::fabs(trauma.Angles().x), previous);
        previous = std::fabs(trauma.Angles().x);
    }
    for (int i = 0; i < 30; ++i)
    {
        trauma.Update();
    }
    EXPECT_TRUE(trauma.IsFinished());
}

// 揺れは描く姿勢にだけ掛かり、遊びが読む水平の前は変わらない
TEST(CameraTrauma, ShakesTheDrawnPoseOnlyAndScalesBySetting)
{
    NS::Scene scene;
    ASSERT_NE(PlaceViewCamera(scene, NS::Vector3{0.0f, 0.0f, -5.0f}, NS::Vector3{}), nullptr);
    NS::CameraManager* cameras = scene.GetCameraManager();
    ASSERT_NE(cameras, nullptr);
    cameras->Update();
    const NS::Vector3 forwardBefore = cameras->ForwardHorizontal();
    const std::optional<NS::CameraPose> calm = cameras->ComposePose(1.0f);
    ASSERT_TRUE(calm.has_value());

    NS::CameraTraumaDesc desc = TraumaOf(1.0f);
    desc.kick.degrees = 3.0f;
    desc.kick.direction = NS::Vector2{1.0f, 0.0f};
    ASSERT_TRUE(cameras->AddTrauma(desc));
    EXPECT_FLOAT_EQ(cameras->Trauma(), 1.0f);
    const std::optional<NS::CameraPose> shaken = cameras->ComposePose(1.0f);
    ASSERT_TRUE(shaken.has_value());
    EXPECT_EQ(shaken->position, calm->position);
    EXPECT_GT((shaken->target - calm->target).Length(), 0.01f);
    EXPECT_EQ(cameras->ForwardHorizontal(), forwardBefore);

    cameras->SetShakeScale(0.0f);
    const std::optional<NS::CameraPose> muted = cameras->ComposePose(1.0f);
    ASSERT_TRUE(muted.has_value());
    EXPECT_LT((muted->target - calm->target).Length(), 1.0e-5f);
    cameras->SetShakeScale(0.5f);
    const std::optional<NS::CameraPose> half = cameras->ComposePose(1.0f);
    ASSERT_TRUE(half.has_value());
    EXPECT_NEAR((half->target - calm->target).Length(), (shaken->target - calm->target).Length() * 0.5f, 1.0e-3f);
    EXPECT_FALSE(cameras->AddTrauma(TraumaOf(-1.0f)));
}

// 頼んだ物の効果をトラウマのほかだけ外しても、トラウマは残って足される
TEST(CameraTrauma, RemovingAllButTheTraumaKeepsTheTrauma)
{
    NS::Scene scene;
    ASSERT_NE(PlaceViewCamera(scene, NS::Vector3{0.0f, 0.0f, -5.0f}, NS::Vector3{}), nullptr);
    NS::CameraManager* cameras = scene.GetCameraManager();
    ASSERT_NE(cameras, nullptr);
    NS::SceneActor* actor = SpawnFromActorFile<TestEmptyActor>(scene, "TestEmptyActor");
    ASSERT_NE(actor, nullptr);
    ASSERT_TRUE(cameras->AddTrauma(TraumaOf(0.4f), actor));
    HitZoomRollInfo zoomRoll;
    zoomRoll.zoom = 1.2f;
    zoomRoll.rollDegrees = 0.0f;
    zoomRoll.returnFrames = 0;
    zoomRoll.delayFrames = 0;
    ASSERT_TRUE(HitReactionFunc::StartCameraZoomRoll(*cameras, actor, zoomRoll, NS::Vector3{1.0f, 0.0f, 0.0f}, 5));
    cameras->RemoveModifiersOfExcept(actor, NS::CameraTraumaModifier::StaticReflection());
    EXPECT_FLOAT_EQ(HitReactionFunc::CurrentCameraZoomRoll(*cameras).zoom, 1.0f);
    EXPECT_FLOAT_EQ(cameras->Trauma(), 0.4f);
    cameras->ClearModifiers();
    EXPECT_FLOAT_EQ(cameras->Trauma(), 0.0f);
}

TEST(CameraTrauma, ShapeThatNeverEndsIsRejected)
{
    NS::Scene scene;
    ASSERT_NE(PlaceViewCamera(scene, NS::Vector3{0.0f, 0.0f, -5.0f}, NS::Vector3{}), nullptr);
    NS::CameraManager* cameras = scene.GetCameraManager();
    ASSERT_NE(cameras, nullptr);
    const float nan = std::numeric_limits<float>::quiet_NaN();

    NS::CameraTraumaDesc still = TraumaOf(0.5f);
    still.shape.decayPerSecond = 0.0f;
    EXPECT_FALSE(cameras->AddTrauma(still));
    NS::CameraTraumaDesc kick = TraumaOf(0.5f);
    kick.kick.degrees = nan;
    EXPECT_FALSE(cameras->AddTrauma(kick));
    NS::CameraTraumaDesc notANumber = TraumaOf(0.5f);
    notANumber.shape.frequency = nan;
    EXPECT_FALSE(cameras->AddTrauma(notANumber));
    EXPECT_FLOAT_EQ(cameras->Trauma(), 0.0f);
}
