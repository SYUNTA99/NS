#include "NSlib/CoreObject/SubObjs/BoxCollider.h"
#include "NSlib/CoreObject/SubObjs/CapsuleCollider.h"
#include "NSlib/CoreObject/SubObjs/MeshCollider.h"
#include "NSlib/CoreObject/SubObjs/SphereCollider.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/OBB.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/Phys/Capsule.h"
#include "NSlib/Phys/PhysicsSystem.h"
#include "TestLogCapture.h"

#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <string>
#include <vector>

// Collider のトリガー (Jolt に体を登録しない) と、自機のカプセルが当たり判定内に入ったかの問い合わせを縛る

namespace
{
    using NS::Matrix;
    using NS::Vector3;

    // 落下死の箱を置いた時と同じ大きさの拡縮に、向きと位置を足した世界行列
    Matrix ScaledWorld()
    {
        return Matrix::CreateScale(Vector3{1600.0f, 1.0f, 1600.0f}) * Matrix::CreateRotationY(NS::k_Pi / 6.0f) *
               Matrix::CreateTranslation(Vector3{10.0f, 5.0f, -20.0f});
    }

    // 自機の体と同じ向きの、上へ伸びるカプセル
    NS::Phys::Capsule UprightCapsule(const Vector3& center)
    {
        return NS::Phys::Capsule{.center = center, .axis = Vector3::UnitY, .halfHeight = 0.5f, .radius = 0.4f};
    }

    // 調べたカプセルと、その位置を選んだ理由
    struct ProbeCapsule
    {
        NS::Phys::Capsule capsule;
        std::string where;
    };

    // 世界の球。中心は世界行列で移したオフセット、半径は拡縮の一番大きい成分を掛けた物
    struct WorldSphere
    {
        Vector3 center;
        float radius = 0.0f;
    };

    WorldSphere MakeWorldSphere(const Matrix& world, const Vector3& offset, float radius)
    {
        const NS::AffineDecomposition parts = NS::DecomposeAffine(world);
        return {Vector3::Transform(offset, world), radius * NS::MaxAbsComponent(parts.scale)};
    }

    // 世界の箱。中心は世界行列で移したオフセット、半径は軸ごとに拡縮の絶対値を掛けた物
    NS::OBB MakeWorldBox(const Matrix& world, const Vector3& offset, const Vector3& half)
    {
        const NS::AffineDecomposition parts = NS::DecomposeAffine(world);
        const Vector3 scaled{half.x * std::abs(parts.scale.x), half.y * std::abs(parts.scale.y),
                             half.z * std::abs(parts.scale.z)};
        return NS::MakeOBB(Vector3::Transform(offset, world), parts.rotation, scaled);
    }

    // 球とカプセルの線分の距離が、2 つの半径の和以下なら重なる
    bool SphereTouchesCapsule(const WorldSphere& sphere, const NS::Phys::Capsule& capsule)
    {
        const NS::Phys::CapsuleSegment segment = NS::Phys::MakeCapsuleSegment(capsule);
        const float reach = sphere.radius + capsule.radius;
        return NS::SegmentSegmentDistanceSq(sphere.center, sphere.center, segment.a, segment.b) <= reach * reach;
    }

    // 箱とカプセルの線分の距離が、カプセルの半径以下なら重なる
    bool BoxTouchesCapsule(const NS::OBB& box, const NS::Phys::Capsule& capsule)
    {
        const NS::Phys::CapsuleSegment segment = NS::Phys::MakeCapsuleSegment(capsule);
        return NS::SegmentBoxDistanceSq(segment.a, segment.b, box) <= capsule.radius * capsule.radius;
    }

