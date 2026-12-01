#include "Game/Player/PlayerInput.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "NSlib/Core/Windows/Gamepad.h"
#include "NSlib/Core/Windows/Input.h"
#include "NSlib/Core/Windows/InputReader.h"
#include "NSlib/Core/Windows/Keyboard.h"
#include "NSlib/Core/Windows/Mouse.h"

#include <cmath>
#include <utility>

namespace
{
    [[nodiscard]] NS::Vector3 NormalizeHorizontal(const NS::Vector3& v) noexcept
    {
        NS::Vector3 out{};
        if (!NS::TryNormalizeHorizontal(v, out))
        {
            return NS::Vector3{0.0f, 0.0f, 1.0f};
        }
        return out;
    }

    [[nodiscard]] NS::Matrix MakeInputMatrix(const NS::Vector3& cameraForwardHorizontal) noexcept
    {
        const NS::Vector3 forward = NormalizeHorizontal(cameraForwardHorizontal);
        const NS::Vector3 right{forward.z, 0.0f, -forward.x};
        return NS::Matrix{right, NS::Vector3{0.0f, 1.0f, 0.0f}, forward};
    }
}

namespace GL::Player
{
    using NS::Vector3;
    namespace OS = NS::OS;
    void PlayerInput::SetCameraForward(const Vector3& cameraForwardHorizontal) noexcept
    {
        m_inputMatrix = MakeInputMatrix(cameraForwardHorizontal);
    }

    void PlayerInput::SetStick(float right, float forward) noexcept
    {
        float speedScale = std::sqrt(right * right + forward * forward);
        if (speedScale > 1.0f)
        {
            right /= speedScale;
            forward /= speedScale;
            speedScale = 1.0f;
        }
        m_stickRight = right;
        m_stickForward = forward;
        m_desiredDir = Vector3::TransformNormal(Vector3{right, 0.0f, forward}, m_inputMatrix);
        m_desiredSpeedScale = speedScale;
    }

    void PlayerInput::ConsumePressed() noexcept
    {
        m_jumpPressed = false;
        m_releaseLedgePressed = false;
        m_slamSeen = false;
        m_respawnPressed = false;
    }

    void PlayerInput::ResetMovementInput() noexcept
    {
        m_nextFrameInput.reset();
        m_desiredDir = Vector3{};
        m_desiredSpeedScale = 0.0f;
        m_stickRight = 0.0f;
        m_stickForward = 0.0f;
        m_jumpHeld = false;
        ConsumePressed();
        DiscardUnreadPresses();
    }

    void PlayerInput::SetLocked(bool locked) noexcept
    {
        m_locked = locked;
        if (locked)
        {
            ResetMovementInput();
            m_slamHeld = false;
            return;
        }
        DiscardUnreadPresses();
    }

    void PlayerInput::Update(const NS::CameraManager& cameras)
    {
        // camera 相対移動の基準 forward は CameraManager から読む
        if (!m_cameraForwardHeld)
        {
            m_inputMatrix = MakeInputMatrix(cameras.ForwardHorizontal());
        }

        OS::Input& input = OS::Input::Get();
        const OS::Keyboard& kb = input.Keyboard();
        const OS::Gamepad& pad = input.Gamepad();

        const OS::InputPresses presses = m_reader.Read();
        const std::optional<FrameInput> next = std::exchange(m_nextFrameInput, std::nullopt);
        if (m_locked)
        {
            ResetMovementInput();
            m_slamHeld = false;
            return;
        }
        if (next)
        {
            SetStick(0.0f, next->forward);
            m_jumpPressed = m_jumpPressed || next->jumpPressed;
            m_jumpHeld = next->jumpHeld;
            m_slamHeld = next->slamHeld;
            m_slamSeen = m_slamHeld;
            return;
        }

        // UI のテキスト入力中はキーボード由来の移動 / ジャンプを取り合わない
        const bool wantKb = input.UiWantsKeyboard();

        float kbForward = 0.0f;
        float kbRight = 0.0f;
        if (!wantKb)
        {
            if (kb.IsHeld(OS::Key::W))
            {
                kbForward += 1.0f;
            }
            if (kb.IsHeld(OS::Key::S))
            {
                kbForward -= 1.0f;
            }
            if (kb.IsHeld(OS::Key::A))
            {
                kbRight -= 1.0f;
            }
            if (kb.IsHeld(OS::Key::D))
            {
                kbRight += 1.0f;
            }
        }

        const OS::Stick lstick = pad.LeftStick();

        const bool jumpPressed =
            (!wantKb && presses.WasPressed(OS::Key::Space)) || presses.WasPressed(OS::GamepadButton::A);
        const bool jumpHeld = (!wantKb && kb.IsHeld(OS::Key::Space)) || pad.IsHeld(OS::GamepadButton::A);

        SetStick(kbRight + lstick.x, kbForward + lstick.y);
        m_jumpPressed = m_jumpPressed || jumpPressed;
        m_jumpHeld = jumpHeld;
        m_respawnPressed =
            m_respawnPressed || (!wantKb && presses.WasPressed(OS::Key::R)) || presses.WasPressed(OS::GamepadButton::Back);

        // 突進のマウス左は、ゲームがマウスのボタンを受け取っている間だけ数える
        const bool mouseLeftToGame = input.GameReceivesMouseButton(OS::MouseButton::Left);
        const bool slamHeld =
            (mouseLeftToGame && input.Mouse().IsHeld(OS::MouseButton::Left)) || pad.IsHeld(OS::GamepadButton::X);
        // 前に読んだ後に押して放した分も押したと見せる
        const bool slamPressed = (mouseLeftToGame && presses.WasPressed(OS::MouseButton::Left)) ||
                                 presses.WasPressed(OS::GamepadButton::X);
        // ヒットストップ中は状態の段が下ろさないので、ConsumePressed まで押したままに見せる
        m_slamHeld = slamHeld || slamPressed || m_slamSeen;
        m_slamSeen = m_slamHeld;

        const bool mouseFree = !input.UiWantsMouse();
        m_releaseLedgePressed = m_releaseLedgePressed ||
                                (mouseFree && presses.WasPressed(OS::MouseButton::Right)) ||
                                presses.WasPressed(OS::GamepadTrigger::Left);
    }
}
