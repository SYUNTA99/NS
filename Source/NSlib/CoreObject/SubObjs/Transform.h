#pragma once

#include "NSlib/Core/Interpolated.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Reflection/ActorRef.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/Object.h"

#include <string_view>

namespace NS
{
    class SceneActor;

    inline constexpr const char* k_PositionFieldName = "位置";
    inline constexpr const char* k_RotationFieldName = "回転";
    inline constexpr const char* k_ScaleFieldName = "スケール";
    inline constexpr const char* k_ParentFieldName = "親";

    class Transform : public Object
    {
    public:
        Transform() noexcept = default;
        explicit Transform(const SceneActor& owner) noexcept : m_owner(&owner) {}

        void SetPosition(const Vector3& position) noexcept;
        void SetRotation(const Quaternion& rotation) noexcept;
        void SetScale(const Vector3& scale) noexcept;
        void ShiftPosition(const Vector3& delta) noexcept;
        void Teleport(const Vector3& position) noexcept;

        [[nodiscard]] Vector3 Position() const noexcept;
        [[nodiscard]] Quaternion Rotation() const noexcept;
        [[nodiscard]] const Vector3& Scale() const noexcept { return m_scale.Current(); }

        //! 親の位置と回転を基準にした姿勢。スケールはアクターごとに持つ。
        [[nodiscard]] const Vector3& LocalPosition() const noexcept { return m_position.Current(); }
        [[nodiscard]] const Quaternion& LocalRotation() const noexcept { return m_rotation.Current(); }
        void SetLocalPosition(const Vector3& position) noexcept { m_position.Set(position); }
        void SetLocalRotation(const Quaternion& rotation) noexcept { m_rotation.Set(rotation); }

        [[nodiscard]] ActorRef Parent() const noexcept { return m_parent; }

        //! 補間用の前の値
        [[nodiscard]] Vector3 PreviousPosition() const noexcept;
        [[nodiscard]] Quaternion PreviousRotation() const noexcept;
        [[nodiscard]] const Vector3& PreviousScale() const noexcept { return m_scale.Previous(); }

        void Snapshot() noexcept;

        [[nodiscard]] Matrix WorldMatrix() const noexcept;
        //! アクターの前後の姿勢を補間したシーン内の行列
        [[nodiscard]] Matrix InterpolatedWorldMatrix(float alpha) const noexcept;

        NS_REFLECT_BEGIN(Transform, Object)
        NS_GLOBAL_ACCESSOR(Vector3, k_PositionFieldName, LocalPosition(), SetLocalPosition)
        NS_GLOBAL_ACCESSOR(Quaternion, k_RotationFieldName, LocalRotation(), SetLocalRotation)
        NS_GLOBAL_ACCESSOR(Vector3, k_ScaleFieldName, Scale(), SetScaleField)
        NS_GLOBAL_FIELD(m_parent, k_ParentFieldName)
        NS_REFLECT_END()

    private:
        friend class ActorList;
        friend class Scene;
        friend class SceneActor;

        struct Pose
        {
            Vector3 position = Vector3::Zero;
            Quaternion rotation = Quaternion::Identity;
        };

        [[nodiscard]] Pose WorldPose(float alpha) const noexcept;
        [[nodiscard]] const Transform* FindParentTransform() const noexcept;
        [[nodiscard]] Pose ParentPose(float alpha) const noexcept;
        [[nodiscard]] static Pose RelativePose(const Pose& world, const Pose& parent) noexcept;
        void ChangeParent(const SceneActor* parent) noexcept;
        void SetScaleField(const Vector3& scale) noexcept;

        const SceneActor* m_owner = nullptr;
        Interpolated<Vector3> m_position{Vector3{0.0f, 0.0f, 0.0f}};
        Interpolated<Quaternion> m_rotation{Quaternion{}};
        Interpolated<Vector3> m_scale{Vector3{1.0f, 1.0f, 1.0f}};
        ActorRef m_parent{};
    };
}
