#include "NSlib/Core/Windows/Input.h"

#include <gtest/gtest.h>

// 機器が押した瞬間を持ち、Input::Update か手放しで下ろす事を縛る

namespace
{
    void TapKey(NS::Key key)
    {
        NS::Input& input = NS::Input::Get();
        input.Keyboard().OnKeyDown(key);
        input.Keyboard().OnKeyUp(key);
    }
}

// 押した瞬間は、読む物がいくつあっても次の Input::Update の前まで真で、Update の後は偽になる
TEST(InputPress, EveryReaderSeesThePressUntilTheNextUpdate)
{
    NS::Input& input = NS::Input::Get();
    input.Keyboard().ClearState();
    input.Mouse().ClearState();
    input.Keyboard().OnKeyDown(NS::Key::J);
    input.Mouse().OnButtonDown(NS::MouseButton::X1);
    for (int reader = 0; reader < 2; ++reader)
    {
        EXPECT_TRUE(input.Keyboard().WasPressed(NS::Key::J));
        EXPECT_TRUE(input.Mouse().WasPressed(NS::MouseButton::X1));
    }

    input.Update();
    EXPECT_FALSE(input.Keyboard().WasPressed(NS::Key::J));
    EXPECT_FALSE(input.Mouse().WasPressed(NS::MouseButton::X1));
    EXPECT_TRUE(input.Keyboard().IsHeld(NS::Key::J));
    EXPECT_TRUE(input.Mouse().IsHeld(NS::MouseButton::X1));
    input.Keyboard().ClearState();
    input.Mouse().ClearState();
}

// 押したままの OS の繰り返しは押した瞬間にならず、離してから押し直すとなる
TEST(InputPress, KeyRepeatIsNotAPress)
{
    NS::Input& input = NS::Input::Get();
    input.Keyboard().ClearState();
    input.Keyboard().OnKeyDown(NS::Key::J);
    input.Update();
    input.Keyboard().OnKeyDown(NS::Key::J);
    EXPECT_FALSE(input.Keyboard().WasPressed(NS::Key::J));

    input.Keyboard().OnKeyUp(NS::Key::J);
    input.Keyboard().OnKeyDown(NS::Key::J);
    EXPECT_TRUE(input.Keyboard().WasPressed(NS::Key::J));
    input.Keyboard().ClearState();
}

// 1 つの固定ステップの中で押して離した物も、押した瞬間として残る
TEST(InputPress, PressReleasedWithinTheStepIsStillPressed)
{
    NS::Input& input = NS::Input::Get();
    input.Keyboard().ClearState();
    TapKey(NS::Key::K);
    EXPECT_TRUE(input.Keyboard().WasPressed(NS::Key::K));
    EXPECT_FALSE(input.Keyboard().IsHeld(NS::Key::K));
    input.Update();
    EXPECT_FALSE(input.Keyboard().WasPressed(NS::Key::K));
}

// 手放しは、押している間と押した瞬間の両方を下ろす
TEST(InputPress, ClearStateDropsThePress)
{
    NS::Keyboard keyboard;
    keyboard.OnKeyDown(NS::Key::L);
    keyboard.ClearState();
    EXPECT_FALSE(keyboard.WasPressed(NS::Key::L));
    EXPECT_FALSE(keyboard.IsHeld(NS::Key::L));

    NS::Mouse mouse;
    mouse.OnButtonDown(NS::MouseButton::Middle);
    mouse.ClearState();
    EXPECT_FALSE(mouse.WasPressed(NS::MouseButton::Middle));
    EXPECT_FALSE(mouse.IsHeld(NS::MouseButton::Middle));
}

TEST(InputPress, FirstAndLastValuesArePressed)
{
    NS::Keyboard keyboard;
    for (const NS::Key key : {NS::Key::A, NS::Key::F12})
    {
        keyboard.OnKeyDown(key);
        EXPECT_TRUE(keyboard.IsHeld(key));
        EXPECT_TRUE(keyboard.WasPressed(key));
    }

    NS::Mouse mouse;
    for (const NS::MouseButton button : {NS::MouseButton::Left, NS::MouseButton::X2})
    {
        mouse.OnButtonDown(button);
        EXPECT_TRUE(mouse.IsHeld(button));
        EXPECT_TRUE(mouse.WasPressed(button));
    }
}

// Key::Unknown と範囲の外の値は押しても記録されず、読んでも押していない扱いになる
TEST(InputPress, UnknownKeyAndOutOfRangeValuesAreNotPressed)
{
    NS::Keyboard keyboard;
    for (const NS::Key key : {NS::Key::Unknown, NS::Key::Count, static_cast<NS::Key>(-1)})
    {
        keyboard.OnKeyDown(key);
        EXPECT_FALSE(keyboard.IsHeld(key));
        EXPECT_FALSE(keyboard.WasPressed(key));
        keyboard.OnKeyUp(key);
    }

    NS::Mouse mouse;
    mouse.OnButtonDown(NS::MouseButton::Count);
    EXPECT_FALSE(mouse.IsHeld(NS::MouseButton::Count));
    EXPECT_FALSE(mouse.WasPressed(NS::MouseButton::Count));
    mouse.OnButtonUp(NS::MouseButton::Count);

    const NS::Gamepad gamepad;
    EXPECT_FALSE(gamepad.WasPressed(NS::GamepadButton::Count));
    EXPECT_FALSE(gamepad.WasPressed(NS::GamepadTrigger::Count));
}
