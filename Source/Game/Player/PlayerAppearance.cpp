#include "Game/Player/PlayerAppearance.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include <cmath>

void PlayerAppearance::Face(NS::Model& model, const NS::Vector3& direction) const noexcept
{
    // TryNormalizeHorizontal は長さの 2 乗が非数だと下限との比較が偽になって通すので、先に有限かを見る
    const float lengthSq = NS::HorizontalLengthSquared(direction);
    if (!std::isfinite(lengthSq))
    {
        return;
    }
    NS::Vector3 forward{};
    if (!NS::TryNormalizeHorizontal(direction, forward))
    {
        return;
    }
    const float yaw = std::atan2(-forward.x, -forward.z);
    model.SetLocalRotation(NS::Quaternion::CreateFromAxisAngle(NS::Vector3::UnitY, yaw));
}

void PlayerAppearance::ResetDrawScale(NS::Model* renderer) noexcept
{
    NS_ASSERT(renderer != nullptr, "倍率を戻す Model が空");
    (void)renderer->SnapDrawScale(NS::Vector3{1.0f, 1.0f, 1.0f});
}
