#include "Game/Level/CameraHitModifiers.h"
#include "NSlib/CoreObject/ClassObjs/CameraModifier.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>

// 衝突の歪み: 当たったフレームに浅く始まり、加速しながら最大へ深まり、最大で保ち、戻す頼みで元へ戻る
// カメラの位置の押し込みと画角の広がりは、この 1 つの量から出す

namespace
{
    GL::Level::CameraStrainDesc StrainOf()
    {
        GL::Level::CameraStrainDesc desc;
        desc.towardContact = NS::Vector3{1.0f, 0.0f, 0.0f};
        desc.pushMeters = 0.8f;
        desc.peakZoom = 0.8f;
        desc.onsetStrain = 0.15f;
        desc.deepenFrames = 15;
        desc.frames = 40;
        return desc;
    }

    // 積んだ直後の 1 回は進まないので、先に 1 回呼んでおく。この後の Tick は 1 フレームずつ進む
    std::unique_ptr<GL::Level::CameraStrainModifier> StartedStrain(const GL::Level::CameraStrainDesc& desc)
    {
        std::unique_ptr<GL::Level::CameraStrainModifier> strain = GL::Level::CameraStrainModifier::Create(desc);
        EXPECT_NE(strain, nullptr);
        if (strain != nullptr)
        {
            strain->Tick();
        }
        return strain;
    }

    void TickFrames(GL::Level::CameraStrainModifier& strain, int frames)
    {
        for (int frame = 0; frame < frames; ++frame)
        {
            strain.Tick();
        }
    }
} // namespace

// 積んだフレームは発生の量。その後は 1 フレームごとの進みが小さくなり (届いた直後が一番速い)、
// 深まるフレーム数で最大に届いて保つ
TEST(CameraStrain, DeepensFastestOnArrivalAndHoldsAtThePeak)
{
    const GL::Level::CameraStrainDesc desc = StrainOf();
    const std::unique_ptr<GL::Level::CameraStrainModifier> strain = StartedStrain(desc);
    ASSERT_NE(strain, nullptr);
    EXPECT_FLOAT_EQ(strain->Strain(), desc.onsetStrain);

    float previous = strain->Strain();
    float previousStep = 1.0f;
    for (int frame = 1; frame <= desc.deepenFrames; ++frame)
    {
        strain->Tick();
        const float step = strain->Strain() - previous;
        EXPECT_GT(step, 0.0f) << "フレーム " << frame;
        EXPECT_LT(step, previousStep) << "フレーム " << frame;
        previous = strain->Strain();
        previousStep = step;
    }
    EXPECT_FLOAT_EQ(strain->Strain(), 1.0f);

    TickFrames(*strain, 4);
    EXPECT_FLOAT_EQ(strain->Strain(), 1.0f);
    EXPECT_FALSE(strain->IsFinished());
}

// 始めるまでのフレーム数の間は歪みが 0 で、位置も画角も動かさない。届いたフレームに発生の量になる
TEST(CameraStrain, StaysStillUntilTheForceArrives)
{
    GL::Level::CameraStrainDesc desc = StrainOf();
    desc.delayFrames = 3;
    desc.onsetStrain = 0.5f;
    desc.deepenFrames = 5;
    const std::unique_ptr<GL::Level::CameraStrainModifier> strain = StartedStrain(desc);
    ASSERT_NE(strain, nullptr);
    for (int frame = 0; frame < 3; ++frame)
    {
        EXPECT_FLOAT_EQ(strain->Strain(), 0.0f) << "フレーム " << frame;
        strain->Tick();
    }
    EXPECT_FLOAT_EQ(strain->Strain(), 0.5f);
    TickFrames(*strain, 5);
    EXPECT_FLOAT_EQ(strain->Strain(), 1.0f);
}

