#include "NSlib/CoreObject/ClassObjs/BoxCollider.h"
#include "NSlib/CoreObject/ClassObjs/CapsuleCollider.h"
#include "NSlib/CoreObject/ClassObjs/HitSensor.h"
#include "NSlib/CoreObject/ClassObjs/SphereCollider.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/Phys/Capsule.h"
#include "NSlib/Phys/PhysicsSystem.h"
#include "TestLogCapture.h"

#include <gtest/gtest.h>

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

    // collider の答えが、同じ形のセンサーで今の重なりの式を解いた答えと全部同じかを確かめる
    void ExpectSameAnswerAsSensor(const NS::Collider& collider,
                                  const NS::HitSensor& sensor,
                                  const Matrix& world,
                                  const std::vector<ProbeCapsule>& probes)
    {
        const NS::SensorVolume sensorVolume = sensor.WorldVolume(world);
        for (const ProbeCapsule& probe : probes)
        {
            const bool expected = NS::VolumesOverlap(sensorVolume, NS::SensorVolume::Capsule(probe.capsule));
            EXPECT_EQ(collider.OverlapsCapsule(world, probe.capsule), expected) << probe.where;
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

// 当たり判定内に入ったかの答えを持たない形は、ERROR を出して偽を返す
TEST(ColliderTrigger, CapsuleColliderAnswersNoOverlap)
{
    const TestLogCapture log;
    const NS::CapsuleCollider capsuleCollider;
    EXPECT_FALSE(capsuleCollider.OverlapsCapsule(Matrix::Identity, UprightCapsule(Vector3{0.0f, 0.0f, 0.0f})));
    EXPECT_EQ(log.ErrorCount(), 1);
}

// 球の答えは、ゴールのセンサーの形 (半径 0.85・中心 (0, 0.3, 0)) で重なりの式を解いた答えと同じ
TEST(ColliderTrigger, SphereOverlapMatchesTheSensorAnswer)
{
    const Matrix world = ScaledWorld();
    const Vector3 offset{0.0f, 0.3f, 0.0f};

    NS::SphereCollider sphere{0.85f};
    sphere.SetCenterOffset(offset);
    NS::ShapeHitSensor sensor{nullptr, "Body", 0, NS::HitSensorShape::Sphere};
    sensor.SetSphere(0.85f);
    sensor.SetCenterOffset(offset);

    const NS::SensorVolume volume = sensor.WorldVolume(world);
    const float touching = volume.radius + 0.4f;
    const std::vector<ProbeCapsule> probes{
        {UprightCapsule(volume.a), "中心"},
        {UprightCapsule(volume.a + Vector3{touching, 0.0f, 0.0f}), "横の境目"},
        {UprightCapsule(volume.a + Vector3{touching - 0.01f, 0.0f, 0.0f}), "横の境目の内側"},
        {UprightCapsule(volume.a + Vector3{touching + 0.01f, 0.0f, 0.0f}), "横の境目の外側"},
        {UprightCapsule(volume.a + Vector3{0.0f, touching + 0.5f, 0.0f}), "上の境目"},
        {UprightCapsule(volume.a + Vector3{touching * 2.0f, 0.0f, 0.0f}), "外"},
    };
    ExpectSameAnswerAsSensor(sphere, sensor, world, probes);

    EXPECT_TRUE(sphere.OverlapsCapsule(world, probes[0].capsule));
    EXPECT_FALSE(sphere.OverlapsCapsule(world, probes[5].capsule));
}

// 箱の答えは、落下死のセンサーの形 (半径 (0.625, 15, 0.625)・中心 (0, -10, 0)) で重なりの式を解いた答えと同じ
TEST(ColliderTrigger, BoxOverlapMatchesTheSensorAnswer)
{
    const Matrix world = ScaledWorld();
    const Vector3 half{0.625f, 15.0f, 0.625f};
    const Vector3 offset{0.0f, -10.0f, 0.0f};

    NS::BoxCollider box{half};
    box.SetCenterOffset(offset);
    NS::ShapeHitSensor sensor{nullptr, "Body", 0, NS::HitSensorShape::Box};
    sensor.SetBox(half);
    sensor.SetCenterOffset(offset);

    const NS::OBB shape = sensor.WorldVolume(world).box;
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
    ExpectSameAnswerAsSensor(box, sensor, world, probes);

    EXPECT_TRUE(box.OverlapsCapsule(world, probes[0].capsule));
    EXPECT_FALSE(box.OverlapsCapsule(world, probes[6].capsule));
}
