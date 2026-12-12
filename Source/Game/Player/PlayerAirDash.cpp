#include "Game/Player/PlayerActor.h"

#include "Game/Scene/GameScene.h"
#include "Game/Player/ReboundDirections.h"
#include "Game/Player/ReboundPreview.h"
#include "Game/Player/PlayerAcceleration.h"
#include "Game/Player/PlayerJudges.h"
#include "Game/Player/PlayerParams.h"
#include "Game/Player/PlayerActionEffects.h"
#include "Game/Player/States/AirDashPlayerState.h"
#include "Game/Player/States/BrakePlayerState.h"
#include "Game/Player/States/DashReboundPlayerState.h"
#include "Game/Player/States/FallPlayerState.h"
#include "Game/Player/States/IdlePlayerState.h"
#include "Game/Player/States/WalkPlayerState.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "NSlib/CoreRender/DebugDraw.h"
#include "NSlib/Phys/JoltCharacter.h"
#include "NSlib/Phys/PhysicsSystem.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    std::string_view AirDashActionName() noexcept
    {
        return "AirDash";
    }
}

bool PlayerActor::CanStartAirDash() const noexcept
{
    return m_airDash.m_pressed && AcceptsAirDash();
}

bool PlayerActor::AcceptsAirDash() const noexcept
{
    if (m_airDash.m_remaining <= 0)
    {
        return false;
    }
    if (IsDashRebounding())
    {
        // 待ちの間の押しは ObserveBufferedReboundPress が次の壁への先行入力に数える
        return m_airDash.m_steerStarted && m_airDash.m_reboundFrames > m_params->m_reboundDashWaitFrames;
    }
    return IsInAirDashStartState();
}

bool PlayerActor::BeginAirDash() noexcept
{
    // 速さが 0 のダッシュは、終了フレームも来ないので宙で止まったまま抜けられない
    const float speed = AirDashSpeed();
    if (!NS::IsPositive(speed))
    {
        NS_LOG_WARN("エアダッシュを始められない: {} のフレーム数か距離が 0 以下", ActorFileName());
        return false;
    }
    const NS::Vector3 direction = AirDashStartDirection();
    m_airDash.m_direction = direction;
    m_airDash.m_reboundPressed = false;
    m_airDash.m_remaining = m_airDash.m_remaining - 1;
    m_airDash.m_missedFrames = -1;
    m_facingDir = direction;
    CurlKeepingTheBodyCenter();
    StartAirControlReturn();
    // 状態に入るのがヒットストップで遅れても、面に当たった時の反発速度がこの保存値を読む
    m_airDash.m_dashSpeed = speed;
    m_airDash.m_speedBeforeDash = m_charaCtrl->Velocity().Length();
    m_charaCtrl->SetVelocity(direction * speed);
    (void)m_states->Change<AirDashPlayerState>();
    return true;
}

void PlayerActor::CurlKeepingTheBodyCenter() noexcept
{
    const bool curlInAir = !IsCurled() && !m_charaCtrl->IsGrounded();
    SetCurled(true);
    if (curlInAir)
    {
        Transform().ShiftPosition(NS::Vector3{0.0f, m_charaCtrl->StandingHalfHeight(), 0.0f});
    }
}

NS::Vector3 PlayerActor::AirDashStartDirection() const noexcept
{
    // 反動のためにスティックを回している最中に押した時は、回し始める前の向きへ出す
    NS::Vector3 direction{};
    if (m_airDash.m_stickMoving && NS::TryNormalizeHorizontal(m_airDash.m_steadyDirection, direction))
    {
        return direction;
    }
    if (!TryStickDirection(direction) && !NS::TryNormalizeHorizontal(m_facingDir, direction))
    {
        NS_ASSERT(OwningScene() != nullptr, "シーンに居ない");
        direction = OwningScene()->GetCameraManager()->ForwardHorizontal();
    }
    return direction;
}