// 戻るフレーム数がある時は、最大で止まった後に、戻す頼みが無くても元へ戻る。積んだフレームから、
// 3 つのフレーム数の和だけ後のフレームに 0 へ戻り切る
TEST(CameraStrain, RestoresByItselfAfterHoldingAtThePeak)
{
    GL::Level::CameraStrainDesc desc = StrainOf();
    desc.deepenFrames = 9;
    desc.holdFrames = 3;
    desc.restoreFrames = 8;
    const std::unique_ptr<GL::Level::CameraStrainModifier> strain = StartedStrain(desc);
    ASSERT_NE(strain, nullptr);
    TickFrames(*strain, 9);
    EXPECT_FLOAT_EQ(strain->Strain(), 1.0f);
    TickFrames(*strain, 3);
    EXPECT_FLOAT_EQ(strain->Strain(), 1.0f);

    float previous = 1.0f;
    for (int frame = 13; frame < 20; ++frame)
    {
        strain->Tick();
        EXPECT_LT(strain->Strain(), previous) << "フレーム " << frame;
        EXPECT_GT(strain->Strain(), 0.0f) << "フレーム " << frame;
        previous = strain->Strain();
    }
    strain->Tick();
    EXPECT_FLOAT_EQ(strain->Strain(), 0.0f);
    EXPECT_FALSE(strain->IsFinished());
}

// 戻る途中の「最大まで進める」は、戻りかけた量から最大に届く
TEST(CameraStrain, RushDuringTheRestoreReachesThePeak)
{
    GL::Level::CameraStrainDesc desc = StrainOf();
    desc.deepenFrames = 9;
    desc.holdFrames = 3;
    desc.restoreFrames = 8;
    const std::unique_ptr<GL::Level::CameraStrainModifier> strain = StartedStrain(desc);
    ASSERT_NE(strain, nullptr);
    TickFrames(*strain, 17);
    const float restoring = strain->Strain();
    ASSERT_LT(restoring, 0.5f);
    ASSERT_GT(restoring, 0.0f);

    strain->RushToPeak(2);
    strain->Tick();
    EXPECT_GT(strain->Strain(), restoring);
    strain->Tick();
    EXPECT_FLOAT_EQ(strain->Strain(), 1.0f);
}

// 最大まで進める頼みは、頼んだ次のフレームから、その時の量から頼んだフレーム数で最大に届いて保つ
TEST(CameraStrain, RushReachesThePeakFromTheCurrentStrain)
{
    const std::unique_ptr<GL::Level::CameraStrainModifier> strain = StartedStrain(StrainOf());
    ASSERT_NE(strain, nullptr);
    TickFrames(*strain, 1);
    const float before = strain->Strain();
    ASSERT_LT(before, 0.5f);

    strain->RushToPeak(2);
    EXPECT_FLOAT_EQ(strain->Strain(), before);
    strain->Tick();
    EXPECT_GT(strain->Strain(), before);
    EXPECT_LT(strain->Strain(), 1.0f);
    strain->Tick();
    EXPECT_FLOAT_EQ(strain->Strain(), 1.0f);
    strain->Tick();
    EXPECT_FLOAT_EQ(strain->Strain(), 1.0f);
}

// 行き過ぎる戻しは、0 を越えて逆へ行き過ぎの割合だけ出てから、頼んだフレーム数で終わる
TEST(CameraStrain, SpringReleaseOvershootsPastZeroAndFinishes)
{
    const GL::Level::CameraStrainDesc desc = StrainOf();
    const std::unique_ptr<GL::Level::CameraStrainModifier> strain = StartedStrain(desc);
    ASSERT_NE(strain, nullptr);
    TickFrames(*strain, desc.deepenFrames);
    ASSERT_FLOAT_EQ(strain->Strain(), 1.0f);

    strain->Release(GL::Level::CameraStrainReleaseDesc{.overshootRatio = 0.4f, .periodFrames = 10, .frames = 20});
    strain->Tick();
    EXPECT_LT(strain->Strain(), 1.0f);
    float lowest = strain->Strain();
    for (int frame = 1; frame < 20; ++frame)
    {
        EXPECT_FALSE(strain->IsFinished()) << "フレーム " << frame;
        strain->Tick();
        lowest = std::min(lowest, strain->Strain());
    }
    // 1 往復が 10 フレームなので、半分の 5 フレーム目に逆の側の一番遠くへ出る
    EXPECT_NEAR(lowest, -0.4f, 1.0e-4f);
    EXPECT_TRUE(strain->IsFinished());
    EXPECT_FLOAT_EQ(strain->Strain(), 0.0f);
}

