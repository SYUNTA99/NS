#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/Windows/InputReader.h"
#include "NSlib/CoreObject/Object.h"

#include <optional>

namespace NS
{
    class CameraManager;
}

namespace GL::Player
{

    //! 機器の入力をカメラ相対の移動方向と操作状態へ変換するサブオブジェクト
    class PlayerInput : public NS::Object
    {
    public:
        struct FrameInput
        {
            float forward = 0.0f;
            bool jumpPressed = false;
            bool jumpHeld = false;
            bool slamHeld = false;
        };

        void SetNextFrameInput(FrameInput input) noexcept { m_nextFrameInput = input; }

        void SetCameraForward(const NS::Vector3& cameraForwardHorizontal) noexcept;
        void SetCameraForwardHeld(bool held) noexcept { m_cameraForwardHeld = held; }

        void SetStick(float right, float forward) noexcept;
        void SetJumpPressed() noexcept { m_jumpPressed = true; }
        void SetReleaseLedgePressed() noexcept { m_releaseLedgePressed = true; }
        void SetJumpHeld(bool held) noexcept { m_jumpHeld = held; }
        void ConsumePressed() noexcept;
        void ResetMovementInput() noexcept;
        void DiscardUnreadPresses() noexcept { m_reader.Discard(); }
        void SetSlamHeld(bool held) noexcept { m_slamHeld = held; }
        void SetLocked(bool locked) noexcept;
        [[nodiscard]] bool IsLocked() const noexcept { return m_locked; }

        [[nodiscard]] NS::Vector3 DesiredDirection() const noexcept { return m_desiredDir; }
        [[nodiscard]] float DesiredSpeedScale() const noexcept { return m_desiredSpeedScale; }
        [[nodiscard]] float StickRight() const noexcept { return m_stickRight; }
        [[nodiscard]] float StickForward() const noexcept { return m_stickForward; }
        [[nodiscard]] const NS::Matrix& InputMatrix() const noexcept { return m_inputMatrix; }
        [[nodiscard]] bool JumpPressed() const noexcept { return m_jumpPressed; }
        [[nodiscard]] bool JumpHeld() const noexcept { return m_jumpHeld; }
        [[nodiscard]] bool ReleaseLedgePressed() const noexcept { return m_releaseLedgePressed; }
        [[nodiscard]] bool SlamHeld() const noexcept { return m_slamHeld; }
        [[nodiscard]] bool RespawnPressed() const noexcept { return m_respawnPressed; }

        void Update(const NS::CameraManager& cameras);

        NS_REFLECT_NONE(PlayerInput, NS::Object)

    private:
        NS::Matrix m_inputMatrix = NS::Matrix::Identity; // 単位行列は、カメラの水平の前が +Z の時の行列
        bool m_cameraForwardHeld = false;

        NS::Vector3 m_desiredDir{0.0f, 0.0f, 0.0f};
        float m_desiredSpeedScale = 0.0f;
        float m_stickRight = 0.0f;
        float m_stickForward = 0.0f;
        bool m_jumpPressed = false;
        bool m_jumpHeld = false;
        bool m_releaseLedgePressed = false;
        bool m_slamHeld = false;
        bool m_slamSeen = false; // ConsumePressed の後に突進を押したか
        bool m_respawnPressed = false;
        bool m_locked = false;
        std::optional<FrameInput> m_nextFrameInput;
        NS::OS::InputReader m_reader;
    };
}
