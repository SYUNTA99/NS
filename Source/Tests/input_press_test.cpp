#include "NSlib/Core/Windows/Input.h"

#include <gtest/gtest.h>

// 機器が押した瞬間を持ち、Input::Update か手放しで下ろす事を縛る

namespace
{
    void TapKey(NS::OS::Key key)
    {
        NS::OS::Input& input = NS::OS::Input::Get();
        input.Keyboard().OnKeyDown(key);
        input.Keyboard().OnKeyUp(key);
    }
}

// 押した瞬間は、読む物がいくつあっても次の Input::Update の前まで真で、Update の後は偽になる
TEST(InputPress, EveryReaderSeesThePressUntilTheNextUpdate)
{
    NS::OS::Input& input = NS::OS::Input::Get();
    input.Keyboard().ClearState();
    input.Mouse().ClearState();
    input.Keyboard().OnKeyDown(NS::OS::Key::J);
    input.Mouse().OnButtonDown(NS::OS::MouseButton::X1);
    for (int reader = 0; reader < 2; ++reader)
    {
        EXPECT_TRUE(input.Keyboard().WasPressed(NS::OS::Key::J));
        EXPECT_TRUE(input.Mouse().WasPressed(NS::OS::MouseButton::X1));
    }

    input.Update();
    EXPECT_FALSE(input.Keyboard().WasPressed(NS::OS::Key::J));
    EXPECT_FALSE(input.Mouse().WasPressed(NS::OS::MouseButton::X1));
    EXPECT_TRUE(input.Keyboard().IsHeld(NS::OS::Key::J));
    EXPECT_TRUE(input.Mouse().IsHeld(NS::OS::MouseButton::X1));
    input.Keyboard().ClearState();
    input.Mouse().ClearState();
}

// 押したままの OS の繰り返しは押した瞬間にならず、離してから押し直すとなる
TEST(InputPress, KeyRepeatIsNotAPress)
{
    NS::OS::Input& input = NS::OS::Input::Get();
    input.Keyboard().ClearState();
    input.Keyboard().OnKeyDown(NS::OS::Key::J);
    input.Update();
    input.Keyboard().OnKeyDown(NS::OS::Key::J);
    EXPECT_FALSE(input.Keyboard().WasPressed(NS::OS::Key::J));

    input.Keyboard().OnKeyUp(NS::OS::Key::J);
    input.Keyboard().OnKeyDown(NS::OS::Key::J);
    EXPECT_TRUE(input.Keyboard().WasPressed(NS::OS::Key::J));
    input.Keyboard().ClearState();
}

// 1 つの固定ステップの中で押して離した物も、押した瞬間として残る
TEST(InputPress, PressReleasedWithinTheStepIsStillPressed)
{
    NS::OS::Input& input = NS::OS::Input::Get();
    input.Keyboard().ClearState();
    TapKey(NS::OS::Key::K);
    EXPECT_TRUE(input.Keyboard().WasPressed(NS::OS::Key::K));
    EXPECT_FALSE(input.Keyboard().IsHeld(NS::OS::Key::K));
    input.Update();
    EXPECT_FALSE(input.Keyboard().WasPressed(NS::OS::Key::K));
}

// 手放しは、押している間と押した瞬間の両方を下ろす
TEST(InputPress, ClearStateDropsThePress)
{
    NS::OS::Keyboard keyboard;
    keyboard.OnKeyDown(NS::OS::Key::L);
    keyboard.ClearState();
    EXPECT_FALSE(keyboard.WasPressed(NS::OS::Key::L));
    EXPECT_FALSE(keyboard.IsHeld(NS::OS::Key::L));

    NS::OS::Mouse mouse;
    mouse.OnButtonDown(NS::OS::MouseButton::Middle);
    mouse.ClearState();
    EXPECT_FALSE(mouse.WasPressed(NS::OS::MouseButton::Middle));
    EXPECT_FALSE(mouse.IsHeld(NS::OS::MouseButton::Middle));
}

TEST(InputPress, FirstAndLastValuesArePressed)
{
    NS::OS::Keyboard keyboard;
    for (const NS::OS::Key key : {NS::OS::Key::A, NS::OS::Key::F12})
    {
        keyboard.OnKeyDown(key);
        EXPECT_TRUE(keyboard.IsHeld(key));
        EXPECT_TRUE(keyboard.WasPressed(key));
    }

    NS::OS::Mouse mouse;
    for (const NS::OS::MouseButton button : {NS::OS::MouseButton::Left, NS::OS::MouseButton::X2})
    {
        mouse.OnButtonDown(button);
        EXPECT_TRUE(mouse.IsHeld(button));
        EXPECT_TRUE(mouse.WasPressed(button));
    }
}

// Key::Unknown と範囲の外の値は押しても記録されず、読んでも押していない扱いになる
TEST(InputPress, UnknownKeyAndOutOfRangeValuesAreNotPressed)
{
    NS::OS::Keyboard keyboard;
    for (const NS::OS::Key key : {NS::OS::Key::Unknown, NS::OS::Key::Count, static_cast<NS::OS::Key>(-1)})
    {
        keyboard.OnKeyDown(key);
        EXPECT_FALSE(keyboard.IsHeld(key));
        EXPECT_FALSE(keyboard.WasPressed(key));
        keyboard.OnKeyUp(key);
    }

    NS::OS::Mouse mouse;
    mouse.OnButtonDown(NS::OS::MouseButton::Count);
    EXPECT_FALSE(mouse.IsHeld(NS::OS::MouseButton::Count));
    EXPECT_FALSE(mouse.WasPressed(NS::OS::MouseButton::Count));
    mouse.OnButtonUp(NS::OS::MouseButton::Count);

    const NS::OS::Gamepad gamepad;
    EXPECT_FALSE(gamepad.WasPressed(NS::OS::GamepadButton::Count));
    EXPECT_FALSE(gamepad.WasPressed(NS::OS::GamepadTrigger::Count));
}
