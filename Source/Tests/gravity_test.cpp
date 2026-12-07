#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/Phys/PhysicsSystem.h"

#include <gtest/gtest.h>

TEST(Gravity, DefaultsToDown)
{
    EXPECT_EQ(NS::Phys::GRAVITY_DIRECTION, (NS::Vector3{0.0f, -1.0f, 0.0f}));
    NS::Vector3 velocity{1.0f, 2.0f, 3.0f};
    NS::Phys::AddGravity(velocity, 25.0f, 0.5f);
    EXPECT_EQ(velocity, (NS::Vector3{1.0f, -10.5f, 3.0f}));
}

TEST(Gravity, SceneFileCannotTurnGravity)
{
    nlohmann::json doc = NS::MakeSceneJson();
    doc["environment"]["gravityDirection"] = nlohmann::json::array({1.0f, 0.0f, 0.0f});
    NS::Scene scene;
    scene.ResetFromJson(doc);
    EXPECT_FALSE(scene.ToJson()["environment"].contains("gravityDirection"));
}
