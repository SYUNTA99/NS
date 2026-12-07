#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/SubObjs/CameraModifier.h"
#include "NSlib/CoreObject/SubObjs/VirtualCamera.h"
#include "NSlib/Core/NonCopyable.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace NS
{
    class SceneActor;
    class SceneCamera;
    namespace Phys
    {
        class PhysicsSystem;
    }

    //! 有効な仮想カメラを優先度で選び、切り替えを補間して効果を重ねる
    class CameraManager : public NonCopyable
    {
    public:
        CameraManager() noexcept;

        void SetCamera(SceneCamera* camera) noexcept { m_camera = camera; }

        void SetCollision(const Phys::PhysicsSystem* collision) noexcept { m_collision = collision; }

        void AddVirtualCamera(VirtualCamera* vcam);

        void RemoveVirtualCamera(const VirtualCamera* vcam) noexcept;

        void SetVirtualCameraEnabled(const VirtualCamera* vcam, bool enabled) noexcept;

        [[nodiscard]] std::size_t VirtualCameraCount() const noexcept { return m_vcams.size(); }
        [[nodiscard]] std::size_t EnabledVirtualCameraCount() const noexcept;

        void SetBlendDuration(float seconds) noexcept;
        [[nodiscard]] float BlendDuration() const noexcept { return m_blendDuration; }

        //! 有効な仮想カメラを登録の順に進め、使うカメラの切り替えを検出し、補間の時間と効果を進める
        void Update();

        //! 補間した姿勢と効果を実カメラへ反映する
        void Evaluate(float alpha) noexcept;

        //! Evaluate 後に有効
        [[nodiscard]] VirtualCamera* ActiveVirtualCamera() const noexcept { return m_active; }

        void BeginBlendFrom(const CameraPose& pose) noexcept;

        [[nodiscard]] const CameraPose& LastPose() const noexcept { return m_lastPose; }

        bool AddModifier(std::unique_ptr<CameraModifier> modifier, const SceneActor* requester = nullptr);

        void RemoveModifiers(const void* channel) noexcept;

        void RemoveModifiersOf(const SceneActor* requester, const void* channel) noexcept;

        void RemoveModifiersOf(const SceneActor* requester) noexcept;

        void RemoveModifiersOfExcept(const SceneActor* requester, const void* keptChannel) noexcept;

        void ClearModifiers() noexcept;

        template <class T> [[nodiscard]] T* FindModifierOf(const SceneActor* requester) noexcept
        {
            for (const std::unique_ptr<CameraModifier>& modifier : m_modifiers)
            {
                if (modifier->Requester() == requester)
                {
                    if (T* typed = Cast<T>(modifier.get()))
                    {
                        return typed;
                    }
                }
            }
            return nullptr;
        }

        template <class T>
        [[nodiscard]] T* FindModifierOf(const SceneActor* requester, const void* channel) noexcept
        {
            for (const std::unique_ptr<CameraModifier>& modifier : m_modifiers)
            {
                if (modifier->Requester() == requester && modifier->Channel() == channel)
                {
                    if (T* typed = Cast<T>(modifier.get()))
                    {
                        return typed;
                    }
                }
            }
            return nullptr;
        }

        template <class T> [[nodiscard]] const T* FindModifier() const noexcept
        {
            for (const std::unique_ptr<CameraModifier>& modifier : m_modifiers)
            {
                if (const T* typed = Cast<T>(modifier.get()))
                {
                    return typed;
                }
            }
            return nullptr;
        }

        bool AddTrauma(const CameraTraumaDesc& desc, const SceneActor* requester = nullptr);

        [[nodiscard]] float Trauma() const noexcept;

        void SetShakeScale(float scale) noexcept;
        [[nodiscard]] float ShakeScale() const noexcept { return m_shakeScale; }

        [[nodiscard]] float SideSignOf(const Vector3& direction) const noexcept;

        [[nodiscard]] std::optional<CameraPose> ComposePose(float alpha) const noexcept;

        [[nodiscard]] std::optional<CameraPose> ViewPose() const noexcept;

        [[nodiscard]] std::optional<CameraPose> EvaluateTopPose(float alpha) const noexcept;

        [[nodiscard]] Matrix ViewProjection() const noexcept;

        [[nodiscard]] Vector3 ForwardHorizontal() const noexcept;

        [[nodiscard]] SceneCamera* Camera() const noexcept { return m_camera; }

    private:
        [[nodiscard]] VirtualCamera* SelectActive() const noexcept;
        [[nodiscard]] VirtualCamera* SelectHighest() const noexcept;
        [[nodiscard]] bool IsVirtualCameraEnabled(const VirtualCamera* vcam) const noexcept;

        [[nodiscard]] CameraTraumaModifier* TraumaModifier();

        [[nodiscard]] std::optional<CameraPose> ComposeBeforeEffects(float alpha) const noexcept;

        SceneCamera* m_camera = nullptr;
        const Phys::PhysicsSystem* m_collision = nullptr;
        struct VirtualCameraEntry
        {
            VirtualCamera* vcam = nullptr;
            bool enabled = true;
        };
        std::vector<VirtualCameraEntry> m_vcams;
        VirtualCamera* m_active = nullptr;

        CameraPose m_lastPose{};
        CameraPose m_blendFrom{};
        float m_blendDuration = 0.35f;
        float m_blendElapsed = 0.0f;
        bool m_blending = false;
        float m_shakeScale = 1.0f;

        std::vector<std::unique_ptr<CameraModifier>> m_modifiers;
    };

    //! 高さ referenceHeight を基準にしたピクセル数を、世界の位置 at の奥行きで m に直す
    [[nodiscard]] float ScreenPixelsToMeters(float pixels,
                                             const CameraPose& pose,
                                             const Vector3& at,
                                             float referenceHeight = 720.0f) noexcept;
}
