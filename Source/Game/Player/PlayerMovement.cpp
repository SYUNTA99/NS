#include "Game/Player/PlayerActor.h"

#include "Game/Player/ReboundDirections.h"
#include "Game/Player/PlayerAcceleration.h"
#include "Game/Player/PlayerAppearance.h"
#include "Game/Player/PlayerJudges.h"
#include "Game/Player/PlayerParams.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "Game/Player/PlayerInput.h"

#include <algorithm>
#include <cmath>

namespace
{
    NS::Vector3 RotateHorizontal(const NS::Vector3& from, float radians) noexcept
    {
        const float c = std::cos(radians);
        const float s = std::sin(radians);
        return NS::Vector3{from.x * c + from.z * s, 0.0f, -from.x * s + from.z * c};
    }

    NS::Vector3 TurnHorizontalToward(const NS::Vector3& from, const NS::Vector3& to, float maxRadians) noexcept
    {
        const float angle = NS::SignedHorizontalAngle(from, to);
        if (std::abs(angle) <= maxRadians)
        {
            return to;
        }
        float step = maxRadians;
        if (angle < 0.0f)
        {
            step = -maxRadians;
        }
        return RotateHorizontal(from, step);
    }
}

void PlayerActor::MoveBody(float dt) noexcept
{
    NS::Vector3 target{};
    if (NS::TryNormalizeHorizontal(m_charaCtrl->LateralVelocity(), target))
    {
        NS::Vector3 current{};
        if (m_params->m_turnSpeed > 0.0f && NS::TryNormalizeHorizontal(m_facingDir, current))
        {
            const float maxTurn = NS::ToRadians(NS::Degrees{m_params->m_turnSpeed * dt}).value;
            m_facingDir = TurnHorizontalToward(current, target, maxTurn);
        }
        else
        {
            m_facingDir = target;
        }
    }

    m_airDash.m_intended = m_charaCtrl->Velocity();
    m_charaCtrl->Move(dt, m_params->m_maxStepHeight, MoveMaxSlopeRadians());
    if (m_charaCtrl->WasGrounded() && !m_charaCtrl->IsGrounded())
    {
        m_landingCue.Allow();
    }
    else if (!m_charaCtrl->WasGrounded() && m_charaCtrl->IsGrounded())
    {
        m_landingCue.Request(m_params->m_landActionMinInterval);
    }
    SyncGroundState();
    TryBeginTerrainRebound();
    // 着地したフレームだけで見ると、反動の状態のまま接地して後から歩きへ戻った時に戻らないので、接地しているフレームごとに見る
    if (m_charaCtrl->IsGrounded() && !IsDashRebounding())
    {
        EndReboundChain();
    }
}

void PlayerActor::SyncGroundState() noexcept
{
    if (!m_charaCtrl->IsGrounded())
    {
        return;
    }
    if (!m_charaCtrl->WasGrounded())
    {
        RestoreOnLanding();
    }
    else
    {
        RestoreWhileGrounded();
    }
}

void PlayerActor::RestoreOnLanding() noexcept
{
    m_jumpsRemaining = 1;
    m_airControlReturning = false;
    RestoreWhileGrounded();
}

void PlayerActor::RestoreWhileGrounded() noexcept
{
    // 次のフレームの頭で 1 引いてから比べるので、宙の m_coyoteFrames フレームを跳べるように 1 を足す
    m_coyoteTimer = m_params->m_coyoteFrames + 1;
    m_airDash.m_remaining = 1;
}

void PlayerActor::TickTimers() noexcept
{
    NS::CharaCtrl& body = *m_charaCtrl;
    m_bufferTimer = std::max(0, m_bufferTimer - 1);
    if (m_input->JumpPressed())
    {
        // 押したフレームの後に m_jumpBufferFrames フレームを残す
        m_bufferTimer = m_params->m_jumpBufferFrames + 1;
    }

    const bool inAir = !body.IsGrounded();
    if (inAir)
    {
        m_coyoteTimer = std::max(0, m_coyoteTimer - 1);
    }
}

bool PlayerActor::TryStickDirection(NS::Vector3& outDirection) const noexcept
{
    return PlayerFunc::JudgeMoveInput(m_input->DesiredSpeedScale(), m_params->StickDeadzone()) &&
           NS::TryNormalizeHorizontal(m_input->DesiredDirection(), outDirection);
}

bool PlayerActor::TryMoveInput(NS::Vector3& outDirection, float& outTopSpeed) const noexcept
{
    if (!TryStickDirection(outDirection))
    {
        return false;
    }
    outTopSpeed = std::max(MaxSpeed() * m_input->DesiredSpeedScale(), m_params->m_walkSpeed);
    return true;
}

NS::Vector3 PlayerActor::SnappedStickInWorld() const noexcept
{
    return ReboundFunc::SnapHorizontalDirection(m_input->DesiredDirection(), m_params->m_reboundStickDivisions);
}

