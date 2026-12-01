#include "Game/Player/PlayerAppearance.h"

#include "Game/Player/PlayerStatus.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include <cmath>

namespace
{
    void SetRollAxisToward(const NS::Vector3& direction, NS::Vector3& axis) noexcept
    {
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
        axis = NS::Vector3{forward.z, 0.0f, -forward.x};
    }
}

namespace GL
{
    namespace Player
    {
        PlayerAppearance::PlayerAppearance()
        {
            NS::LoadAssetField(m_standingMesh, "capsule");
            NS::LoadAssetField(m_ballMesh, "sphere");
        }

        void PlayerAppearance::Curl(NS::Model* renderer) noexcept
        {
            NS_ASSERT(Game, renderer != nullptr, "PlayerAppearance::Curl: 姿を差す Model が空");
            ShowLook(renderer, m_ballMesh, m_ballScale);
        }

        void PlayerAppearance::Uncurl(NS::Model* renderer) noexcept
        {
            NS_ASSERT(Game, renderer != nullptr, "PlayerAppearance::Uncurl: 姿を差す Model が空");
            ShowLook(renderer, m_standingMesh, m_standingScale);
        }

        void PlayerAppearance::ResetDrawScale(NS::Model* renderer) noexcept
        {
            NS_ASSERT(Game, renderer != nullptr, "PlayerAppearance::ResetDrawScale: 倍率を戻す Model が空");
            (void)renderer->SnapDrawScale(NS::Vector3{1.0f, 1.0f, 1.0f});
        }

        void PlayerAppearance::Update(NS::Model* renderer, float dt, const PlayerMotion& motion)
        {
            NS_ASSERT(Game, renderer != nullptr, "PlayerAppearance::Update: 姿を書く Model が空");
            m_spinDegreesThisFrame = 0.0f;

            if (!motion.curled)
            {
                m_spin = NS::Quaternion::Identity;
                m_spinAxis = NS::Vector3::UnitX;
                m_spinSpeed = 0.0f;
                renderer->SnapLocalRotation(m_spin);
                return;
            }
            if (!motion.canMoveBody)
            {
                return;
            }

            if (motion.airDashing || motion.dashRebounding)
            {
                SetRollAxisToward(motion.velocity, m_spinAxis);
                m_spinSpeed = motion.velocity.Length() * m_dashRollDegreesPerMeter;
            }
            // ほかの間は、直前のフレームの軸と速さのまま回る

            const float degrees = m_spinSpeed * dt;
            const float radians = NS::ToRadians(NS::Degrees{degrees}).value;
            const NS::Quaternion turn = NS::Quaternion::CreateFromAxisAngle(m_spinAxis, radians);
            // 既に回った姿勢の後に今の軸の回転を足す
            m_spin = m_spin * turn;
            m_spin.Normalize();
            m_spinDegreesThisFrame = degrees;

            renderer->SetLocalRotation(m_spin);
        }

        void PlayerAppearance::ShowLook(NS::Model* renderer, NS::Mesh* mesh, const NS::Vector3& scale) noexcept
        {
            if (!renderer->SetLocalScale(scale))
            {
                NS_LOG_WARN(Game,
                            "PlayerAppearance: 姿の倍率が有限の正でなく、書かなかった: ({}, {}, {})",
                            scale.x,
                            scale.y,
                            scale.z);
            }
            renderer->SetMesh(mesh);
        }
    }
}