#if !defined(NS_SHIPPING)
void PlayerActor::UpdateReboundPreview()
{
    m_reboundPreview->Hide();
    const std::vector<NS::Vector3> table = ReboundTable();
    // 曲げられる先は、ヒットストップ終了時に ChooseReboundDirection が選べる向きと同じ検査で選ぶ
    const auto showArrows = [this, &table](const NS::Vector3& origin, const ReboundHit& rebound) {
        ReboundPreviewArrows arrows{.origin = origin, .assigned = rebound.assigned};
        if (m_params->m_reboundUsesReflection)
        {
            arrows.assignedOnTable = ReboundFunc::IsTableDirection(table, rebound.assigned);
            // 反射から決める間は、今のスティックで曲げた向きの 1 本だけが曲げられる先
            const NS::Vector3 bent = BendReboundByStick(rebound.assigned, rebound.normal);
            if (!NS::IsNearlyParallel(bent, rebound.assigned))
            {
                arrows.choices.push_back(bent);
            }
            m_reboundPreview->Show(arrows);
            return;
        }
        const ScreenAxes screen = ReboundScreenAxes();
        const ReboundChoiceLimits limits = ReboundLimits();
        for (const NS::Vector3& candidate : table)
        {
            if (ReboundFunc::CanShiftReboundTo(candidate, rebound, screen, limits))
            {
                arrows.choices.push_back(candidate);
            }
        }
        m_reboundPreview->Show(arrows);
    };

    // 当たった後のヒットストップ中は、スティックで向きを選ぶ時なので、当たった面の矢印をヒットストップ終了時に選ぶまで出し続ける
    if (IsDashRebounding() && !m_airDash.m_reboundChosen)
    {
        const TerrainReboundRecord& last = m_airDash.m_last;
        showArrows(last.point - last.normal * m_charaCtrl->CapsuleRadius(),
                   ReboundHit{.assigned = last.assigned, .normal = last.normal, .incoming = last.incoming});
        return;
    }

    NS::Vector3 direction{};
    float reach = m_params->m_airDashDistance;
    if (IsAirDashing())
    {
        // 壁に沿って滑る間は出た向きと速度の向きが違うので、実際に進んでいる速度の向きの先を調べる
        direction = m_charaCtrl->Velocity();
        const float speed = direction.Length();
        if (!NS::HasPositiveMagnitude(speed))
        {
            return;
        }
        direction /= speed;
        // ダッシュが終わった後に触れた壁は反動にならないので、残りフレームで進む距離までだけ調べる
        const std::optional<int> left = AirDashStepsLeft();
        if (left.has_value())
        {
            reach = m_airDash.m_dashSpeed * NS::FrameTimer::FixedDelta() * static_cast<float>(*left);
        }
    }
    else if (AcceptsAirDash())
    {
        direction = AirDashStartDirection();
    }
    else
    {
        return;
    }

    NS::Phys::Capsule ball = m_charaCtrl->WorldCapsule();
    if (!IsCurled())
    {
        if (m_charaCtrl->IsGrounded())
        {
            ball.center.y -= m_charaCtrl->CapsuleHalfHeight();
        }
        ball.halfHeight = 0.0f;
    }
    NS::Phys::CapsuleCastHit hit{};
    NS_ASSERT(OwningScene() != nullptr, "シーンに居ないアクターで反動を下見している");
    if (!OwningScene()->Physics().CastCapsule(ball, direction, reach, m_params->m_reboundMinFacing, hit))
    {
        return;
    }
    NS::Vector3 assigned{};
    if (!ReboundBaseDirection(direction, hit.normal, assigned))
    {
        return;
    }
    showArrows(hit.point, ReboundHit{.assigned = assigned, .normal = hit.normal, .incoming = direction});
}
#endif

float PlayerActor::AirDashSpeed() const noexcept
{
    // フレーム数が 0 以下なら割らない
    if (m_params->m_airDashFrames <= 0)
    {
        return 0.0f;
    }
    return m_params->m_airDashDistance /
           (static_cast<float>(m_params->m_airDashFrames) * NS::FrameTimer::FixedDelta());
}

std::optional<int> PlayerActor::AirDashStepsLeft() const noexcept
{
    // 移る予約の間のフレーム数は uint32 の最大で、まだ今のダッシュのフレームではない
    const NS::IStateMachine* machine = GetStateMachine();
    if (machine == nullptr)
    {
        return std::nullopt;
    }
    const NS::uint32 steps = machine->StepCount();
    if (steps == std::numeric_limits<NS::uint32>::max())
    {
        return std::nullopt;
    }
    return std::max(m_params->m_airDashFrames - static_cast<int>(steps), 0);
}

bool PlayerActor::IsAirDashOver() const noexcept
{
    const std::optional<int> left = AirDashStepsLeft();
    if (!left.has_value() || *left != 0)
    {
        return false;
    }
    // 深く落ちている間は、フィールドのフレーム数を過ぎても床に着くまで続ける
    return !IsAirDashFallingDeep();
}

bool PlayerActor::IsAirDashFallingDeep() const noexcept
{
    if (m_charaCtrl->IsGrounded())
    {
        return false;
    }
    const NS::Vector3 velocity = m_charaCtrl->Velocity();
    const float speed = velocity.Length();
    if (!NS::HasPositiveMagnitude(speed))
    {
        return false;
    }
    return -velocity.y / speed >= m_params->m_airDashFallReboundMinFacing;
}

void PlayerActor::StartAirDashAction() noexcept
{
    // 速さは状態に入った時に保存し、途中でフィールドを書き換えても変えない
    m_airDash.m_dashSpeed = AirDashSpeed();
    (void)StartStateAction(AirDashActionName());
}

void PlayerActor::KeepAirDashSpeed(float dt) noexcept
{
    NS::Vector3 velocity = m_airDash.m_direction * m_airDash.m_dashSpeed;
    if (!m_charaCtrl->IsGrounded())
    {
        velocity.y = m_charaCtrl->Velocity().y - m_params->m_airDashGravity * dt;
    }
    m_charaCtrl->SetVelocity(velocity);
}

void PlayerActor::KeepAirDashExitSpeed() noexcept
{
    NS::Vector3 velocity = m_airDash.m_direction * m_params->m_airDashExitSpeed;
    velocity.y = m_charaCtrl->Velocity().y;
    m_charaCtrl->SetVelocity(velocity);
}