// 行き過ぎの割合が 0 の戻しは、0 を越えずに頼んだフレーム数で元へ戻る
TEST(CameraStrain, SmoothReleaseReturnsWithoutPassingZero)
{
    const GL::Level::CameraStrainDesc desc = StrainOf();
    const std::unique_ptr<GL::Level::CameraStrainModifier> strain = StartedStrain(desc);
    ASSERT_NE(strain, nullptr);
    TickFrames(*strain, desc.deepenFrames);

    strain->Release(GL::Level::CameraStrainReleaseDesc{.overshootRatio = 0.0f, .periodFrames = 0, .frames = 6});
    float previous = strain->Strain();
    for (int frame = 1; frame < 6; ++frame)
    {
        strain->Tick();
        EXPECT_LT(strain->Strain(), previous) << "フレーム " << frame;
        EXPECT_GT(strain->Strain(), 0.0f) << "フレーム " << frame;
        EXPECT_FALSE(strain->IsFinished());
        previous = strain->Strain();
    }
    strain->Tick();
    EXPECT_FLOAT_EQ(strain->Strain(), 0.0f);
    EXPECT_TRUE(strain->IsFinished());
}

// 戻す頼みが来ないまま長さを過ぎると終わる
TEST(CameraStrain, FinishesAtItsLengthWithoutARelease)
{
    GL::Level::CameraStrainDesc desc = StrainOf();
    desc.frames = 18;
    const std::unique_ptr<GL::Level::CameraStrainModifier> strain = StartedStrain(desc);
    ASSERT_NE(strain, nullptr);
    TickFrames(*strain, 17);
    EXPECT_FALSE(strain->IsFinished());
    strain->Tick();
    EXPECT_TRUE(strain->IsFinished());
    EXPECT_FLOAT_EQ(strain->Strain(), 0.0f);
}

// 最大の時は、位置と注視点が衝突点の向きへ押し込みの距離だけずれ、画角が広がる。視線の向きは変わらない
TEST(CameraStrain, PushesTowardTheContactAndWidensTheViewAtThePeak)
{
    const GL::Level::CameraStrainDesc desc = StrainOf();
    const std::unique_ptr<GL::Level::CameraStrainModifier> strain = StartedStrain(desc);
    ASSERT_NE(strain, nullptr);
    NS::CameraPose base;
    base.position = NS::Vector3{0.0f, 2.0f, -5.0f};
    base.target = NS::Vector3{0.0f, 1.0f, 0.0f};
    base.fovY = NS::Radians{1.0f};

    NS::CameraPose onset = base;
    strain->Modify(onset, NS::CameraAxes{});
    EXPECT_NEAR(onset.position.x, desc.pushMeters * desc.onsetStrain, 1.0e-5f);
    EXPECT_GT(onset.fovY.value, base.fovY.value);

    TickFrames(*strain, desc.deepenFrames);
    NS::CameraPose peak = base;
    strain->Modify(peak, NS::CameraAxes{});
    EXPECT_NEAR(peak.position.x, desc.pushMeters, 1.0e-5f);
    EXPECT_NEAR(peak.target.x, desc.pushMeters, 1.0e-5f);
    EXPECT_FLOAT_EQ(peak.position.y, base.position.y);
    EXPECT_FLOAT_EQ(peak.position.z, base.position.z);
    EXPECT_NEAR(std::tan(peak.fovY.value * 0.5f), std::tan(base.fovY.value * 0.5f) / desc.peakZoom, 1.0e-5f);
    EXPECT_GT(peak.fovY.value, onset.fovY.value);
}