    // collider の答えが、Core の距離の関数で組んだ答えと全部同じかを確かめる
    void ExpectSameAnswer(const NS::Collider& collider,
                          const Matrix& world,
                          const std::vector<ProbeCapsule>& probes,
                          const std::function<bool(const NS::Phys::Capsule&)>& expected)
    {
        for (const ProbeCapsule& probe : probes)
        {
            EXPECT_EQ(collider.OverlapsCapsule(world, probe.capsule), expected(probe.capsule)) << probe.where;
        }
    }
} // namespace

// トリガーの球と箱は体を登録せず、トリガーでなければ登録する
TEST(ColliderTrigger, TriggerSphereAndBoxRegisterNoBody)
{
    NS::Scene scene;
    const Matrix world = ScaledWorld();

    NS::SphereCollider triggerSphere{0.85f};
    triggerSphere.SetIsTrigger(true);
    triggerSphere.SyncToPhysics(world, scene.Physics());
    EXPECT_TRUE(triggerSphere.BodyId().IsInvalid());

    NS::BoxCollider triggerBox{Vector3{0.625f, 15.0f, 0.625f}};
    triggerBox.SetIsTrigger(true);
    triggerBox.SyncToPhysics(world, scene.Physics());
    EXPECT_TRUE(triggerBox.BodyId().IsInvalid());

    NS::SphereCollider solidSphere{0.85f};
    EXPECT_FALSE(solidSphere.IsTrigger());
    solidSphere.SyncToPhysics(world, scene.Physics());
    EXPECT_FALSE(solidSphere.BodyId().IsInvalid());

    NS::BoxCollider solidBox{Vector3{0.625f, 15.0f, 0.625f}};
    EXPECT_FALSE(solidBox.IsTrigger());
    solidBox.SyncToPhysics(world, scene.Physics());
    EXPECT_FALSE(solidBox.BodyId().IsInvalid());
}

// 体を登録した後で同じ世界行列のままトリガーにすると、次の SyncToPhysics で体が消え、戻しても登録しない
TEST(ColliderTrigger, TurningTriggerOnRemovesTheRegisteredBody)
{
    NS::Scene scene;
    const Matrix world = ScaledWorld();
    NS::BoxCollider box{Vector3{0.625f, 15.0f, 0.625f}};
    box.SyncToPhysics(world, scene.Physics());
    ASSERT_FALSE(box.BodyId().IsInvalid());

    box.SetIsTrigger(true);
    box.SyncToPhysics(world, scene.Physics());
    EXPECT_TRUE(box.BodyId().IsInvalid());

    box.ReturnToPhysics(world, scene.Physics());
    EXPECT_TRUE(box.BodyId().IsInvalid());
}

// 欄「トリガー」は球と箱の反映する欄に並び、.actor の値で切り替わる
TEST(ColliderTrigger, TriggerFieldIsReadFromJson)
{
    EXPECT_NE(NS::FindField(NS::SphereCollider::StaticReflection(), "トリガー"), nullptr);
    EXPECT_NE(NS::FindField(NS::BoxCollider::StaticReflection(), "トリガー"), nullptr);

    NS::SphereCollider sphere;
    EXPECT_EQ(NS::ApplyJsonFields(&sphere, nlohmann::json{{"トリガー", true}}), 0u);
    EXPECT_TRUE(sphere.IsTrigger());

    NS::BoxCollider box;
    EXPECT_EQ(NS::ApplyJsonFields(&box, nlohmann::json{{"トリガー", true}}), 0u);
    EXPECT_TRUE(box.IsTrigger());
}

// 当たり判定内に入ったかの答えを持たない形 (メッシュ) は、ERROR を出して偽を返し、欄「トリガー」を持たない
// メッシュの面だけでは中に入りきったかを答えられないので、Unity の凸でないメッシュと同じくトリガーにしない
TEST(ColliderTrigger, MeshColliderAnswersNoOverlap)
{
    EXPECT_EQ(NS::FindField(NS::MeshCollider::StaticReflection(), "トリガー"), nullptr);

    const TestLogCapture log;
    const NS::MeshCollider meshCollider;
    EXPECT_FALSE(meshCollider.OverlapsCapsule(Matrix::Identity, UprightCapsule(Vector3{0.0f, 0.0f, 0.0f})));
    EXPECT_EQ(log.ErrorCount(), 1);
}