void PlayerActor::UpdateDashRebound(float dt) noexcept
{
    // ヒットストップ中は状態機械が回らないので、反動の最初のフレームがヒットストップ終了直後のフレームになる
    if (!m_airDash.m_reboundChosen)
    {
        ChooseReboundAtRelease();
    }
    if (m_airDash.m_reboundMissed)
    {
        // 失敗の反動は ChooseReboundAtRelease が落下の状態へ移した
        return;
    }
    ++m_airDash.m_reboundFrames;
    TurnReboundTowardChosen();
    const int lock = m_params->m_reboundLockFrames;
    // 操作なしの段は、床の上で返っても段のフレーム数まで続ける
    if (m_airDash.m_reboundFrames <= lock)
    {
        return;
    }
    if (PlayerFunc::JudgeLand(m_charaCtrl->IsGrounded(), m_charaCtrl->VerticalVelocity()))
    {
        ChangeToWalkOrFall();
        return;
    }
    if (!m_airDash.m_steerStarted)
    {
        m_airDash.m_steerStarted = true;
        m_airDash.m_remaining = 1;
    }
    const int steerEnd = m_params->m_reboundSteerEndFrames;
    if (m_airDash.m_reboundFrames >= steerEnd)
    {
        (void)m_states->Change<FallPlayerState>();
        return;
    }

    m_charaCtrl->Gravity(-m_params->m_dashReboundGravity, dt);
    PlayerFunc::Decelerate(m_charaCtrl.get(), m_params->m_dashReboundDeceleration, dt);

    const NS::Vector3 velocity = m_charaCtrl->Velocity();
    const float speed = velocity.Length();
    if (NS::IsNearlyZero(speed))
    {
        return;
    }
    const NS::Vector3 current = velocity / speed;
    NS::Vector3 target{};
    if (m_params->m_reboundUsesReflection)
    {
        // 反射から決める間は、ヒットストップ終了後の曲げと同じ読み方で入力を読む
        target = BendReboundByStick(current, m_airDash.m_last.normal);
        if (NS::IsNearlyParallel(current, target))
        {
            return;
        }
    }
    else
    {
        // 目標は当たった直後の入力補正と同じく画面で倒した向きで、前に倒すと画面の上へ曲がる
        if (m_input->DesiredSpeedScale() < m_params->StickDeadzone())
        {
            return;
        }
        const ScreenAxes screen = ReboundScreenAxes();
        target = ReboundFunc::ShiftInputOnScreen(
            current, screen.right, screen.up, screen.forward, m_input->StickRight(), m_input->StickForward());
        if (NS::IsNearlyZero(target))
        {
            return;
        }
        target.Normalize();
    }
    const float limitRatio = std::min(m_params->m_reboundSteerLimitRatio, std::nextafter(0.5f, 0.0f));
    const float limit = ReboundFunc::DirectionStepRadians(m_params->m_reboundTableDivisions) * std::max(limitRatio, 0.0f);
    const int span = steerEnd - lock;
    float progress = 1.0f;
    if (span > 0)
    {
        progress =
            std::clamp(static_cast<float>(m_airDash.m_reboundFrames - lock) / static_cast<float>(span), 0.0f, 1.0f);
    }
    const float rate = NS::ToRadians(NS::Degrees{m_params->m_reboundSteerMaxDegreesPerSecond}).value;
    const float step = std::min(rate * progress * dt, limit - m_airDash.m_steeredRadians);
    if (!NS::IsPositive(step))
    {
        return;
    }
    const NS::Vector3 turned = ReboundFunc::TurnToward(current, target, step);
    m_airDash.m_steeredRadians += NS::AngleBetweenUnit(current, turned);
    m_charaCtrl->SetVelocity(turned * speed);
}

void PlayerActor::TurnReboundTowardChosen() noexcept
{
    const TerrainReboundRecord& hit = m_airDash.m_last;
    // 向きを変えなかった反動は、当たったフレームに掛けた速度のまま触らない
    if (NS::IsNearlyParallel(hit.assigned, hit.shifted))
    {
        return;
    }
    int bendFrames = 0;
    if (m_params->m_reboundUsesReflection)
    {
        bendFrames = m_params->m_reboundBendFrames;
    }
    const int end = std::max(std::min(bendFrames, m_params->m_reboundLockFrames), 1);
    if (m_airDash.m_reboundFrames > end)
    {
        return;
    }
    const float speed = m_charaCtrl->Velocity().Length();
    if (!NS::HasPositiveMagnitude(speed))
    {
        return;
    }
    const float whole = NS::AngleBetweenUnit(hit.assigned, hit.shifted);
    const float turned = whole * static_cast<float>(m_airDash.m_reboundFrames) / static_cast<float>(end);
    m_charaCtrl->SetVelocity(ReboundFunc::TurnToward(hit.assigned, hit.shifted, turned) * speed);
}

bool PlayerActor::ReboundBaseDirection(const NS::Vector3& incoming,
                                       const NS::Vector3& normal,
                                       NS::Vector3& outDirection) const noexcept
{
    if (m_params->m_reboundUsesReflection)
    {
        NS::Vector3 reflected{};
        if (!ReboundFunc::ReflectedReboundDirection(incoming, normal, m_params->ReboundMinLeaveRadians(), reflected))
        {
            return false;
        }
        outDirection = ReboundFunc::SnapTowardTable(
            ReboundTable(),
            reflected,
            normal,
            NS::ToRadians(NS::Degrees{m_params->m_reboundSnapFullDegrees}).value,
            NS::ToRadians(NS::Degrees{m_params->m_reboundSnapBlendDegrees}).value,
            m_params->ReboundMinLeaveRadians());
        return true;
    }
    return ReboundFunc::AssignReboundDirection(ReboundTable(), incoming, normal, outDirection);
}

