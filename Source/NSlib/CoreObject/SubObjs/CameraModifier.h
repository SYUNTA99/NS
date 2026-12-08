#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/SubObjs/VirtualCamera.h"

#include "NSlib/Core/Types.h"
#include <memory>

namespace NS
{
    class SceneActor;

    struct CameraAxes
    {
        Vector3 right{1.0f, 0.0f, 0.0f};
        Vector3 up{0.0f, 1.0f, 0.0f};
    };

    void ApplyCameraAngles(CameraPose& pose, const CameraAxes& axes, const Vector3& angles) noexcept;

    inline constexpr int CAMERA_SHAKE_ORDER = 100;
    inline constexpr int CAMERA_LENS_ORDER = 200;

    class CameraModifier : public Object
    {
    public:
        ~CameraModifier() noexcept override;

        NS_REFLECT_CLASS(CameraModifier, Object)

        [[nodiscard]] virtual const void* Channel() const noexcept
        {
            const ReflectionInfo* info = GetReflection();
            return (info != StaticReflection()) ? info : nullptr;
        }

        [[nodiscard]] virtual int Order() const noexcept { return 0; }

        void Update() noexcept;

        virtual void Modify(CameraPose& pose, const CameraAxes& axes) const noexcept = 0;

        [[nodiscard]] virtual bool IsFinished() const noexcept = 0;

        [[nodiscard]] virtual bool IsShake() const noexcept { return false; }

        void SetRequester(const SceneActor* requester) noexcept { m_requester = requester; }
        [[nodiscard]] const SceneActor* Requester() const noexcept { return m_requester; }

    protected:
        //! Frame を 1 つ進めた後に呼ばれる派生クラス用フック
        virtual void OnUpdate() noexcept {}

        [[nodiscard]] int Frame() const noexcept { return m_frame; }

    private:
        bool m_justAdded = true;
        int m_frame = 0;
        const SceneActor* m_requester = nullptr;
    };

    struct CameraTraumaShape
    {
        float yawDegrees = 0.0f;
        float pitchDegrees = 0.0f;
        float rollDegrees = 0.0f;
        float frequency = 10.0f;
        float decayPerSecond = 1.0f;
        float exponent = 2.0f;
    };

    //! peakFrames で最大になる、衝撃方向への減衰回転
    struct CameraKick
    {
        float degrees = 0.0f;
        int peakFrames = 1;
        Vector2 direction{};
    };

    struct CameraTraumaDesc
    {
        float trauma = 0.0f;
        CameraTraumaShape shape;
        uint32 seed = 0;
        CameraKick kick;
    };

    class CameraTraumaModifier final : public CameraModifier
    {
    public:
        CameraTraumaModifier() noexcept = default;

        NS_REFLECT_CLASS(CameraTraumaModifier, CameraModifier)
        [[nodiscard]] int Order() const noexcept override { return CAMERA_SHAKE_ORDER; }

        void AddTrauma(const CameraTraumaDesc& desc) noexcept;

        [[nodiscard]] float Trauma() const noexcept { return m_trauma; }
        [[nodiscard]] float ShakeAmount() const noexcept;

        [[nodiscard]] Vector3 Angles() const noexcept;

        void Modify(CameraPose& pose, const CameraAxes& axes) const noexcept override;
        [[nodiscard]] bool IsFinished() const noexcept override;
        [[nodiscard]] bool IsShake() const noexcept override { return true; }

    private:
        void OnUpdate() noexcept override;

        CameraTraumaShape m_shape{};
        float m_trauma = 0.0f;
        uint32 m_seed = 0;
        CameraKick m_kick{};
        int m_kickFrame = 0;
    };
}