// トリガーのカプセルは体を登録せず、欄「トリガー」が .actor の値で切り替わる
TEST(ColliderTrigger, TriggerCapsuleRegistersNoBodyAndReadsTheField)
{
    EXPECT_NE(NS::FindField(NS::CapsuleCollider::StaticReflection(), "トリガー"), nullptr);

    NS::Scene scene;
    NS::CapsuleCollider capsule{0.4f, 0.5f};
    EXPECT_EQ(NS::ApplyJsonFields(&capsule, nlohmann::json{{"トリガー", true}}), 0u);
    EXPECT_TRUE(capsule.IsTrigger());
    capsule.SyncToPhysics(ScaledWorld(), scene.Physics());
    EXPECT_TRUE(capsule.BodyId().IsInvalid());
}

// カプセルの答えは、回して拡縮した世界のカプセルの芯の線分と自機の芯の線分の距離が、半径の和以下かと同じ
TEST(ColliderTrigger, CapsuleOverlapMatchesTheSegmentDistance)
{
    const Matrix world = Matrix::CreateScale(Vector3{2.0f, 3.0f, 2.0f}) * Matrix::CreateRotationY(NS::k_Pi / 6.0f) *
                         Matrix::CreateTranslation(Vector3{10.0f, 5.0f, -20.0f});
    const Vector3 offset{0.0f, 0.5f, 0.0f};

    NS::CapsuleCollider collider{0.3f, 0.6f};
    collider.SetCenterOffset(offset);
    // 寝かせて、芯を横へ伸ばす
    collider.SetRotationEulerDegrees(Vector3{0.0f, 0.0f, 90.0f});

    const NS::Phys::Capsule shape = collider.WorldCapsule(world);
    const NS::Phys::CapsuleSegment shapeSegment = NS::Phys::MakeCapsuleSegment(shape);
    // 芯と上の向きの両方に直交する向きへ離すと、離した長さがそのまま 2 本の芯の距離になる
    Vector3 side = shape.axis.Cross(Vector3::UnitY);
    side.Normalize();
    const float touching = shape.radius + 0.4f;
    const std::vector<ProbeCapsule> probes{
        {UprightCapsule(shape.center), "中心"},
        {UprightCapsule(shapeSegment.b), "芯の端"},
        {UprightCapsule(shape.center + side * (touching - 0.01f)), "横の境目の内側"},
        {UprightCapsule(shape.center + side * (touching + 0.01f)), "横の境目の外側"},
        {UprightCapsule(shape.center + side * (touching * 2.0f)), "外"},
    };
    ExpectSameAnswer(collider, world, probes, [&shapeSegment, &shape](const NS::Phys::Capsule& capsule) {
        const NS::Phys::CapsuleSegment segment = NS::Phys::MakeCapsuleSegment(capsule);
        const float reach = shape.radius + capsule.radius;
        return NS::SegmentSegmentDistanceSq(shapeSegment.a, shapeSegment.b, segment.a, segment.b) <= reach * reach;
    });

    EXPECT_TRUE(collider.OverlapsCapsule(world, probes[0].capsule));
    EXPECT_TRUE(collider.OverlapsCapsule(world, probes[1].capsule));
    EXPECT_TRUE(collider.OverlapsCapsule(world, probes[2].capsule));
    EXPECT_FALSE(collider.OverlapsCapsule(world, probes[3].capsule));
    EXPECT_FALSE(collider.OverlapsCapsule(world, probes[4].capsule));
}