NS::Vector3 PlayerActor::BendReboundByStick(const NS::Vector3& base, const NS::Vector3& normal) const noexcept
{
    if (m_input->DesiredSpeedScale() < m_params->StickDeadzone())
    {
        return base;
    }
    // そろえるのは下の SnapTowardTable の 1 回だけ
    NS::Vector3 input = ReboundFunc::TurnIntoSurfaceUpward(m_input->DesiredDirection(), normal);
    if (NS::IsNearlyZero(input))
    {
        return base;
    }
    input.Normalize();
    input = ReboundFunc::SnapTowardTable(
        ReboundTable(),
        input,
        input,
        NS::ToRadians(NS::Degrees{m_params->m_reboundSnapFullDegrees}).value,
        NS::ToRadians(NS::Degrees{m_params->m_reboundSnapBlendDegrees}).value,
        -NS::PI / 2.0f);
    return ReboundFunc::BendReboundTowardInput(
        base,
        input,
        normal,
        m_params->m_reboundInputStrength,
        m_params->ReboundMinLeaveRadians());
}

float PlayerActor::MoveMaxSlopeRadians() const noexcept
{
    // 登れない坂に触れていると、離れる向きへ飛ぶ時でも水平に坂へ向かう分が消え、選んだ向きと速さで飛ばない
    if (IsDashRebounding() && m_airDash.m_reboundChosen &&
        m_airDash.m_reboundFrames <= m_params->m_reboundLockFrames &&
        NS::HasPositiveMagnitude(NS::Dot(m_charaCtrl->Velocity(), m_airDash.m_last.normal)))
    {
        return m_params->ReboundLeaveMaxSlopeRadians();
    }
    return m_params->MaxSlopeRadians();
}

void PlayerActor::TryBeginTerrainRebound() noexcept
{
    if (!m_charaCtrl->IsBlocked())
    {
        return;
    }
    NS::Vector3 incoming = m_airDash.m_intended;
    const float speed = incoming.Length();
    if (!NS::HasPositiveMagnitude(speed))
    {
        return;
    }
    const bool dashing = IsAirDashing();
    // ヒットストップ中の押しで飛び出してから着地するまでは、落下の状態でも、速いまま当たれば反動にする
    const bool carriesMomentum = m_airDash.m_reboundChain > 0 && speed >= m_params->m_reboundMomentumMinSpeed;
    if (!dashing && !IsDashRebounding() && !carriesMomentum)
    {
        return;
    }
    incoming /= speed;
    const NS::Vector3 normal = m_charaCtrl->BlockNormal();
    const float fallenFacing = -NS::Dot(incoming, normal);
    bool counted = fallenFacing >= m_params->m_reboundMinFacing;
    bool fellOntoFloor = false;
    if (dashing)
    {
        // エアダッシュ中の当て方は、落ちた分を含まないダッシュの向きで見る
        const bool facedByDashWay = -NS::Dot(m_airDash.m_direction, normal) >= m_params->m_reboundMinFacing;
        counted = facedByDashWay || fallenFacing >= m_params->m_airDashFallReboundMinFacing;
        // ダッシュの向きで当たった壁と坂は、反発方向もダッシュの向きから決める
        if (facedByDashWay)
        {
            incoming = m_airDash.m_direction;
        }
        fellOntoFloor = !facedByDashWay && NS::Phys::IsWalkableNormal(normal.y, m_params->MaxSlopeRadians());
    }
    else
    {
        // 反動で飛んでいる途中に当たった時も、反発方向は落ちた分を含まない水平の向きから決める
        NS::Vector3 level{};
        if (NS::TryNormalizeHorizontal(m_airDash.m_intended, level) &&
            -NS::Dot(level, normal) >= m_params->m_reboundMinFacing)
        {
            incoming = level;
        }
    }
    if (!counted)
    {
        return;
    }
    if (!dashing && NS::Phys::IsWalkableNormal(normal.y, m_params->MaxSlopeRadians()))
    {
        return;
    }
    float baseSpeed = speed;
    if (dashing)
    {
        // エアダッシュで当てた時は、ダッシュの速さから決めた速さに、ダッシュの速さを超えた分の勢いを足す
        const float carried = std::max(speed, m_airDash.m_speedBeforeDash);
        const float extra = std::max(carried - m_airDash.m_dashSpeed, 0.0f);
        baseSpeed = m_airDash.m_dashSpeed * m_params->m_terrainReboundSpeedScale +
                    extra * m_params->m_reboundImpactSpeedScale;
    }
    baseSpeed = std::min(baseSpeed, m_params->ReboundMaxSpeedAt(m_airDash.m_reboundChain + 1));
    NS::Vector3 assigned{};
    // 深く落ちて床に当たった時は、落ちた分を含む速度の反射を使わない
    if (!fellOntoFloor || !FloorReboundDirection(normal, assigned))
    {
        if (!ReboundBaseDirection(incoming, normal, assigned))
        {
            return;
        }
    }
    BeginTerrainRebound(incoming, normal, assigned, baseSpeed);
}

