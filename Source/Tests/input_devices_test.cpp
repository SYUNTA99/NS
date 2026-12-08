#include "NSlib/Core/Windows/Input.h"
#include "NSlib/Core/Windows/InputWin32.h"

#include <gtest/gtest.h>

// 差し込んだ機器を読む間も、OS の入力は手元の機器へ届き、振動は手元のパッドへ送られない事と、
// パッドへ値を書いて押した瞬間と押している間を作れる事を縛る

// 差し込んだ間は渡した機器を読み、抜けると手元の機器に戻る
TEST(InputDevices, ReadsTheGivenDevicesAndRestoresTheOwnOnes)
{
    NS::Input& input = NS::Input::Get();
    input.Keyboard().OnKeyDown(NS::Key::A);
    NS::InputDevices given;
    given.keyboard.OnKeyDown(NS::Key::B);
    {
        const NS::ScopedInputDevices scope{given};
        EXPECT_FALSE(input.Keyboard().IsHeld(NS::Key::A));
        EXPECT_TRUE(input.Keyboard().IsHeld(NS::Key::B));
    }
    EXPECT_TRUE(input.Keyboard().IsHeld(NS::Key::A));
    EXPECT_FALSE(input.Keyboard().IsHeld(NS::Key::B));
    input.Keyboard().OnKeyUp(NS::Key::A);
}

// 内側を抜けると外側の機器に戻り、外側を抜けると手元の機器に戻る
TEST(InputDevices, NestedScopesReturnToTheOuterDevices)
{
    NS::Input& input = NS::Input::Get();
    NS::InputDevices outer;
    outer.keyboard.OnKeyDown(NS::Key::C);
    NS::InputDevices inner;
    inner.keyboard.OnKeyDown(NS::Key::D);
    {
        const NS::ScopedInputDevices outerScope{outer};
        {
            const NS::ScopedInputDevices innerScope{inner};
            EXPECT_TRUE(input.Keyboard().IsHeld(NS::Key::D));
            EXPECT_FALSE(input.Keyboard().IsHeld(NS::Key::C));
        }
        EXPECT_TRUE(input.Keyboard().IsHeld(NS::Key::C));
        EXPECT_FALSE(input.Keyboard().IsHeld(NS::Key::D));
    }
    EXPECT_FALSE(input.Keyboard().IsHeld(NS::Key::C));
}

// 差し込んだ間に書いた振動は読めるが、手元のパッドの値は変わらない
TEST(InputDevices, HoldsVibrationAwayFromThePad)
{
    NS::Input& input = NS::Input::Get();
    ASSERT_TRUE(input.Gamepad().SetVibration(0.2f, 0.1f));
    NS::InputDevices given;
    {
        const NS::ScopedInputDevices scope{given};
        EXPECT_FLOAT_EQ(input.Gamepad().Vibration().left, 0.0f);
        ASSERT_TRUE(input.Gamepad().SetVibration(0.9f, 0.8f));
        EXPECT_FLOAT_EQ(input.Gamepad().Vibration().left, 0.9f);
    }
    EXPECT_FLOAT_EQ(given.gamepad.Vibration().left, 0.9f);
    EXPECT_FLOAT_EQ(input.Gamepad().Vibration().left, 0.2f);
    EXPECT_FLOAT_EQ(input.Gamepad().Vibration().right, 0.1f);
    input.Gamepad().StopVibration();
}

// 差し込んだ間に OS から届いた離しは手元のキーボードへ書かれ、終わった後に押したままが残らない
TEST(InputDevices, ReleaseDuringTheScopeReachesTheOwnKeyboard)
{
    NS::Input& input = NS::Input::Get();
    input.Keyboard().OnKeyDown(NS::Key::A);
    NS::InputDevices given;
    {
        const NS::ScopedInputDevices scope{given};
        NS::DispatchWin32MessageToInput(input, WM_KEYUP, 'A', 0);
    }
    EXPECT_FALSE(input.Keyboard().IsHeld(NS::Key::A));
    input.Keyboard().OnKeyUp(NS::Key::A);
}

// 差し込んだ間に OS から届いた押しは渡した機器に書かれず、終わった後に次の Update まで見える
TEST(InputDevices, PressDuringTheScopeIsSeenAfterwardsUntilUpdate)
{
    NS::Input& input = NS::Input::Get();
    input.Keyboard().ClearState();
    NS::InputDevices given;
    {
        const NS::ScopedInputDevices scope{given};
        NS::DispatchWin32MessageToInput(input, WM_KEYDOWN, 'M', 0);
        NS::DispatchWin32MessageToInput(input, WM_KEYUP, 'M', 0);
        EXPECT_FALSE(input.Keyboard().WasPressed(NS::Key::M));
    }
    EXPECT_FALSE(given.keyboard.WasPressed(NS::Key::M));
    EXPECT_TRUE(input.Keyboard().WasPressed(NS::Key::M));
    input.Update();
    EXPECT_FALSE(input.Keyboard().WasPressed(NS::Key::M));
}