// 球の答えは、ゴールの形 (半径 0.85・中心 (0, 0.3, 0)) に拡縮の一番大きい成分を掛け、線分どうしの距離で解いた答えと同じ
TEST(ColliderTrigger, SphereOverlapMatchesTheSegmentDistance)
{
    const Matrix world = ScaledWorld();
    const Vector3 offset{0.0f, 0.3f, 0.0f};

    NS::SphereCollider sphere{0.85f};
    sphere.SetCenterOffset(offset);

    const WorldSphere shape = MakeWorldSphere(world, offset, 0.85f);
    const float touching = shape.radius + 0.4f;
    const std::vector<ProbeCapsule> probes{
        {UprightCapsule(shape.center), "中心"},
        {UprightCapsule(shape.center + Vector3{touching, 0.0f, 0.0f}), "横の境目"},
        {UprightCapsule(shape.center + Vector3{touching - 0.01f, 0.0f, 0.0f}), "横の境目の内側"},
        {UprightCapsule(shape.center + Vector3{touching + 0.01f, 0.0f, 0.0f}), "横の境目の外側"},
        {UprightCapsule(shape.center + Vector3{0.0f, touching + 0.5f, 0.0f}), "上の境目"},
        {UprightCapsule(shape.center + Vector3{touching * 2.0f, 0.0f, 0.0f}), "外"},
    };
    ExpectSameAnswer(sphere, world, probes,
                     [&shape](const NS::Phys::Capsule& capsule) { return SphereTouchesCapsule(shape, capsule); });

    EXPECT_TRUE(sphere.OverlapsCapsule(world, probes[0].capsule));
    EXPECT_TRUE(sphere.OverlapsCapsule(world, probes[2].capsule));
    EXPECT_FALSE(sphere.OverlapsCapsule(world, probes[3].capsule));
    EXPECT_FALSE(sphere.OverlapsCapsule(world, probes[5].capsule));
}

// 箱の答えは、水の形 (半径 (0.625, 15, 0.625)・中心 (0, -10, 0)) に軸ごとの拡縮を掛け、線分と箱の距離で解いた答えと同じ
TEST(ColliderTrigger, BoxOverlapMatchesTheSegmentDistance)
{
    const Matrix world = ScaledWorld();
    const Vector3 half{0.625f, 15.0f, 0.625f};
    const Vector3 offset{0.0f, -10.0f, 0.0f};

    NS::BoxCollider box{half};
    box.SetCenterOffset(offset);

    const NS::OBB shape = MakeWorldBox(world, offset, half);
    const float besideX = shape.halfExtentX + 0.4f;
    // 上の面に、カプセルの下の半球が触れる高さ
    const float aboveY = shape.halfExtentY + 0.4f + 0.5f;
    const std::vector<ProbeCapsule> probes{
        {UprightCapsule(shape.center), "中心"},
        {UprightCapsule(shape.center + shape.axisX * besideX), "横の境目"},
        {UprightCapsule(shape.center + shape.axisX * (besideX - 0.01f)), "横の境目の内側"},
        {UprightCapsule(shape.center + shape.axisX * (besideX + 0.01f)), "横の境目の外側"},
        {UprightCapsule(shape.center + shape.axisY * aboveY), "上の境目"},
        {UprightCapsule(shape.center + shape.axisY * (aboveY + 0.01f)), "上の境目の外側"},
        {UprightCapsule(shape.center + shape.axisX * (besideX * 2.0f)), "外"},
    };
    ExpectSameAnswer(box, world, probes,
                     [&shape](const NS::Phys::Capsule& capsule) { return BoxTouchesCapsule(shape, capsule); });

    EXPECT_TRUE(box.OverlapsCapsule(world, probes[0].capsule));
    EXPECT_TRUE(box.OverlapsCapsule(world, probes[2].capsule));
    EXPECT_FALSE(box.OverlapsCapsule(world, probes[3].capsule));
    EXPECT_FALSE(box.OverlapsCapsule(world, probes[5].capsule));
    EXPECT_FALSE(box.OverlapsCapsule(world, probes[6].capsule));
}
