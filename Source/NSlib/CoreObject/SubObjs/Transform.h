#pragma once

#include "NSlib/Core/Interpolated.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Reflection/ActorRef.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/Object.h"

#include <string_view>

namespace NS
{
    inline constexpr const char* k_PositionFieldName = "位置";
    inline constexpr const char* k_RotationFieldName = "回転";
    inline constexpr const char* k_ScaleFieldName = "スケール";
    inline constexpr const char* k_ParentFieldName = "親";

    class Transform : public Object
    {
    public:
        Transform() noexcept = default;

        void SetPosition(const Vector3& position) noexcept;
        void SetRotation(const Quaternion& rotation) noexcept;
        void SetScale(const Vector3& scale) noexcept;
        void ShiftPosition(const Vector3& delta) noexcept;
        void Teleport(const Vector3& position) noexcept;

        [[nodiscard]] const Vector3& Position() const noexcept { return m_position.Current(); }
        [[nodiscard]] const Quaternion& Rotation() const noexcept { return m_rotation.Current(); }
        [[nodiscard]] const Vector3& Scale() const noexcept { return m_scale.Current(); }

        [[nodiscard]] ActorRef Parent() const noexcept { return m_parent; }
        void SetParent(ActorRef parent) noexcept { m_parent = parent; }

        //! 補間用の前の値
        [[nodiscard]] const Vector3& PreviousPosition() const noexcept { return m_position.Previous(); }
        [[nodiscard]] const Quaternion& PreviousRotation() const noexcept { return m_rotation.Previous(); }
        [[nodiscard]] const Vector3& PreviousScale() const noexcept { return m_scale.Previous(); }

        void Snapshot() noexcept;

        [[nodiscard]] Matrix WorldMatrix() const noexcept;
        //! アクターの前後の姿勢を補間したシーン内の行列
        [[nodiscard]] Matrix InterpolatedWorldMatrix(float alpha) const noexcept;

        NS_REFLECT_BEGIN(Transform, Object)
        NS_GLOBAL_ACCESSOR(Vector3, k_PositionFieldName, Position(), SetPosition)
        NS_GLOBAL_ACCESSOR(Quaternion, k_RotationFieldName, Rotation(), SetRotation)
        NS_GLOBAL_ACCESSOR(Vector3, k_ScaleFieldName, Scale(), SetScaleField)
        NS_GLOBAL_FIELD(m_parent, k_ParentFieldName)
        NS_REFLECT_END()

    private:
        void SetScaleField(const Vector3& scale) noexcept;

        Interpolated<Vector3> m_position{Vector3{0.0f, 0.0f, 0.0f}};
        Interpolated<Quaternion> m_rotation{Quaternion{}};
        Interpolated<Vector3> m_scale{Vector3{1.0f, 1.0f, 1.0f}};
        ActorRef m_parent{};
    };
}