// ばねで支えた体のずれは、急に掛かった歪みの量 (荷重) に遅れて付いていき、行き過ぎてから押し返して収まる
TEST(CameraStrain, SpringBodyLagsOvershootsAndPushesBack)
{
    GL::Level::CameraStrainDesc desc = StrainOf();
    desc.onsetStrain = 1.0f;
    desc.deepenFrames = 1;
    desc.frames = 200;
    desc.springPeriodFrames = 12;
    desc.springDamping = 0.3f;
    const std::unique_ptr<GL::Level::CameraStrainModifier> strain = StartedStrain(desc);
    ASSERT_NE(strain, nullptr);
    // 積んだフレームは、荷重が掛かっていても体はまだ動いていない
    EXPECT_FLOAT_EQ(strain->Strain(), 1.0f);
    EXPECT_FLOAT_EQ(strain->BodyOffset(), 0.0f);

    strain->Tick();
    const float first = strain->BodyOffset();
    EXPECT_GT(first, 0.0f);
    EXPECT_LT(first, 1.0f);
    float highest = first;
    int highestFrame = 1;
    for (int frame = 2; frame <= 60; ++frame)
    {
        strain->Tick();
        if (strain->BodyOffset() > highest)
        {
            highest = strain->BodyOffset();
            highestFrame = frame;
        }
    }
    // 荷重の 1 を越えて行き過ぎるのは、1 往復の半分の辺り。その後は押し返して 1 に収まる
    EXPECT_GT(highest, 1.1f);
    EXPECT_GE(highestFrame, 4);
    EXPECT_LE(highestFrame, 8);
    EXPECT_NEAR(strain->BodyOffset(), 1.0f, 0.02f);
}

// 荷重が抜けると、体は元を越えて逆へ弾き出されてから収まる。歪みの区間が終わっても、収まるまで効果は続く
TEST(CameraStrain, SpringBodyKeepsMovingAfterTheStrainEnds)
{
    GL::Level::CameraStrainDesc desc = StrainOf();
    desc.onsetStrain = 1.0f;
    desc.deepenFrames = 1;
    desc.springPeriodFrames = 12;
    desc.springDamping = 0.3f;
    const std::unique_ptr<GL::Level::CameraStrainModifier> strain = StartedStrain(desc);
    ASSERT_NE(strain, nullptr);
    TickFrames(*strain, 3);
    ASSERT_GT(strain->BodyOffset(), 0.3f);

    // 3 フレームで荷重を抜く。区間が終わったフレームも、体はまだ押された側に残っている
    strain->Release(GL::Level::CameraStrainReleaseDesc{.overshootRatio = 0.0f, .periodFrames = 0, .frames = 3});
    TickFrames(*strain, 3);
    EXPECT_FLOAT_EQ(strain->Strain(), 0.0f);
    EXPECT_FALSE(strain->IsFinished());
    float lowest = strain->BodyOffset();
    int frames = 0;
    while (!strain->IsFinished() && frames < 200)
    {
        strain->Tick();
        lowest = std::min(lowest, strain->BodyOffset());
        ++frames;
    }
    EXPECT_LT(lowest, -0.05f);
    EXPECT_TRUE(strain->IsFinished());
    EXPECT_NEAR(strain->BodyOffset(), 0.0f, 1.0e-3f);
    EXPECT_GT(frames, 10);
}