bool PlayerActor::FloorReboundDirection(const NS::Vector3& normal, NS::Vector3& outDirection) const noexcept
{
    NS::Vector3 along = m_airDash.m_direction - normal * NS::Dot(m_airDash.m_direction, normal);
    if (NS::IsNearlyZero(along))
    {
        return false;
    }
    along.Normalize();
    const float radians = NS::ToRadians(NS::Degrees{m_params->m_floorReboundLeaveDegrees}).value;
    outDirection = along * std::cos(radians) + normal * std::sin(radians);
    return true;
}

void PlayerActor::BeginTerrainRebound(const NS::Vector3& incoming,
                                      const NS::Vector3& normal,
                                      const NS::Vector3& assigned,
                                      float baseSpeed) noexcept
{

    const float facing = std::min(-NS::Dot(incoming, normal), 1.0f);
    m_airDash.m_reboundPressed = false;
    m_airDash.m_reboundMissed = false;
    m_airDash.m_missedFrames = -1;
    const float speed = baseSpeed;
    m_charaCtrl->SetVelocity(assigned * speed);

    NS::Vector3 reflected = ReboundFunc::ReflectAcross(incoming, normal);
    reflected.Normalize();
    m_airDash.m_last = TerrainReboundRecord{.point = Transform().Position(),
                                                        .incoming = incoming,
                                                        .normal = normal,
                                                        .reflected = reflected,
                                                        .assigned = assigned,
                                                        .shifted = assigned,
                                                        .facing = facing,
                                                        .speed = speed};
    m_airDash.m_reboundCount = m_airDash.m_reboundCount + 1;
    m_airDash.m_reboundFrames = 0;
    m_airDash.m_steeredRadians = 0.0f;
    m_airDash.m_steerStarted = false;
    m_airDash.m_reboundChosen = false;
    m_airDash.m_reboundStopFrames = 1;
    StartAirControlReturn();
    (void)m_states->Change<DashReboundPlayerState>();
    (void)StartCue("ReboundSound");
    const NS::Vector3 contact = Transform().Position() - normal * m_charaCtrl->CapsuleRadius();
    if (!m_params->m_reboundUsesReflection)
    {
        // 入力が合ったかはヒットストップ終了時まで分からないので、当たったフレームの演出は当て方だけで選ぶ
        std::string_view name = "地形の反動[弱い]";
        if (facing >= m_params->m_reboundFullFacing)
        {
            name = "地形の反動[全部]";
        }
        StartTerrainReboundCue(contact, name);
    }
    else
    {
        // 当たったフレームは押しがまだ無いので、失敗の演出で始まる
        StartTerrainReboundCue(contact, ReflectedReboundCueName());
    }
    RequestHitStop(m_params->m_reboundStopMinFrames);
    // 当たる少し前の押しは、当たったこのフレームの押しに数える
    const int sincePress = m_airDash.m_framesSincePress;
    m_airDash.m_framesSincePress = -1;
    if (m_params->m_reboundUsesReflection && sincePress >= 0 && sincePress <= m_params->m_reboundBufferFrames)
    {
        AcceptReboundPress(true);
    }
}

void PlayerActor::ObserveBufferedReboundPress() noexcept
{
    // エアダッシュを始める押しは数えない。近くの壁でも、もう 1 回押す 2 連打で成功させる
    const bool startsDash = AcceptsAirDash();
    // 止めの中の押しは ObserveReboundPress がその場で受ける
    const bool inStop = IsDashRebounding() && !m_airDash.m_reboundChosen;
    if (m_airDash.m_pressed && !startsDash && !inStop)
    {
        m_airDash.m_framesSincePress = 0;
        return;
    }
    if (m_airDash.m_pressed && startsDash)
    {
        m_airDash.m_framesSincePress = -1;
        return;
    }
    if (m_airDash.m_framesSincePress < 0)
    {
        return;
    }
    // 受ける長さを過ぎた押しは忘れる
    m_airDash.m_framesSincePress = m_airDash.m_framesSincePress + 1;
    if (m_airDash.m_framesSincePress > m_params->m_reboundBufferFrames)
    {
        m_airDash.m_framesSincePress = -1;
    }
}

void PlayerActor::ObserveReboundPress() noexcept
{
    // 受けるのは、当たってから向きを選ぶまでの最初の押しだけ
    if (!m_airDash.m_pressed || !m_params->m_reboundUsesReflection || !IsDashRebounding() ||
        m_airDash.m_reboundChosen || m_airDash.m_reboundPressed)
    {
        return;
    }
    AcceptReboundPress(false);
}

void PlayerActor::AcceptReboundPress(bool buffered) noexcept
{
    // 当たったフレームに始めた失敗の演出を、押したこのフレームに成功の演出へ替える
    m_airDash.m_reboundPressed = true;
    const TerrainReboundRecord& hit = m_airDash.m_last;
    StartTerrainReboundCue(hit.point - hit.normal * m_charaCtrl->CapsuleRadius(), ReflectedReboundCueName());
    // 数を増やすのは飛び出すフレームなので、この押しが成功になった時の数で段階を選ぶ
    const int chain = m_airDash.m_reboundChain + 1;
    StartReboundChainCues("地形の反動の追加", chain);
    m_ghost->ScaleOpacity(m_params->ReboundGhostScaleAt(chain));
    // 当たる前の押しは当たったフレームに受けるので、押しの後のフレーム数で止めると当たってすぐに飛び出し、成功が見えない
    if (buffered)
    {
        OverrideHitStop(m_params->m_reboundBufferedStopFrames);
        return;
    }
    // 残りのヒットストップを捨てて、押したフレームを入れて決まったフレーム数だけ止める
    OverrideHitStop(m_params->ReboundPressStopFramesAt(chain));
}