// 差し込んだ間に決めた相対移動は、終わった後の手元のマウスに付いている
TEST(InputDevices, RelativeModeSetDuringTheScopeStaysOnTheOwnMouse)
{
    NS::Input& input = NS::Input::Get();
    NS::InputDevices given;
    {
        const NS::ScopedInputDevices scope{given};
        input.SetMouseRelativeMode(true);
    }
    EXPECT_TRUE(input.Mouse().IsRelativeMode());
    input.SetMouseRelativeMode(false);
}

// 生のマウス移動も、ほかのマウスの入力と同じく UI がマウスを持つ間はゲームへ流さない
TEST(InputDevices, RawMouseMoveIsTakenWhileUiHasTheMouse)
{
    NS::Input& input = NS::Input::Get();
    input.SetUiCapture(NS::UiCaptureDesc{.wantMouse = true});
    EXPECT_TRUE(NS::IsTakenByUi(input, WM_INPUT));
    input.SetUiCapture(NS::UiCaptureDesc{});
    EXPECT_FALSE(NS::IsTakenByUi(input, WM_INPUT));
}

// パッドのボタンは、離れた所から書いた時だけ押した瞬間になり、ClearPresses で押した瞬間だけが下りる
TEST(GamepadValues, SetButtonPressesOnlyFromReleased)
{
    NS::Gamepad pad;
    pad.SetButton(NS::GamepadButton::A, true);
    EXPECT_TRUE(pad.IsHeld(NS::GamepadButton::A));
    EXPECT_TRUE(pad.WasPressed(NS::GamepadButton::A));

    pad.ClearPresses();
    EXPECT_FALSE(pad.WasPressed(NS::GamepadButton::A));
    EXPECT_TRUE(pad.IsHeld(NS::GamepadButton::A));
    pad.SetButton(NS::GamepadButton::A, true);
    EXPECT_FALSE(pad.WasPressed(NS::GamepadButton::A));

    pad.SetButton(NS::GamepadButton::A, false);
    EXPECT_FALSE(pad.IsHeld(NS::GamepadButton::A));
    pad.SetButton(NS::GamepadButton::A, true);
    EXPECT_TRUE(pad.WasPressed(NS::GamepadButton::A));
}

TEST(GamepadValues, OutOfRangeButtonIsNotHeld)
{
    NS::Gamepad pad;
    pad.SetButton(NS::GamepadButton::Count, true);
    EXPECT_FALSE(pad.IsHeld(NS::GamepadButton::Count));
    EXPECT_FALSE(pad.WasPressed(NS::GamepadButton::Count));
}

TEST(GamepadValues, SetLeftStickIsRead)
{
    NS::Gamepad pad;
    pad.SetLeftStick(NS::Stick{0.5f, -1.0f});
    EXPECT_FLOAT_EQ(pad.LeftStick().x, 0.5f);
    EXPECT_FLOAT_EQ(pad.LeftStick().y, -1.0f);
}

// トリガーは 0 から引いた時だけ押した瞬間になり、ClearPresses で下りる
TEST(GamepadValues, SetTriggerPressesOnlyFromZero)
{
    NS::Gamepad pad;
    pad.SetTrigger(NS::GamepadTrigger::Left, 0.5f);
    EXPECT_FLOAT_EQ(pad.LeftTrigger(), 0.5f);
    EXPECT_TRUE(pad.WasPressed(NS::GamepadTrigger::Left));
    EXPECT_FALSE(pad.WasPressed(NS::GamepadTrigger::Right));

    pad.ClearPresses();
    EXPECT_FALSE(pad.WasPressed(NS::GamepadTrigger::Left));
    pad.SetTrigger(NS::GamepadTrigger::Left, 0.8f);
    EXPECT_FALSE(pad.WasPressed(NS::GamepadTrigger::Left));

    pad.SetTrigger(NS::GamepadTrigger::Left, 0.0f);
    pad.SetTrigger(NS::GamepadTrigger::Left, 0.3f);
    EXPECT_TRUE(pad.WasPressed(NS::GamepadTrigger::Left));

    pad.SetTrigger(NS::GamepadTrigger::Right, 1.0f);
    EXPECT_FLOAT_EQ(pad.RightTrigger(), 1.0f);
    EXPECT_TRUE(pad.WasPressed(NS::GamepadTrigger::Right));
}

// つながっていないパッドの Update は、書いたボタン・トリガー・スティックを全部下ろす
TEST(GamepadValues, UpdateWithoutAPadReleasesEverything)
{
    // 4 つ目の番号は、テストを動かす PC でつながっていない事が多い
    NS::Gamepad pad{3};
    pad.SetButton(NS::GamepadButton::B, true);
    pad.SetTrigger(NS::GamepadTrigger::Right, 1.0f);
    pad.SetLeftStick(NS::Stick{1.0f, 0.0f});
    pad.Update();
    if (pad.IsConnected())
    {
        GTEST_SKIP() << "4 つ目のパッドがつながっている";
    }
    EXPECT_FALSE(pad.IsHeld(NS::GamepadButton::B));
    EXPECT_FALSE(pad.WasPressed(NS::GamepadButton::B));
    EXPECT_FALSE(pad.WasPressed(NS::GamepadTrigger::Right));
    EXPECT_FLOAT_EQ(pad.RightTrigger(), 0.0f);
    EXPECT_FLOAT_EQ(pad.LeftStick().x, 0.0f);
}