// 体のずれで、位置が面から離れる向きへ動いて沈み、視線が上へ回る。荷重が掛かっている間は視線が縦に震える
TEST(CameraStrain, SpringBodySinksAndTiltsTheView)
{
    GL::Level::CameraStrainDesc desc = StrainOf();
    desc.pushMeters = -1.0f;
    desc.peakZoom = 1.0f;
    desc.onsetStrain = 1.0f;
    desc.deepenFrames = 1;
    desc.frames = 200;
    desc.springPeriodFrames = 12;
    desc.springDamping = 1.0f;
    desc.sinkMeters = 0.5f;
    desc.tiltDegrees = 10.0f;
    const std::unique_ptr<GL::Level::CameraStrainModifier> strain = StartedStrain(desc);
    ASSERT_NE(strain, nullptr);
    TickFrames(*strain, 80);
    ASSERT_NEAR(strain->BodyOffset(), 1.0f, 1.0e-3f);

    NS::CameraPose base;
    base.position = NS::Vector3{0.0f, 2.0f, -5.0f};
    base.target = NS::Vector3{0.0f, 2.0f, 0.0f};
    base.fovY = NS::Radians{1.0f};
    NS::CameraPose pose = base;
    strain->Modify(pose, NS::CameraAxes{});
    // towardContact は +x。負の距離なので -x へ 1 m、上の軸の逆へ 0.5 m
    EXPECT_NEAR(pose.position.x, -1.0f, 1.0e-3f);
    EXPECT_NEAR(pose.position.y, base.position.y - 0.5f, 1.0e-3f);
    // 視線は 10 度上を向く。注視点までの距離は 5 m
    const float pitch = std::atan2(pose.target.y - pose.position.y, pose.target.z - pose.position.z);
    EXPECT_NEAR(pitch, NS::DegreesToRadians(10.0f), 1.0e-3f);
    EXPECT_FLOAT_EQ(pose.fovY.value, base.fovY.value);

    // 震えは 1 往復のフレーム数で視線の縦を行き来する。荷重が 1 の時の振れ幅が震えの角度
    desc.tiltDegrees = 0.0f;
    desc.sinkMeters = 0.0f;
    desc.tremorDegrees = 1.0f;
    desc.tremorPeriodFrames = 4;
    const std::unique_ptr<GL::Level::CameraStrainModifier> trembling = StartedStrain(desc);
    ASSERT_NE(trembling, nullptr);
    float highest = 0.0f;
    float lowest = 0.0f;
    for (int frame = 0; frame < 8; ++frame)
    {
        trembling->Tick();
        NS::CameraPose shaken = base;
        trembling->Modify(shaken, NS::CameraAxes{});
        const float angle = std::atan2(shaken.target.y - shaken.position.y, shaken.target.z - shaken.position.z);
        highest = std::max(highest, angle);
        lowest = std::min(lowest, angle);
    }
    EXPECT_NEAR(highest, NS::DegreesToRadians(1.0f), 1.0e-4f);
    EXPECT_NEAR(lowest, -NS::DegreesToRadians(1.0f), 1.0e-4f);
}

TEST(CameraStrain, BrokenSettingsAreRefused)
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    GL::Level::CameraStrainDesc desc = StrainOf();
    EXPECT_NE(GL::Level::CameraStrainModifier::Create(desc), nullptr);

    // ばねの 1 往復が短すぎると、1 フレームずつ進める式が発散する。減衰は 0〜1
    desc.springPeriodFrames = 6;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc.springPeriodFrames = 7;
    EXPECT_NE(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc.springDamping = 1.5f;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc = StrainOf();
    desc.springPeriodFrames = -1;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc = StrainOf();
    desc.tiltDegrees = nan;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc = StrainOf();

    desc.towardContact.x = nan;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc = StrainOf();
    desc.pushMeters = nan;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc = StrainOf();
    desc.peakZoom = 0.0f;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc = StrainOf();
    desc.onsetStrain = -0.1f;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc = StrainOf();
    desc.onsetStrain = 1.5f;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc = StrainOf();
    desc.deepenFrames = 0;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc = StrainOf();
    desc.delayFrames = -1;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc = StrainOf();
    desc.holdFrames = -1;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc = StrainOf();
    desc.restoreFrames = -1;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
    desc = StrainOf();
    desc.frames = 0;
    EXPECT_EQ(GL::Level::CameraStrainModifier::Create(desc), nullptr);
}