void PlayerActor::AdvanceMissedFrames() noexcept
{
    if (m_airDash.m_missedFrames < 0)
    {
        return;
    }
    // 床の上から壁へ出すと失敗の次のフレームに着地するので、着地では数えるのをやめない
    if (!IsInAirDashStartState() || m_airDash.m_missedFrames > m_params->m_reboundMissedControlWaitFrames)
    {
        m_airDash.m_missedFrames = -1;
        return;
    }
    m_airDash.m_missedFrames = m_airDash.m_missedFrames + 1;
}

bool PlayerActor::IsWaitingAfterMissedRebound() const noexcept
{
    return !m_charaCtrl->IsGrounded() && m_airDash.m_missedFrames >= 0 &&
           m_airDash.m_missedFrames < m_params->m_reboundMissedControlWaitFrames;
}

bool PlayerActor::IsInAirDashStartState() const noexcept
{
    return m_states->IsCurrent<IdlePlayerState>() || m_states->IsCurrent<WalkPlayerState>() ||
           m_states->IsCurrent<FallPlayerState>() || m_states->IsCurrent<BrakePlayerState>();
}

void PlayerActor::ObserveStick() noexcept
{
    const NS::Vector3 stick{m_input->StickRight(), 0.0f, m_input->StickForward()};
    m_airDash.m_stickMoving = (stick - m_airDash.m_prevStick).Length() > m_params->m_reboundStopStickChange;
    m_airDash.m_prevStick = stick;
    if (m_airDash.m_stickMoving)
    {
        return;
    }
    // 真ん中から入力し始めた時は止まっていた向きが無いので、押せば入力した向きへ出る
    NS::Vector3 direction{};
    if (!TryStickDirection(direction))
    {
        direction = NS::Vector3{};
    }
    m_airDash.m_steadyDirection = direction;
}

void PlayerActor::ExtendReboundStop() noexcept
{
    // 延ばすのは、地形に当たってから向きを選ぶまでの間だけ
    if (!IsDashRebounding() || m_airDash.m_reboundChosen)
    {
        return;
    }
    if (IsHitStopping())
    {
        m_airDash.m_reboundStopFrames = m_airDash.m_reboundStopFrames + 1;
    }
    // 1 フレーム足すのは、ヒットストップの最後のフレームか、ヒットストップが終わって向きを選ぶはずのフレームだけ
    if (!m_airDash.m_stickMoving || HitStopFramesRemaining() > 1 ||
        m_airDash.m_reboundStopFrames >= m_params->m_reboundStopMaxFrames)
    {
        return;
    }
    if (!IsHitStopping())
    {
        m_airDash.m_reboundStopFrames = m_airDash.m_reboundStopFrames + 1;
    }
    RequestHitStop(HitStopFramesRemaining() + 1);
}

void PlayerActor::HoldCameraForwardWhileReboundStickIsTilted() noexcept
{
    // カメラが回るかは自機から見えないので、回らない反動でも保つ
    NS::Vector3 direction{};
    const bool tilted = TryStickDirection(direction);
    // 保つのは反動の向きを選んだ後から、反動の状態を出るまで
    m_input->SetCameraForwardHeld(tilted && IsDashRebounding() && m_airDash.m_reboundChosen);
}

void PlayerActor::ChooseReboundAtRelease() noexcept
{
    m_airDash.m_reboundChosen = true;
    HoldCameraForwardWhileReboundStickIsTilted();
    if (m_params->m_reboundUsesReflection && !m_airDash.m_reboundPressed)
    {
        // 反射から決める時は、ヒットストップ中の押しが無い反動は失敗
        m_airDash.m_reboundMissed = true;
        m_airDash.m_missedFrames = 0;
        EndReboundChain();
        TerrainReboundRecord& missed = m_airDash.m_last;
        missed.speed = missed.speed * m_params->m_reboundMissedSpeedScale;
        m_charaCtrl->SetVelocity(-missed.incoming * missed.speed);
        StartReboundReleaseCue("地形の反動の明け[失敗]");
        SetCurled(false);
        (void)m_states->Change<FallPlayerState>();
        return;
    }
    const TerrainReboundRecord& hit = m_airDash.m_last;
    const ReboundChoice choice = ChooseReboundInput();
    // 当たったフレームが弱い束だった時に入力が合ったら、選んだこのフレームに強い演出へ替える
    bool full = hit.facing >= m_params->m_reboundFullFacing;
    if (m_params->m_reboundUsesReflection)
    {
        // 入力で向きを曲げる前の、当たったフレームの演出と同じ条件で選ぶ
        full = IsReflectedReboundFull();
    }
    else if (!full && choice.result == ReboundInputResult::Matched)
    {
        StartTerrainReboundCue(hit.point - hit.normal * m_charaCtrl->CapsuleRadius(), "地形の反動[全部]");
        full = true;
    }
    std::string_view release = "地形の反動の明け[弱い]";
    if (full)
    {
        release = "地形の反動の明け[全部]";
    }
    if (m_airDash.m_reboundPressed)
    {
        m_airDash.m_reboundChain = m_airDash.m_reboundChain + 1;
        (void)StartCue(ReboundFunc::PickByChainStage<std::string_view>(
            m_airDash.m_reboundChain, "ReboundSuccess1", "ReboundSuccess2", "ReboundSuccess3"));
    }
    else
    {
        EndReboundChain();
    }
    StartReboundReleaseCue(release);
    StartReboundChainCues("地形の反動の明けの追加", m_airDash.m_reboundChain);
    ApplyReboundChoice(choice);
}

