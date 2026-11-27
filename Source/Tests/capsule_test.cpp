#include "NSlib/Core/Math.h"
#include "NSlib/Core/OBB.h"
#include "NSlib/Phys/Capsule.h"

#include <gtest/gtest.h>

// 拡縮と向きからカプセルの世界の寸法を作る式と、カプセルの線分で重なりを調べる距離の式を縛る

namespace
{
    using NS::Vector3;
} // namespace

TEST(MakeScaledCapsule, RadiusTakesTheLargerSideScale)
{
    const NS::Quaternion turned = NS::Quaternion::CreateFromYawPitchRoll(0.0f, 0.0f, NS::k_Pi * 0.5f);
    const NS::Phys::Capsule capsule =
        NS::Phys::MakeScaledCapsule(Vector3{1.0f, 2.0f, 3.0f}, turned, Vector3{-2.0f, 3.0f, 0.5f}, 0.5f, 1.0f);
    EXPECT_FLOAT_EQ(capsule.center.y, 2.0f);
    EXPECT_FLOAT_EQ(capsule.halfHeight, 3.0f);
    EXPECT_FLOAT_EQ(capsule.radius, 1.0f);
    EXPECT_NEAR(capsule.axis.x, -1.0f, 1e-5f);

    const NS::Phys::Capsule deeper = NS::Phys::MakeScaledCapsule(
        Vector3{0.0f, 0.0f, 0.0f}, NS::Quaternion::Identity, Vector3{0.5f, 3.0f, -2.0f}, 0.5f, 1.0f);
    EXPECT_FLOAT_EQ(deeper.radius, 1.0f);
}

// 2 つの球は、中心の距離が半径の和以下で重なる (長さ 0 の線分どうしの距離)
TEST(SegmentDistance, SpheresTouchAtSumOfRadii)
{
    const Vector3 a{0.0f, 0.0f, 0.0f};
    const Vector3 touching{1.5f, 0.0f, 0.0f};
    const Vector3 apart{1.6f, 0.0f, 0.0f};
    const float reach = 1.0f + 0.5f;
    EXPECT_LE(NS::SegmentSegmentDistanceSq(a, a, touching, touching), reach * reach);
    EXPECT_GT(NS::SegmentSegmentDistanceSq(a, a, apart, apart), reach * reach);
}

// 縦に伸びたカプセルは、中心から離れた高さの球にも触れる
TEST(SegmentDistance, CapsuleUsesItsSegment)
{
    const NS::Phys::CapsuleSegment segment = NS::Phys::MakeCapsuleSegment(NS::Phys::Capsule{
        .center = Vector3{0.0f, 0.0f, 0.0f}, .axis = Vector3::UnitY, .halfHeight = 2.0f, .radius = 0.5f});
    const Vector3 beside{0.8f, 1.9f, 0.0f};
    const Vector3 above{0.8f, 3.0f, 0.0f};
    EXPECT_LE(NS::SegmentSegmentDistanceSq(segment.a, segment.b, beside, beside), (0.5f + 0.4f) * (0.5f + 0.4f));
    EXPECT_GT(NS::SegmentSegmentDistanceSq(segment.a, segment.b, above, above), (0.5f + 0.2f) * (0.5f + 0.2f));
}

// 箱と球・カプセルは、線分と箱の距離が球・カプセルの半径以下で重なる
TEST(SegmentDistance, BoxAgainstSphereAndCapsule)
{
    const NS::OBB box =
        NS::MakeOBB(Vector3{0.0f, 0.0f, 0.0f}, NS::Quaternion::Identity, Vector3{10.0f, 1.0f, 10.0f});
    const Vector3 touching{3.0f, 1.4f, 3.0f};
    const Vector3 apart{3.0f, 1.6f, 3.0f};
    EXPECT_LE(NS::SegmentBoxDistanceSq(touching, touching, box), 0.5f * 0.5f);
    EXPECT_GT(NS::SegmentBoxDistanceSq(apart, apart, box), 0.5f * 0.5f);

    const NS::Phys::CapsuleSegment segment = NS::Phys::MakeCapsuleSegment(NS::Phys::Capsule{
        .center = Vector3{0.0f, 2.2f, 0.0f}, .axis = Vector3::UnitY, .halfHeight = 0.5f, .radius = 0.8f});
    EXPECT_LE(NS::SegmentBoxDistanceSq(segment.a, segment.b, box), 0.8f * 0.8f);
}