void PlayerActor::AccelerateToInputDirection(float dt) noexcept
{
    NS::CharaCtrl& body = *m_charaCtrl;
    NS::Vector3 direction{};
    float topSpeed = 0.0f;
    if (!TryMoveInput(direction, topSpeed))
    {
        return;
    }
    // 失敗の跳ね返りは小さい速さなので、すぐ動かせるとスティックで打ち消せて、押し戻される形が見えない
    if (IsWaitingAfterMissedRebound())
    {
        return;
    }
    if (!body.IsGrounded())
    {
        direction = SnappedStickInWorld();
        direction.Normalize();
    }

    float acceleration = m_params->m_airAcceleration;
    float turningDrag = m_params->m_turningDrag;
    if (body.IsGrounded())
    {
        acceleration = m_params->m_acceleration;
    }
    else if (m_airControlReturning)
    {
        const int frames = m_params->m_airControlReturnFrames;
        float t = 1.0f;
        if (frames > 0)
        {
            t = std::clamp(static_cast<float>(m_airControlReturnElapsed) / static_cast<float>(frames), 0.0f, 1.0f);
        }
        const float scale = t * t * (3.0f - 2.0f * t);
        acceleration *= scale;
        turningDrag *= scale;
    }
    PlayerFunc::Accelerate(&body, direction, turningDrag, acceleration, topSpeed, dt);
}

void PlayerActor::StartAirControlReturn() noexcept
{
    m_airControlReturning = true;
    m_airControlReturnElapsed = 0;
}

void PlayerActor::AdvanceAirControlReturn() noexcept
{
    if (!m_airControlReturning || IsWaitingAfterMissedRebound())
    {
        return;
    }
    ++m_airControlReturnElapsed;
    if (m_airControlReturnElapsed >= m_params->m_airControlReturnFrames)
    {
        m_airControlReturning = false;
    }
}

void PlayerActor::ApplyFriction(float dt) noexcept
{
    PlayerFunc::Decelerate(m_charaCtrl.get(), m_params->m_friction, dt);
}

void PlayerActor::ApplyBrake(float dt) noexcept
{
    PlayerFunc::Decelerate(m_charaCtrl.get(), m_params->m_deceleration, dt);
}

void PlayerActor::Jump(float) noexcept
{
    NS::CharaCtrl& body = *m_charaCtrl;
    if (PlayerFunc::JudgeJump(
            body.IsGrounded(), m_coyoteTimer, m_jumpsRemaining, m_input->JumpPressed(), m_bufferTimer))
    {
        LaunchJump();
    }
}

void PlayerActor::LaunchJump() noexcept
{
    m_charaCtrl->SetVerticalVelocity(m_params->m_jumpImpulse);
    // 呼ぶのは JudgeJump が跳べる回数を 1 以上と確かめた後だけ
    --m_jumpsRemaining;
    m_bufferTimer = 0;
    m_coyoteTimer = 0;
    StartJumpAction();
    m_landingCue.Allow();
}

void PlayerActor::CutJumpRelease() noexcept
{
    NS::CharaCtrl& body = *m_charaCtrl;
    if (m_prevJumpHeld && !m_input->JumpHeld() && body.VerticalVelocity() > 0.0f)
    {
        body.SetVerticalVelocity(body.VerticalVelocity() * m_params->m_jumpReleaseScale);
    }
}

void PlayerActor::Gravity(float dt) noexcept
{
    NS::CharaCtrl& body = *m_charaCtrl;
    body.Gravity(m_params->GravityAt(body.VerticalVelocity()), dt);
}

void PlayerActor::SetCurled(bool curled) noexcept
{
    ChangeCurled(curled);
}

bool PlayerActor::IsCurled() const noexcept
{
    return m_charaCtrl->IsSphereShape();
}

void PlayerActor::ChangeCurled(bool curled) noexcept
{
    NS::CharaCtrl& charaCtrl = *m_charaCtrl;
    if (curled == IsCurled())
    {
        return;
    }
    charaCtrl.SetSphereShape(curled);
    if (curled)
    {
        m_appearance->Curl(m_model.get());
    }
    else
    {
        m_appearance->Uncurl(m_model.get());
    }
    // 半長ぶんルートを上げ下げして、立ち姿と玉の当たりの下端を揃える
    float rise = charaCtrl.StandingHalfHeight();
    if (curled)
    {
        rise = -rise;
    }
    // TODO: 低い天井で立ち姿へ戻す検査は無い。現在のコースでは次の接触解決に任せる
    // 形の変更を動きとして補間しないよう、前フレームの位置もずらす
    Transform().ShiftPosition(NS::Vector3{0.0f, rise, 0.0f});
}

void PlayerActor::UncurlWhenSettled() noexcept
{
    NS::CharaCtrl& body = *m_charaCtrl;
    if (!IsCurled())
    {
        return;
    }
    if (!body.IsGrounded())
    {
        return;
    }
    // 床の上でダッシュしても、床の上で返っても、その間は玉のまま
    if (IsAirDashing() || IsDashRebounding())
    {
        return;
    }
    // 反動が始まった直後のフレームは接地のフラグが残ったまま上向きの速度が入る
    if (body.VerticalVelocity() > 0.0f)
    {
        return;
    }
    ChangeCurled(false);
}