void PlayerActor::EndReboundChain() noexcept
{
    m_airDash.m_reboundChain = 0;
}

void PlayerActor::StartReboundChainCues(std::string_view prefix, int chain) noexcept
{
    const NS::ActorAction* actions = GetActorAction();
    if (actions == nullptr || chain <= 0)
    {
        return;
    }
    // 段階が上がっても前の段階の演出は出し続けるので、1 回目から今の段階までを全部重ねる
    const int last = ReboundFunc::PickByChainStage(chain, 1, 2, 3);
    for (int stage = 1; stage <= last; ++stage)
    {
        const std::string name = std::format("{}[{} 回目]", prefix, stage);
        if (actions->FindCue(name) != nullptr)
        {
            StartReboundReleaseCue(name);
        }
    }
}

void PlayerActor::StartReboundReleaseCue(std::string_view name) noexcept
{
    const NS::Vector3 contact = Transform().Position() - m_airDash.m_last.normal * m_charaCtrl->CapsuleRadius();
    (void)StartCue(name, ReboundCueParams(contact));
}

NS::ActionPlayParams PlayerActor::ReboundCueParams(const NS::Vector3& contact)
{
    const auto positionBits = [](float coordinate) {
        return static_cast<NS::uint32>(static_cast<NS::int32>(std::lround(coordinate * 100.0f)));
    };
    std::seed_seq sequence{++m_reboundEffectSequence, positionBits(contact.x), positionBits(contact.y),
                           positionBits(contact.z)};
    std::array<NS::uint32, 1> seed{};
    sequence.generate(seed.begin(), seed.end());
    return {.origin = contact, .normal = m_airDash.m_last.normal,
            .bodyLength = 2.0f * m_charaCtrl->CapsuleRadius(), .seed = seed.front()};
}

std::string_view PlayerActor::ReflectedReboundCueName() const
{
    if (!m_airDash.m_reboundPressed)
    {
        return "地形の反動[失敗]";
    }
    if (IsReflectedReboundFull())
    {
        return "地形の反動[全部]";
    }
    return "地形の反動[弱い]";
}

bool PlayerActor::IsReflectedReboundFull() const
{
    return m_airDash.m_reboundPressed && ReboundFunc::IsTableDirection(ReboundTable(), m_airDash.m_last.assigned);
}

void PlayerActor::StartTerrainReboundCue(const NS::Vector3& contact, std::string_view name) noexcept
{
    StopTackleHitEffects();
    (void)StartCue(name, ReboundCueParams(contact));
}

void PlayerActor::DrawTerrainRebound() const
{
    if (!m_params->m_drawReboundLines || m_airDash.m_reboundCount == 0)
    {
        return;
    }
    const TerrainReboundRecord& hit = m_airDash.m_last;
    const float length = m_params->m_reboundLineLength;
    const NS::Vector3& from = hit.point;
    NS::DrawDebugLine(from - hit.incoming * length, from, NS::Color{1.0f, 1.0f, 1.0f, 1.0f});
    NS::DrawDebugLine(from, from + hit.normal * length, NS::Color{0.0f, 0.0f, 1.0f, 1.0f});
    NS::DrawDebugLine(from, from + hit.reflected * length, NS::Color{0.0f, 1.0f, 1.0f, 1.0f});
    NS::DrawDebugLine(from, from + hit.assigned * length, NS::Color{0.0f, 1.0f, 0.0f, 1.0f});
    NS::DrawDebugLine(from, from + hit.shifted * length, NS::Color{1.0f, 0.0f, 1.0f, 1.0f});
    if (!IsDashRebounding())
    {
        return;
    }
    NS::Vector3 now = m_charaCtrl->Velocity();
    now.Normalize();
    const NS::Vector3 center = Transform().Position();
    NS::Color nowColor{0.6f, 0.6f, 0.6f, 1.0f};
    if (ReboundFunc::IsTableDirection(ReboundTable(), now))
    {
        nowColor = NS::Color{1.0f, 1.0f, 0.0f, 1.0f};
    }
    NS::DrawDebugLine(center, center + now * length, nowColor);
    NS::Color stage{1.0f, 0.0f, 0.0f, 1.0f};
    if (m_airDash.m_steerStarted)
    {
        stage = NS::Color{1.0f, 1.0f, 0.0f, 1.0f};
    }
    const float radius = m_charaCtrl->CapsuleRadius();
    NS::DrawDebugCircle(center, NS::Vector3{radius, 0.0f, 0.0f}, NS::Vector3{0.0f, 0.0f, radius}, stage);
}

