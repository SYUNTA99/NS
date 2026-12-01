#pragma once

#include "NSlib/Core/CameraData.h"
#include "NSlib/Core/Math.h"

namespace NS
{
    namespace Gfx
    {
        class D3DDevice;
    }
}

namespace NS
{
    struct CameraPose;

    class SceneCamera
    {
    public:
        SceneCamera() noexcept = default;

        void SetPosition(const Vector3& position) noexcept;
        void SetTarget(const Vector3& target) noexcept;
        void SetUp(const Vector3& up) noexcept;
        void SetAspectRatioFromDevice(const Gfx::D3DDevice& device) noexcept;

        void ApplyPose(const CameraPose& pose) noexcept;

        [[nodiscard]] const Vector3& Position() const noexcept { return m_camera.Position(); }
        [[nodiscard]] const Vector3& Target() const noexcept { return m_camera.Target(); }
        [[nodiscard]] const Vector3& Up() const noexcept { return m_camera.Up(); }
        [[nodiscard]] Radians FovY() const noexcept { return m_camera.FovY(); }

        [[nodiscard]] const CameraData& Camera() const noexcept { return m_camera; }

        [[nodiscard]] Matrix ViewProjection() const noexcept { return m_camera.ViewProjection(); }

    private:
        CameraData m_camera;
    };
}
