#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/SubObjs/VirtualCamera.h"

namespace NS
{
    namespace Ed
    {
        struct EditorCameraInput
        {
            float lookYawPixels = 0.0f;
            float lookPitchPixels = 0.0f;
            float panXPixels = 0.0f;
            float panYPixels = 0.0f;
            float wheelNotches = 0.0f;
            float forwardAxis = 0.0f;
            float strafeAxis = 0.0f;
            float verticalAxis = 0.0f;
            bool boost = false;
            float deltaSeconds = 0.0f;
            bool flying = false;
        };

        [[nodiscard]] constexpr float KeyAxis(bool positive, bool negative) noexcept
        {
            return static_cast<float>(positive) - static_cast<float>(negative);
        }

        class EditorCamera
        {
        public:
            EditorCamera() noexcept = default;

            void Tick() noexcept;

            [[nodiscard]] CameraPose Pose() const noexcept;

            void SetFovY(Radians fov) noexcept { m_fovY = fov; }
            void SetNearPlane(float nearPlane) noexcept { m_nearPlane = nearPlane; }
            void SetFarPlane(float farPlane) noexcept { m_farPlane = farPlane; }

            void SetCenter(Vector3 center) noexcept;
            void SetDistance(float distance) noexcept;

            [[nodiscard]] Vector3 Center() const noexcept { return m_center; }
            [[nodiscard]] Vector3 ComputeCameraPosition() const noexcept;

            void ApplyOrbit(float yawDelta, float pitchDelta) noexcept;
            void ApplyPan(float panX, float panY) noexcept;
            void ApplyZoom(float zoomDelta) noexcept;
            void ApplyLook(float yawDelta, float pitchDelta) noexcept;
            //! forward は視線方向、strafe は画面右、vertical は世界の上下
            void ApplyFlyMove(
                float forwardAxis, float strafeAxis, float verticalAxis, float dt, float speedScale = 1.0f) noexcept;

            void ApplyInput(const EditorCameraInput& input) noexcept;

            // 注視対象の内側へ入り込まないための距離の下限
            static constexpr float k_MinDistance = 2.0f;
            // 近距離で移動が遅くなりすぎないための距離の下限
            static constexpr float k_MinMoveDistance = 6.0f;
            static constexpr float k_MaxDistance = 4000.0f;
            // ±90°は up/forward 平行で gimbal lock 寸前のため±89°でクランプ
            static constexpr float k_PitchMin = -1.553f;
            static constexpr float k_PitchMax = +1.553f;

            static constexpr float k_SpringOmega = 6.0f;
            static constexpr float k_MouseSensOrbit = 0.003f;
            static constexpr float k_MouseSensPan = 0.02f;
            static constexpr float k_MouseSensZoom = 1.0f;
            static constexpr float k_PadSensOrbit = 2.5f;
            static constexpr float k_PadSensPan = 8.0f;
            static constexpr float k_PadSensZoom = 4.0f;
            static constexpr float k_KeyMoveSpeed = 0.6f;
            static constexpr float k_BoostMoveScale = 4.0f;

        private:
            Vector3 m_center{0.0f, 0.0f, 0.0f};
            float m_yaw = 0.0f;
            float m_pitch = 0.5236f;
            float m_distance = 15.0f;
            float m_desiredDistance = 15.0f;

            Radians m_fovY{ToRadians(Degrees{60.0f})};
            float m_nearPlane = 0.1f;
            float m_farPlane = 1000.0f;
        };
    }
}
