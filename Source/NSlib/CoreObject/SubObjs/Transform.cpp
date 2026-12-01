#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"

#include <algorithm>

namespace NS
{
    const Transform* Transform::FindParentTransform() const noexcept
    {
        if (!m_parent.IsSet() || m_owner == nullptr)
        {
            return nullptr;
        }
        const SceneActor* parent = m_owner->ParentActor();
        return parent != nullptr ? &parent->Transform() : nullptr;
    }

    Transform::Pose Transform::WorldPose(float alpha) const noexcept
    {
        const Pose local{m_position.Lerp(alpha), m_rotation.Lerp(alpha)};
        const Transform* parent = FindParentTransform();
        if (parent == nullptr)
        {
            return local;
        }
        // 壊れた参照が入力された時も、読み込みによる検証が済む前に循環をたどり続けない。
        std::size_t remaining = m_owner->OwningScene()->Actors().ActorCount();
        Pose world = local;
        while (parent != nullptr && remaining > 0)
        {
            const Quaternion rotation = parent->m_rotation.Lerp(alpha);
            world.position = Vector3::Transform(world.position, rotation) + parent->m_position.Lerp(alpha);
            world.rotation *= rotation;
            parent = parent->FindParentTransform();
            --remaining;
        }
        return parent == nullptr ? world : local;
    }

    Transform::Pose Transform::ParentPose(float alpha) const noexcept
    {
        const Transform* parent = FindParentTransform();
        return parent != nullptr ? parent->WorldPose(alpha) : Pose{};
    }

    Transform::Pose Transform::RelativePose(const Pose& world, const Pose& parent) noexcept
    {
        Quaternion inverse{};
        parent.rotation.Inverse(inverse);
        return Pose{Vector3::Transform(world.position - parent.position, inverse), world.rotation * inverse};
    }

    void Transform::ChangeParent(const SceneActor* parent) noexcept
    {
        const Pose previous = WorldPose(0.0f);
        const Pose current = WorldPose(1.0f);
        m_parent = ActorRef{parent != nullptr ? parent->Id() : k_NoActorId};
        const Pose localPrevious = RelativePose(previous, ParentPose(0.0f));
        const Pose localCurrent = RelativePose(current, ParentPose(1.0f));
        m_position.Teleport(localPrevious.position);
        m_position.Set(localCurrent.position);
        m_rotation.Teleport(localPrevious.rotation);
        m_rotation.Set(localCurrent.rotation);
    }

    Vector3 Transform::Position() const noexcept { return WorldPose(1.0f).position; }

    Quaternion Transform::Rotation() const noexcept { return WorldPose(1.0f).rotation; }

    Vector3 Transform::PreviousPosition() const noexcept { return WorldPose(0.0f).position; }

    Quaternion Transform::PreviousRotation() const noexcept { return WorldPose(0.0f).rotation; }

    void Transform::SetPosition(const Vector3& position) noexcept
    {
        if (!m_parent.IsSet())
        {
            m_position.Set(position);
            return;
        }
        const Pose parent = ParentPose(1.0f);
        m_position.Set(RelativePose(Pose{.position = position}, parent).position);
    }

    void Transform::SetRotation(const Quaternion& rotation) noexcept
    {
        if (!m_parent.IsSet())
        {
            m_rotation.Set(rotation);
            return;
        }
        m_rotation.Set(RelativePose(Pose{.rotation = rotation}, ParentPose(1.0f)).rotation);
    }

    void Transform::SetScale(const Vector3& scale) noexcept { m_scale.Set(scale); }

    void Transform::SetScaleField(const Vector3& scale) noexcept
    {
        constexpr float k_MinScale = 0.01f;
        SetScale(
            Vector3{std::max(scale.x, k_MinScale), std::max(scale.y, k_MinScale), std::max(scale.z, k_MinScale)});
    }

    void Transform::ShiftPosition(const Vector3& delta) noexcept
    {
        if (FindParentTransform() == nullptr)
        {
            m_position.Shift(delta);
            return;
        }
        const Vector3 previous = PreviousPosition() + delta;
        const Vector3 current = Position() + delta;
        m_position.Teleport(RelativePose(Pose{.position = previous}, ParentPose(0.0f)).position);
        SetPosition(current);
    }

    void Transform::Teleport(const Vector3& position) noexcept
    {
        if (!m_parent.IsSet())
        {
            m_position.Teleport(position);
            return;
        }
        m_position.Teleport(RelativePose(Pose{.position = position}, ParentPose(0.0f)).position);
        SetPosition(position);
    }

    void Transform::Snapshot() noexcept
    {
        m_position.Snapshot();
        m_rotation.Snapshot();
        m_scale.Snapshot();
    }

    Matrix Transform::WorldMatrix() const noexcept { return InterpolatedWorldMatrix(1.0f); }

    Matrix Transform::InterpolatedWorldMatrix(float alpha) const noexcept
    {
        const Pose world = WorldPose(alpha);
        const Matrix scale = Matrix::CreateScale(m_scale.Lerp(alpha));
        const Matrix rotate = Matrix::CreateFromQuaternion(world.rotation);
        const Matrix translate = Matrix::CreateTranslation(world.position);
        return scale * rotate * translate;
    }
}