std::vector<NS::Vector3> PlayerActor::ReboundTable() const
{
    ReboundTableShape shape = ReboundTableShape::ThreePlanes;
    if (m_params->m_reboundTableWithPitch)
    {
        shape = ReboundTableShape::YawPitch;
    }
    return ReboundFunc::MakeReboundDirections(m_params->m_reboundTableDivisions, shape);
}

ReboundChoice PlayerActor::ChooseReboundInput() const noexcept
{
    const TerrainReboundRecord& hit = m_airDash.m_last;
    if (m_input->DesiredSpeedScale() < m_params->StickDeadzone())
    {
        return ReboundChoice{.direction = hit.assigned};
    }
    if (m_params->m_reboundUsesReflection)
    {
        // 曲げた角度が、画面で同じに見える角度の差以下なら、入力が反発方向と合ったと数える
        const NS::Vector3 bent = BendReboundByStick(hit.assigned, hit.normal);
        ReboundInputResult result = ReboundInputResult::Matched;
        if (NS::AngleBetweenUnit(hit.assigned, bent) > ReboundLimits().screenTieRadians)
        {
            result = ReboundInputResult::Shifted;
        }
        return ReboundChoice{.direction = bent, .result = result};
    }
    return ReboundFunc::ChooseReboundDirection(
        ReboundTable(),
        ReboundHit{.assigned = hit.assigned, .normal = hit.normal, .incoming = hit.incoming},
        ReboundScreenAxes(),
        m_input->StickRight(),
        m_input->StickForward(),
        ReboundLimits());
}

ReboundChoiceLimits PlayerActor::ReboundLimits() const noexcept
{
    return ReboundChoiceLimits{
        .screenTieRadians = NS::ToRadians(NS::Degrees{m_params->m_reboundScreenTieDegrees}).value,
        .depthSlackRadians = NS::ToRadians(NS::Degrees{m_params->m_reboundDepthSlackDegrees}).value,
        .stepRadians = ReboundFunc::DirectionStepRadians(m_params->m_reboundTableDivisions),
        .matchVisibleLength = m_params->m_reboundMatchVisibleLength};
}

void PlayerActor::ApplyReboundChoice(const ReboundChoice& choice) noexcept
{
    if (choice.result == ReboundInputResult::Kept)
    {
        return;
    }
    TerrainReboundRecord& hit = m_airDash.m_last;
    if (choice.result == ReboundInputResult::Matched)
    {
        // 続けて当たる時は現在の速さで反発するので、合うたびに倍率が積もらないよう、エアダッシュで当てた速さの倍率までにする
        const float scale = m_params->m_reboundMatchedSpeedScale;
        float matched = hit.speed * scale;
        const float dashMatched = m_airDash.m_dashSpeed * m_params->m_terrainReboundSpeedScale * scale;
        if (NS::HasPositiveMagnitude(dashMatched))
        {
            matched = std::max(hit.speed, std::min(matched, dashMatched));
        }
        if (NS::HasPositiveMagnitude(hit.speed))
        {
            m_charaCtrl->SetVelocity(m_charaCtrl->Velocity() * (matched / hit.speed));
            hit.speed = matched;
        }
        // 割り当てた向きと画面で同じに見える、奥と手前の動きが少ない向きを選んだ時は、その向きへ飛ぶ
        hit.shifted = choice.direction;
        return;
    }
    hit.shifted = choice.direction;
    // 反射から決める時は、倒して押して向きを変えるのが成功なので、当たったフレームの演出を弱めない
    if (!m_params->m_reboundUsesReflection)
    {
        StartShiftedReboundReaction();
    }
}

void PlayerActor::StartShiftedReboundReaction() noexcept
{
    const float scale = m_params->m_reboundShiftedEffectScale;
    NS::ActorAction& actions = *GetActorAction();
    for (const std::string_view name : {"地形の反動[全部]", "地形の反動[弱い]", "地形の反動[失敗]",
                                        "地形の反動の明け[全部]", "地形の反動の明け[弱い]", "地形の反動の追加[3 回目]"})
    {
        actions.ScaleCue(name, scale);
    }
    if (NS::Scene* scene = OwningScene())
    {
        scene->PadRumble().Scale(this, scale);
    }
    (void)StartCue("地形の反動[ずらし]", ReboundCueParams(Transform().Position()));
}

ScreenAxes PlayerActor::ReboundScreenAxes() const noexcept
{
    // 水平の右と前は、スティックを世界へ回す入力用の行列の行をそのまま使う
    const NS::Matrix& input = m_input->InputMatrix();
    const NS::Vector3 right{input._11, input._12, input._13};
    const NS::Vector3 flatForward{input._31, input._32, input._33};
    NS::Vector3 forward = flatForward;
    NS_ASSERT(OwningScene() != nullptr, "シーンに居ない");
    const std::optional<NS::CameraPose> pose = OwningScene()->GetCameraManager()->ViewPose();
    if (pose.has_value())
    {
        const NS::Vector3 look = pose->target - pose->position;
        if (NS::HasPositiveMagnitude(look))
        {
            forward = look;
            forward.Normalize();
        }
    }
    NS::Vector3 up = NS::Cross(forward, right);
    up.Normalize();
    return ScreenAxes{.right = right, .up = up, .forward = forward, .flatForward = flatForward};
}
