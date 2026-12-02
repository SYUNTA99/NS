#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"

#include <Windows.h>
#include <gtest/gtest.h>

TEST(NSlibLink, UnreferencedActorsRemainRegistered)
{
    const NS::TypeRegistry::Entry* entry = NS::TypeRegistry::Get().Find("LightActor");
    ASSERT_NE(entry, nullptr);
    EXPECT_NE(entry->create, nullptr);
}

TEST(NSlibLink, MathIsAvailableFromCoreDll)
{
    ASSERT_NE(::GetModuleHandleW(L"NSCore.dll"), nullptr);
    NS::Vector3 direction{0.0f, 0.0f, 3.0f};
    direction.Normalize();
    EXPECT_EQ(direction, NS::Vector3::Forward);
}
