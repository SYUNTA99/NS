#include "NSlib/Core/Math.h"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <type_traits>

static_assert(!std::is_base_of_v<NS::Float2, NS::Vector2>);
static_assert(!std::is_base_of_v<NS::Float3, NS::Vector3>);
static_assert(!std::is_base_of_v<NS::Float4, NS::Vector4>);
static_assert(!std::is_base_of_v<NS::Float4, NS::Quaternion>);
static_assert(!std::is_base_of_v<NS::Float4x4, NS::Matrix>);
static_assert(std::is_aggregate_v<NS::Float2> && std::is_aggregate_v<NS::Float3> &&
              std::is_aggregate_v<NS::Float4> && std::is_aggregate_v<NS::Float4x4>);

TEST(Math, FloatStorageRoundTripsVectorComponents)
{
    const NS::Float2 uv{0.25f, 0.75f};
    const NS::Float3 point{1.0f, 2.0f, 3.0f};
    const NS::Float4 color{0.1f, 0.2f, 0.3f, 1.0f};
    EXPECT_EQ(NS::Vector2{NS::Vector2{uv}.ToFloat2()}, (NS::Vector2{0.25f, 0.75f}));
    EXPECT_EQ(NS::Vector3{NS::Vector3{point}.ToFloat3()}, (NS::Vector3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(NS::Vector4{NS::Vector4{color}.ToFloat4()}, (NS::Vector4{0.1f, 0.2f, 0.3f, 1.0f}));
}

TEST(Math, ViewAndProjectionUsePositiveZForward)
{
    const NS::Matrix view = NS::Matrix::CreateLookAt(NS::Vector3::Zero, NS::Vector3::Forward, NS::Vector3::Up);
    EXPECT_EQ(view, NS::Matrix::Identity);

    const NS::Matrix projection = NS::Matrix::CreatePerspectiveFieldOfView(NS::k_Pi * 0.5f, 1.0f, 1.0f, 10.0f);
    const NS::Vector3 nearPoint = NS::Vector3::Transform({1.0f, 0.0f, 1.0f}, view * projection);
    const NS::Vector3 farPoint = NS::Vector3::Transform({0.0f, 0.0f, 10.0f}, view * projection);
    EXPECT_NEAR(nearPoint.x, 1.0f, 1.0e-6f);
    EXPECT_NEAR(nearPoint.z, 0.0f, 1.0e-6f);
    EXPECT_NEAR(farPoint.z, 1.0f, 1.0e-6f);
}

TEST(Math, TransformAndStorageKeepRowVectorComposition)
{
    const NS::Quaternion rotation = NS::Quaternion::CreateFromAxisAngle(NS::Vector3::Up, NS::k_Pi * 0.5f);
    const NS::Matrix world = NS::Matrix::CreateScale(2.0f) * NS::Matrix::CreateFromQuaternion(rotation) *
                             NS::Matrix::CreateTranslation(3.0f, 4.0f, 5.0f);
    const NS::Matrix restored{world.ToFloat4x4()};
    EXPECT_EQ(restored, world);
    const NS::Vector3 point = NS::Vector3::Transform(NS::Vector3::Forward, restored);
    EXPECT_NEAR(point.x, 5.0f, 1.0e-6f);
    EXPECT_NEAR(point.y, 4.0f, 1.0e-6f);
    EXPECT_NEAR(point.z, 5.0f, 1.0e-6f);
}

// Math.h の関数が、成立条件を満たさない値に正しい答えのような値を返さない事を縛る

namespace
{
    constexpr float k_NaN = std::numeric_limits<float>::quiet_NaN();
    constexpr float k_Infinity = std::numeric_limits<float>::infinity();
}

// 非数の成分は長さの 2 乗の比べを素通りするので、向きにせずに偽を返す
TEST(TryNormalizeHorizontal, RejectsNaNComponent)
{
    NS::Vector3 direction{};
    EXPECT_FALSE(NS::TryNormalizeHorizontal(NS::Vector3{k_NaN, 0.0f, 1.0f}, direction));
}

TEST(TryNormalizeHorizontal, RejectsInfiniteComponent)
{
    NS::Vector3 direction{};
    EXPECT_FALSE(NS::TryNormalizeHorizontal(NS::Vector3{1.0f, 0.0f, k_Infinity}, direction));
}

// 長さの 2 乗は float に収まらなくても、長さが収まるなら向きはある
TEST(TryNormalizeHorizontal, NormalizesComponentsWhoseSquareOverflows)
{
    NS::Vector3 direction{};
    ASSERT_TRUE(NS::TryNormalizeHorizontal(NS::Vector3{1.0e30f, 5.0f, 1.0e30f}, direction));
    const float diagonal = std::sqrt(0.5f);
    EXPECT_NEAR(direction.x, diagonal, 1.0e-6f);
    EXPECT_EQ(direction.y, 0.0f);
    EXPECT_NEAR(direction.z, diagonal, 1.0e-6f);
}

// 成分は有限でも、長さそのものが float に収まらなければ向きを出せない
TEST(TryNormalizeHorizontal, RejectsLengthBeyondFloat)
{
    NS::Vector3 direction{};
    EXPECT_FALSE(NS::TryNormalizeHorizontal(NS::Vector3{3.0e38f, 0.0f, 3.0e38f}, direction));
}
