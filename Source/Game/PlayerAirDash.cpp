#include "Game/PlayerActor.h"

#include "Game/Level/GameScene.h"
#include "Game/Level/HitScreenDirector.h"
#include "Game/Level/ReboundDirections.h"
#include "Game/Level/ReboundPreview.h"
#include "Game/Player/PlayerAcceleration.h"
#include "Game/Player/PlayerJudges.h"
#include "Game/Player/PlayerParams.h"
#include "Game/Player/ImpactEffects.h"
#include "Game/Player/PlayerSounds.h"
#include "Game/Player/States/AirDashPlayerState.h"
#include "Game/Player/States/BrakePlayerState.h"
#include "Game/Player/States/DashReboundPlayerState.h"
#include "Game/Player/States/FallPlayerState.h"
#include "Game/Player/States/IdlePlayerState.h"
#include "Game/Player/States/WalkPlayerState.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/CoreObject/ClassObjs/Body.h"
#include "NSlib/CoreObject/ClassObjs/Collider.h"
#include "NSlib/CoreObject/ClassObjs/HitReaction.h"
#include "NSlib/CoreObject/ClassObjs/HitSensor.h"
#include "NSlib/CoreObject/IGet/IGetCamera.h"
#include "NSlib/Gfx/Render/DebugDraw.h"
#include "NSlib/Phys/JoltCharacter.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    // エアダッシュの状態に結ぶ .actor の動作の名前。事象を置く所で、ダッシュの長さは PlayerParams が持つ
    std::string_view AirDashActionName() noexcept
    {
        return "AirDash";
    }
} // namespace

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
        // 操作なしの段は押しを受けない。補正の段に入るとダッシュが 1 回戻る
        return m_airDash.m_steerStarted;
    }
    return IsInAirDashStartState();
}

bool PlayerActor::BeginAirDash() noexcept
{
    // 速さが 0 のダッシュは、終わりの歩も来ないので宙で止まったまま抜けられない
    const float speed = AirDashSpeed();
    if (!NS::IsPositive(speed))
    {
        NS_LOG_WARN(
            Game, ".actor {} のエアダッシュのフレーム数か距離が 0 以下なので、エアダッシュを始めない", ActorFileName());
        return false;
    }
    const NS::Vector3 direction = AirDashStartDirection();
    m_airDash.m_direction = direction;
    m_airDash.m_reboundPressed = false;
    m_airDash.m_remaining = m_airDash.m_remaining - 1;
    m_airDash.m_missedFrames = -1;
    m_facingDir = direction;
    // 押したフレームに玉になって飛び出す。解くのは接地して落ち着いた時 (UncurlWhenSettled)
    CurlKeepingTheBodyCenter();
    StartAirControlReturn();
    // 状態に入るのが止めで遅れても、面に当たった時の返る速さがこの控えを読む
    m_airDash.m_dashSpeed = speed;
    m_airDash.m_speedBeforeDash = m_body->Velocity().Length();
    m_body->SetVelocity(direction * speed);
    (void)m_states->Change<GL::Player::AirDashPlayerState>();
    return true;
}

void PlayerActor::CurlKeepingTheBodyCenter() noexcept
{
    // 丸まりは下端を揃えて根を下げる
    const bool curlInAir = !IsCurled() && !m_body->IsGrounded();
    SetCurled(true);
    if (curlInAir)
    {
        TransformObj().ShiftPosition(NS::Vector3{0.0f, m_collider->StandingHalfHeight(), 0.0f});
    }
}

NS::Vector3 PlayerActor::AirDashStartDirection() const noexcept
{
    // 反動のためにスティックを回している最中に押した時は、回し始める前の向きへ出す。
    // 止めてから押した時は、押したフレームに入力している向きへ出す
    NS::Vector3 direction{};
    if (m_airDash.m_stickMoving && NS::TryNormalizeHorizontal(m_airDash.m_steadyDirection, direction))
    {
        return direction;
    }
    if (!TryStickDirection(direction) && !NS::TryNormalizeHorizontal(m_facingDir, direction))
    {
        direction = NS::CalcCameraForwardHorizontal(this);
    }
    return direction;
}

#if !defined(NS_SHIPPING)
void PlayerActor::UpdateReboundPreview()
{
    m_reboundPreview->Hide();
    const std::vector<NS::Vector3> table = ReboundTable();
    // 曲げられる先は、止めが明けた時に ChooseReboundDirection が選べる向きと同じ検査で選ぶ
    const auto showArrows = [this, &table](const NS::Vector3& origin, const GL::Level::ReboundHit& rebound) {
        GL::Level::ReboundPreviewArrows arrows{.origin = origin, .assigned = rebound.assigned};
        if (m_params->m_reboundUsesReflection)
        {
            arrows.assignedOnTable = GL::Level::IsTableDirection(table, rebound.assigned);
            // 反射から決める間は、今のスティックで曲げた向きの 1 本だけが曲げられる先
            const NS::Vector3 bent = BendReboundByStick(rebound.assigned, rebound.normal);
            if (!NS::IsNearlyParallel(bent, rebound.assigned))
            {
                arrows.choices.push_back(bent);
            }
            m_reboundPreview->Show(arrows);
            return;
        }
        const GL::Level::ScreenAxes screen = ReboundScreenAxes();
        const GL::Level::ReboundChoiceLimits limits = ReboundLimits();
        for (const NS::Vector3& candidate : table)
        {
            if (GL::Level::CanShiftReboundTo(candidate, rebound, screen, limits))
            {
                arrows.choices.push_back(candidate);
            }
        }
        m_reboundPreview->Show(arrows);
    };

    // 当たった後の止めの間は、スティックで向きを選ぶ時なので、当たった面の矢印を明けで選ぶまで出し続ける
    if (IsDashRebounding() && !m_airDash.m_reboundChosen)
    {
        const GL::Player::TerrainReboundRecord& last = m_airDash.m_last;
        showArrows(last.point - last.normal * m_collider->CapsuleRadius(),
                   GL::Level::ReboundHit{.assigned = last.assigned, .normal = last.normal, .incoming = last.incoming});
        return;
    }

    NS::Vector3 direction{};
    float reach = m_params->m_airDashDistance;
    if (IsAirDashing())
    {
        // 壁に沿って滑る間は出た向きと速度の向きが違うので、実際に進んでいる速度の向きの先を調べる
        direction = m_body->Velocity();
        const float speed = direction.Length();
        if (!NS::HasPositiveMagnitude(speed))
        {
            return;
        }
        direction /= speed;
        // ダッシュが終わった後に触れた壁は反動にならないので、残りの歩で進む距離までだけ調べる
        const std::optional<int> left = AirDashStepsLeft();
        if (left.has_value())
        {
            reach = m_airDash.m_dashSpeed * NS::OS::FrameTimer::FixedDelta() * static_cast<float>(*left);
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

    // 押したフレームに玉になる形 (BeginAirDash) で調べる。宙では立ち姿の中心、床の上では下端を揃えた所が玉の中心
    NS::Phys::Capsule ball = m_collider->WorldCapsule();
    if (!IsCurled())
    {
        if (m_body->IsGrounded())
        {
            ball.center.y -= m_collider->CapsuleHalfHeight();
        }
        ball.halfHeight = 0.0f;
    }
    // 反動になる面だけを数える。当て方が欄「反動に数える当て方の下限」より浅い面は、当たっても反動にならない
    NS::Phys::CapsuleCastHit hit{};
    if (!NS::CastCapsuleCollision(m_collider.get(), ball, direction, reach, m_params->m_reboundMinFacing, hit))
    {
        return;
    }
    NS::Vector3 assigned{};
    if (!ReboundBaseDirection(direction, hit.normal, assigned))
    {
        return;
    }
    showArrows(hit.point, GL::Level::ReboundHit{.assigned = assigned, .normal = hit.normal, .incoming = direction});
}
#endif

float PlayerActor::AirDashSpeed() const noexcept
{
    // フレーム数が 0 以下なら割らない。距離は欄の範囲が有限の正の数だけを書く
    if (m_params->m_airDashFrames <= 0)
    {
        return 0.0f;
    }
    return m_params->m_airDashDistance /
           (static_cast<float>(m_params->m_airDashFrames) * NS::OS::FrameTimer::FixedDelta());
}

std::optional<int> PlayerActor::AirDashStepsLeft() const noexcept
{
    // 移る予約の間の歩の数は uint32 の最大で、まだ今のダッシュの歩ではない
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
    // 深く落ちている間は、欄のフレーム数を過ぎても床に着くまで続ける。ここで終えると、
    // 欄のフレーム数で落ちる深さより高い所から出したダッシュだけ、床で反動にならない
    return !IsAirDashFallingDeep();
}

bool PlayerActor::IsAirDashFallingDeep() const noexcept
{
    if (m_body->IsGrounded())
    {
        return false;
    }
    const NS::Vector3 velocity = m_body->Velocity();
    const float speed = velocity.Length();
    if (!NS::HasPositiveMagnitude(speed))
    {
        return false;
    }
    // 平らな床に当たった時の当て方と同じ量。床で反動になる分け目と同じ欄で見るので、続いたダッシュは床で返る
    return -velocity.y / speed >= m_params->m_airDashFallReboundMinFacing;
}

void PlayerActor::StartAirDashAction() noexcept
{
    // 速さは状態に入った時に控え、途中で欄を書き換えても変えない
    m_airDash.m_dashSpeed = AirDashSpeed();
    // 動作は事象を置く所で、ダッシュの長さを持たない。無くてもダッシュは続け、StartStateAction の WARN だけを残す
    (void)StartStateAction(AirDashActionName());
}

void PlayerActor::KeepAirDashSpeed(float dt) noexcept
{
    NS::Vector3 velocity = m_airDash.m_direction * m_airDash.m_dashSpeed;
    // 床の上では落とさず、縦の速度を 0 に保つ
    if (!m_body->IsGrounded())
    {
        velocity.y = m_body->Velocity().y - m_params->m_airDashGravity * dt;
    }
    m_body->SetVelocity(velocity);
}

void PlayerActor::KeepAirDashExitSpeed() noexcept
{
    NS::Vector3 velocity = m_airDash.m_direction * m_params->m_airDashExitSpeed;
    // 落ちてきた縦の速度は保つ。0 に戻すと、弧を描いた軌道が終わりで折れる
    velocity.y = m_body->Velocity().y;
    m_body->SetVelocity(velocity);
}

void PlayerActor::UpdateDashRebound(float dt) noexcept
{
    // 止めの間は状態機械が回らないので、反動の最初の歩が止めの明けたフレームになる
    if (!m_airDash.m_reboundChosen)
    {
        ChooseReboundAtRelease();
    }
    if (m_airDash.m_reboundMissed)
    {
        // 失敗の反動は ChooseReboundAtRelease が落下の状態へ移した。反動の段は進めない
        return;
    }
    ++m_airDash.m_reboundFrames;
    // 操作なしの段で戻る前に呼ぶ。選んだ向きへ回すのは、明けのフレームからの操作なしの段の中
    TurnReboundTowardChosen();
    const int lock = m_params->m_reboundLockFrames;
    // 操作なしの段は、床の上で返っても段のフレーム数まで続ける。返った勢いを見せる長さを当てた所で変えない
    if (m_airDash.m_reboundFrames <= lock)
    {
        return;
    }
    if (GL::Player::PlayerJudgeLand::Judge(m_body->IsGrounded(), m_body->VerticalVelocity()))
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
        (void)m_states->Change<GL::Player::FallPlayerState>();
        return;
    }
    if (LedgeGrab())
    {
        return;
    }

    m_body->Gravity(-m_params->m_dashReboundGravity, dt);
    GL::Player::Decelerate(m_body.get(), m_params->m_dashReboundDeceleration, dt);

    // 曲げはスティックの向きだけを目標にする。地形も相手も読まないので、目的地へは向かない
    const NS::Vector3 velocity = m_body->Velocity();
    const float speed = velocity.Length();
    if (NS::IsNearlyZero(speed))
    {
        return;
    }
    const NS::Vector3 current = velocity / speed;
    NS::Vector3 target{};
    if (m_params->m_reboundUsesReflection)
    {
        // 反射から決める間は、明けの曲げと同じ読み方で入力を読む。スティックはカメラの水平の前後左右を指す
        target = BendReboundByStick(current, m_airDash.m_last.normal);
        if (NS::IsNearlyParallel(current, target))
        {
            return;
        }
    }
    else
    {
        // 目標は当たった直後のずらしと同じく画面で倒した向きで、前に倒すと画面の上へ曲がる
        target = ReboundShiftInput(current);
        if (NS::IsNearlyZero(target))
        {
            return;
        }
        target.Normalize();
    }
    const float limitRatio = std::min(m_params->m_reboundSteerLimitRatio, std::nextafter(0.5f, 0.0f));
    const float limit = GL::Level::DirectionStepRadians(m_params->m_reboundTableDivisions) * std::max(limitRatio, 0.0f);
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
    const NS::Vector3 turned = GL::Level::TurnToward(current, target, step);
    m_airDash.m_steeredRadians += NS::AngleBetweenUnit(current, turned);
    m_body->SetVelocity(turned * speed);
}

void PlayerActor::TurnReboundTowardChosen() noexcept
{
    const GL::Player::TerrainReboundRecord& hit = m_airDash.m_last;
    // 向きを変えなかった反動は、当たったフレームに掛けた速度のまま触らない
    if (NS::IsNearlyParallel(hit.assigned, hit.shifted))
    {
        return;
    }
    // フレーム数を掛けて回すのは反射から決める時だけ。表から選んだ向きへは、明けのフレームに向く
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
    const float speed = m_body->Velocity().Length();
    if (!NS::HasPositiveMagnitude(speed))
    {
        return;
    }
    const float whole = NS::AngleBetweenUnit(hit.assigned, hit.shifted);
    const float turned = whole * static_cast<float>(m_airDash.m_reboundFrames) / static_cast<float>(end);
    m_body->SetVelocity(GL::Level::TurnToward(hit.assigned, hit.shifted, turned) * speed);
}

bool PlayerActor::ReboundBaseDirection(const NS::Vector3& incoming,
                                       const NS::Vector3& normal,
                                       NS::Vector3& outDirection) const noexcept
{
    if (m_params->m_reboundUsesReflection)
    {
        NS::Vector3 reflected{};
        if (!GL::Level::ReflectedReboundDirection(incoming, normal, m_params->ReboundMinLeaveRadians(), reflected))
        {
            return false;
        }
        outDirection = SnapReboundToTable(reflected, normal);
        return true;
    }
    return GL::Level::AssignReboundDirection(ReboundTable(), incoming, normal, outDirection);
}

NS::Vector3 PlayerActor::SnapReboundToTable(const NS::Vector3& direction, const NS::Vector3& normal) const noexcept
{
    const std::vector<NS::Vector3> table = ReboundTable();
    return GL::Level::SnapTowardTable(
        table,
        direction,
        normal,
        GL::Level::ReboundSnapLimits{
            .fullRadians = NS::ToRadians(NS::Degrees{m_params->m_reboundSnapFullDegrees}).value,
            .blendRadians = NS::ToRadians(NS::Degrees{m_params->m_reboundSnapBlendDegrees}).value,
            .minLeaveRadians = m_params->ReboundMinLeaveRadians()});
}

NS::Vector3 PlayerActor::SnapInputToTable(const NS::Vector3& input) const noexcept
{
    const std::vector<NS::Vector3> table = ReboundTable();
    // 入力は面に沿う向きも面へ向かう向きも取るので、面から離れる角度では表の向きを外さない
    return GL::Level::SnapTowardTable(
        table,
        input,
        input,
        GL::Level::ReboundSnapLimits{
            .fullRadians = NS::ToRadians(NS::Degrees{m_params->m_reboundSnapFullDegrees}).value,
            .blendRadians = NS::ToRadians(NS::Degrees{m_params->m_reboundSnapBlendDegrees}).value,
            .minLeaveRadians = -NS::k_Pi / 2.0f});
}

NS::Vector3 PlayerActor::BendReboundByStick(const NS::Vector3& base, const NS::Vector3& normal) const noexcept
{
    if (m_input->DesiredSpeedScale() < m_params->StickDeadzone())
    {
        return base;
    }
    // そろえるのは下の SnapInputToTable の 1 回だけ。先に画面でそろえると、カメラの角度で隣の表の向きが選ばれる
    NS::Vector3 input = GL::Level::TurnIntoSurfaceUpward(m_input->DesiredDirection(), normal);
    if (NS::IsNearlyZero(input))
    {
        return base;
    }
    // そろえるのは世界の向きにした入力の方。曲げた結果をそろえると、一番近い表の向きが base の時に曲げが消える
    input.Normalize();
    input = SnapInputToTable(input);
    return GL::Level::BendReboundTowardInput(
        base,
        input,
        normal,
        GL::Level::ReboundBendLimits{.strength = m_params->m_reboundInputStrength,
                                     .minLeaveRadians = m_params->ReboundMinLeaveRadians()});
}

float PlayerActor::MoveMaxSlopeRadians() const noexcept
{
    // 登れない坂に触れていると、離れる向きへ飛ぶ時でも水平に坂へ向かう分が消え、選んだ向きと速さで飛ばない
    if (IsDashRebounding() && m_airDash.m_reboundChosen &&
        m_airDash.m_reboundFrames <= m_params->m_reboundLockFrames &&
        NS::HasPositiveMagnitude(NS::Dot(m_body->Velocity(), m_airDash.m_last.normal)))
    {
        return m_params->ReboundLeaveMaxSlopeRadians();
    }
    return m_params->MaxSlopeRadians();
}

void PlayerActor::TryBeginTerrainRebound() noexcept
{
    if (!m_body->IsBlocked())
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
    // 止めの間の押しで飛び出してから着地するまでは、落下の状態でも、速いまま当たれば反動にする。
    // 連続の成功の数は、飛び出すフレームに増えて、失敗・着地・縁で 0 に戻るので、その範囲と同じ
    const bool carriesMomentum = m_airDash.m_reboundChain > 0 && speed >= m_params->m_reboundMomentumMinSpeed;
    if (!dashing && !IsDashRebounding() && !carriesMomentum)
    {
        return;
    }
    incoming /= speed;
    const NS::Vector3 normal = m_body->BlockNormal();
    const float fallenFacing = -NS::Dot(incoming, normal);
    bool counted = fallenFacing >= m_params->m_reboundMinFacing;
    bool fellOntoFloor = false;
    if (dashing)
    {
        // エアダッシュ中の当て方は、落ちた分を含まないダッシュの向きで見る。落ちた分を含めると、
        // ジャンプから出したダッシュが平らな床で反動になり、床の上で出した時より短く終わる。
        // 深く落ちて当たった時だけは、落ちた分を含む当て方で反動にして、高い所から床を狙えるようにする
        const bool facedByDashWay = -NS::Dot(m_airDash.m_direction, normal) >= m_params->m_reboundMinFacing;
        counted = facedByDashWay || fallenFacing >= m_params->m_airDashFallReboundMinFacing;
        // ダッシュの向きで当たった壁と坂は、返る向きもダッシュの向きから決める。落ちた分を含めると、
        // 当たるまでの距離で返る向きが変わる。深く落ちて床に当たった時だけ、落ちた分を含む向きから決める
        if (facedByDashWay)
        {
            incoming = m_airDash.m_direction;
        }
        fellOntoFloor = !facedByDashWay && NS::Phys::IsWalkableNormal(normal.y, m_params->MaxSlopeRadians());
    }
    else
    {
        // 反動で飛んでいる途中に当たった時も、返る向きは落ちた分を含まない水平の向きから決める。
        // 水平の向きが面に向いていない時 (天井など) は、落ちた分を含む向きのままにする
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
    // 反動の続きで床や坂に落ちたら着地にする。エアダッシュは坂でも返る
    if (!dashing && NS::Phys::IsWalkableNormal(normal.y, m_params->MaxSlopeRadians()))
    {
        return;
    }
    // 返る速さは当たった時の速さから決める。落ちて速く当てるほど速く返る。
    // 反動で飛んでいる途中に当たった時は、当たった速さで返る
    float baseSpeed = speed;
    if (dashing)
    {
        // エアダッシュで当てた時は、ダッシュの速さから決めた速さに、ダッシュの速さを超えた分の勢いを足す。
        // 勢いは、当たった時の速さと、ダッシュを出す直前の速さの大きい方。ダッシュは速度を書き直すので、
        // 出す直前の速さを見ないと、壁から壁へつないでも返る速さが毎回同じになる
        const float carried = std::max(speed, m_airDash.m_speedBeforeDash);
        const float extra = std::max(carried - m_airDash.m_dashSpeed, 0.0f);
        baseSpeed = m_airDash.m_dashSpeed * m_params->m_terrainReboundSpeedScale +
                    extra * m_params->m_reboundImpactSpeedScale;
    }
    // 上限は、この反動が成功した時になる段階の欄。数を増やすのは飛び出すフレームなので 1 を足して選ぶ
    baseSpeed = std::min(baseSpeed, m_params->ReboundChainValuesOf(m_airDash.m_reboundChain + 1).maxSpeed);
    NS::Vector3 assigned{};
    // 深く落ちて床に当たった時は、落ちた分を含む速度の反射を使わない。落ちた深さで返る角度が変わるため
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

    // 返る速さは当て方で減らさない。入力が返る向きと合った時だけ ApplyReboundChoice が強める
    const float facing = std::min(-NS::Dot(incoming, normal), 1.0f);
    // 当たる前の押しは数えない。押しを受けるのは止めの間だけで、押しが無かったかは止めの明けに
    // ChooseReboundAtRelease が決める
    m_airDash.m_reboundPressed = false;
    m_airDash.m_reboundMissed = false;
    m_airDash.m_missedFrames = -1;
    const float speed = baseSpeed;
    m_body->SetVelocity(assigned * speed);

    NS::Vector3 reflected = GL::Level::ReflectAcross(incoming, normal);
    reflected.Normalize();
    m_airDash.m_last = GL::Player::TerrainReboundRecord{.point = TransformObj().Position(),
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
    (void)m_states->Change<GL::Player::DashReboundPlayerState>();
    m_playerSounds->PlayRebound(this);
    const NS::Vector3 contact = TransformObj().Position() - normal * m_collider->CapsuleRadius();
    if (!m_params->m_reboundUsesReflection)
    {
        // 入力が合ったかは明けまで分からないので、当たったフレームの束は当て方だけで選ぶ
        std::string_view name = "地形の反動[弱い]";
        if (facing >= m_params->m_reboundFullFacing)
        {
            name = "地形の反動[全部]";
        }
        StartTerrainReboundReaction(contact, name);
    }
    else
    {
        // 当たったフレームは押しがまだ無いので、失敗の束で始まる。止めの間の押しで成功の束へ替わる
        StartTerrainReboundReaction(contact, ReflectedReboundReactionName());
    }
    // この止めの間の押しを受ける。向きは明けのフレームに ChooseReboundAtRelease が選ぶ
    RequestHitStop(m_params->m_reboundStopMinFrames);
}

void PlayerActor::ObserveReboundPress() noexcept
{
    // 受けるのは、当たってから向きを選ぶまでの最初の押しだけ。押し直しを読むと、連打のたびに止めを書き直して飛び出しが遅れる
    if (!m_airDash.m_pressed || !m_params->m_reboundUsesReflection || !IsDashRebounding() ||
        m_airDash.m_reboundChosen || m_airDash.m_reboundPressed)
    {
        return;
    }
    // 当たったフレームに始めた失敗の束を、押したこのフレームに成功の束へ替える
    m_airDash.m_reboundPressed = true;
    const GL::Player::TerrainReboundRecord& hit = m_airDash.m_last;
    StartTerrainReboundReaction(hit.point - hit.normal * m_collider->CapsuleRadius(), ReflectedReboundReactionName());
    // 数を増やすのは飛び出すフレームなので、この押しが成功になった時の数で段階を選ぶ
    const int chain = m_airDash.m_reboundChain + 1;
    const GL::Player::PlayerParams::ReboundChainValues staged = m_params->ReboundChainValuesOf(chain);
    StartReboundChainSets("地形の反動の追加", chain);
    m_ghost->ScaleOpacity(staged.ghostScale);
    // 残りの止めを捨てて、押したフレームを入れて決まったフレーム数だけ止める。RequestHitStop は長い方を取るので使えない
    OverrideHitStop(staged.pressStopFrames);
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
    // 待つのは宙に居る間だけ。着地した後は歩ける
    return !m_body->IsGrounded() && m_airDash.m_missedFrames >= 0 &&
           m_airDash.m_missedFrames < m_params->m_reboundMissedControlWaitFrames;
}

bool PlayerActor::IsInAirDashStartState() const noexcept
{
    return m_states->IsCurrent<GL::Player::IdlePlayerState>() || m_states->IsCurrent<GL::Player::WalkPlayerState>() ||
           m_states->IsCurrent<GL::Player::FallPlayerState>() || m_states->IsCurrent<GL::Player::BrakePlayerState>();
}

void PlayerActor::ObserveStick() noexcept
{
    // カメラで回す前の入力で比べる。世界の向きで比べると、カメラを回すだけで動いたとみなす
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
    // 延ばすのは、地形に当たってから向きを選ぶまでの間だけ。ほかの当たりの止めと、向きを選んだ後の止めは延ばさない
    if (!IsDashRebounding() || m_airDash.m_reboundChosen)
    {
        return;
    }
    if (IsHitStopping())
    {
        m_airDash.m_reboundStopFrames = m_airDash.m_reboundStopFrames + 1;
    }
    // 1 フレーム足すのは、止めの最後のフレームか、止めが明けて向きを選ぶはずのフレームだけ。
    // 明けるフレームで足すとそのフレームから止まるので、最短が 1
    // 以下でも延ばせる。止めの残りを数えるのは基盤の止めだけにする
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
    // 保つのは反動の向きを選んだ後から、反動の状態を出るまで。出た後も保つと、押し続けている間は
    // 回った後の画面と入力の向きがずれ続ける
    m_input->SetCameraForwardHeld(tilted && IsDashRebounding() && m_airDash.m_reboundChosen);
}

void PlayerActor::ChooseReboundAtRelease() noexcept
{
    m_airDash.m_reboundChosen = true;
    // カメラはこのフレームから回り始める。次のフレームの入力の更新より前に、回る前の向きで保ち始める
    HoldCameraForwardWhileReboundStickIsTilted();
    if (m_params->m_reboundUsesReflection && !m_airDash.m_reboundPressed)
    {
        // 反射から決める時は、止めの間の押しが無い反動は失敗。
        // 勢いを失って、当て方の向きへ小さく跳ね返る。玉を解いて落下の状態へ戻すので、反動は続かず、
        // 続けて面に当たっても返らない。エアダッシュは着地まで戻らない
        m_airDash.m_reboundMissed = true;
        m_airDash.m_missedFrames = 0;
        EndReboundChain();
        GL::Player::TerrainReboundRecord& missed = m_airDash.m_last;
        missed.speed = missed.speed * m_params->m_reboundMissedSpeedScale;
        // 面の向きを使わず、来た向きの真逆へ返す。どの壁にどの角度で当てても、失敗は同じ形に見える
        m_body->SetVelocity(-missed.incoming * missed.speed);
        // 当たったフレームの束が始めた画面の寄りと沈みを、押さなかった時も戻す
        StartReboundReleaseReaction("地形の反動の明け[失敗]");
        SetCurled(false);
        (void)m_states->Change<GL::Player::FallPlayerState>();
        return;
    }
    const GL::Player::TerrainReboundRecord& hit = m_airDash.m_last;
    const GL::Level::ReboundChoice choice = ChooseReboundInput();
    // 当たったフレームが弱い束だった時に入力が合ったら、選んだこのフレームに強い束へ替える。
    // 反射から決める時は、強い束を出すかをボタンを押す時機で決めたので替えない
    bool full = hit.facing >= m_params->m_reboundFullFacing;
    if (m_params->m_reboundUsesReflection)
    {
        // 入力で向きを曲げる前の、当たったフレームの束と同じ条件で選ぶ
        full = IsReflectedReboundFull();
    }
    else if (!full && choice.result == GL::Level::ReboundInputResult::Matched)
    {
        StartTerrainReboundReaction(hit.point - hit.normal * m_collider->CapsuleRadius(), "地形の反動[全部]");
        full = true;
    }
    std::string_view release = "地形の反動の明け[弱い]";
    if (full)
    {
        release = "地形の反動の明け[全部]";
    }
    // 成功は、止めの間の押しがあって飛び出す反動。表から向きを選ぶ方式は押しを受けないので、飛び出しても数えない
    if (m_airDash.m_reboundPressed)
    {
        m_airDash.m_reboundChain = m_airDash.m_reboundChain + 1;
        m_playerSounds->PlayReboundSuccess(this, m_airDash.m_reboundChain);
    }
    else
    {
        EndReboundChain();
    }
    StartReboundReleaseReaction(release);
    StartReboundChainSets("地形の反動の明けの追加", m_airDash.m_reboundChain);
    ApplyReboundChoice(choice);
}

void PlayerActor::EndReboundChain() noexcept
{
    m_airDash.m_reboundChain = 0;
}

void PlayerActor::StartReboundChainSets(std::string_view prefix, int chain) noexcept
{
    const NS::HitReaction* reaction = HitReactionClassObj();
    if (reaction == nullptr)
    {
        return;
    }
    // 段階が上がっても前の段階の束は出し続けるので、1 回目から今の段階までを全部重ねる
    const int last = m_params->ReboundChainValuesOf(chain).stage;
    for (int stage = 1; stage <= last; ++stage)
    {
        const std::string name = std::format("{}[{} 回目]", prefix, stage);
        if (reaction->FindSet(name) != nullptr)
        {
            StartReboundReleaseReaction(name);
        }
    }
}

void PlayerActor::StartReboundReleaseReaction(std::string_view name) noexcept
{
    if (HitReactionClassObj() == nullptr || m_bodyHitSensor == nullptr)
    {
        return;
    }
    const NS::Vector3 contact = TransformObj().Position() - m_airDash.m_last.normal * m_collider->CapsuleRadius();
    // 束の止めは 0 フレームで、始められなかった時は基盤が WARN を出す
    for (const NS::HitOwnerRun& run : StartHitReactionRuns(name, contact, m_bodyHitSensor, m_bodyHitSensor))
    {
        if (run.item.name == "FlightEffect")
        {
            m_impactEffects->RequestFlight(m_airDash.m_reboundChain);
        }
    }
}

void PlayerActor::RequestHitEffect(const NS::Vector3& contact, const NS::HitOwnerInfo& item) noexcept
{
    // 項目の値は、中心の段を出すか (0 でなければ出す) と、素材へ渡す強さ。書いていない値は 0
    const auto valueOf = [&item](std::string_view key) {
        const std::map<std::string, float, std::less<>>::const_iterator found = item.values.find(key);
        if (found == item.values.end())
        {
            return 0.0f;
        }
        return found->second;
    };
    const GL::Player::TerrainReboundRecord& hit = m_airDash.m_last;
    m_impactEffects->RequestHit(GL::Player::TerrainHit{.contact = contact,
                                                       .normal = hit.normal,
                                                       .incoming = hit.incoming,
                                                       .rebound = hit.shifted,
                                                       .center = valueOf("中心") != 0.0f,
                                                       .power = valueOf("強さ")});
}

std::string_view PlayerActor::ReflectedReboundReactionName() const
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
    // 表の向きへ返る時は、当たる前の矢印が黄になる。同じ条件で強い束にする
    return m_airDash.m_reboundPressed && GL::Level::IsTableDirection(ReboundTable(), m_airDash.m_last.assigned);
}

void PlayerActor::StartTerrainReboundReaction(const NS::Vector3& contact, std::string_view name) noexcept
{
    NS::HitReaction* reaction = HitReactionClassObj();
    NS::HitSensor* self = m_bodyHitSensor;
    if (reaction == nullptr || self == nullptr)
    {
        return;
    }
    // 前の反動の残像と揺れは、新しい反動の束で始め直す
    StopTackleHitEffects();
    for (const NS::HitOwnerRun& run : StartHitReactionRuns(name, contact, self, self))
    {
        if (run.item.name == "TackleGhost")
        {
            m_ghost->Start(this, run);
        }
        else if (run.item.name == "HitEffect")
        {
            RequestHitEffect(contact, run.item);
        }
    }
}

void PlayerActor::DrawTerrainRebound() const
{
    if (!m_params->m_drawReboundLines || m_airDash.m_reboundCount == 0)
    {
        return;
    }
    const GL::Player::TerrainReboundRecord& hit = m_airDash.m_last;
    const float length = m_params->m_reboundLineLength;
    const NS::Vector3& from = hit.point;
    // 白は当たる前の向き、青は面の法線、水色は物理の反射、緑は表の向き、紫はずらした後の返った向き
    NS::Gfx::DrawDebugLine(from - hit.incoming * length, from, NS::Color{1.0f, 1.0f, 1.0f, 1.0f});
    NS::Gfx::DrawDebugLine(from, from + hit.normal * length, NS::Color{0.0f, 0.0f, 1.0f, 1.0f});
    NS::Gfx::DrawDebugLine(from, from + hit.reflected * length, NS::Color{0.0f, 1.0f, 1.0f, 1.0f});
    NS::Gfx::DrawDebugLine(from, from + hit.assigned * length, NS::Color{0.0f, 1.0f, 0.0f, 1.0f});
    NS::Gfx::DrawDebugLine(from, from + hit.shifted * length, NS::Color{1.0f, 0.0f, 1.0f, 1.0f});
    if (!IsDashRebounding())
    {
        return;
    }
    // 今の進む向き (曲げの後) は、表の向きなら黄、それ以外は灰。輪は段の色で、赤が操作なし、黄が補正
    NS::Vector3 now = m_body->Velocity();
    now.Normalize();
    const NS::Vector3 center = TransformObj().Position();
    NS::Color nowColor{0.6f, 0.6f, 0.6f, 1.0f};
    if (GL::Level::IsTableDirection(ReboundTable(), now))
    {
        nowColor = NS::Color{1.0f, 1.0f, 0.0f, 1.0f};
    }
    NS::Gfx::DrawDebugLine(center, center + now * length, nowColor);
    NS::Color stage{1.0f, 0.0f, 0.0f, 1.0f};
    if (m_airDash.m_steerStarted)
    {
        stage = NS::Color{1.0f, 1.0f, 0.0f, 1.0f};
    }
    const float radius = m_collider->CapsuleRadius();
    NS::Gfx::DrawDebugCircle(center, NS::Vector3{radius, 0.0f, 0.0f}, NS::Vector3{0.0f, 0.0f, radius}, stage);
}

std::vector<NS::Vector3> PlayerActor::ReboundTable() const
{
    GL::Level::ReboundTableShape shape = GL::Level::ReboundTableShape::ThreePlanes;
    if (m_params->m_reboundTableWithPitch)
    {
        shape = GL::Level::ReboundTableShape::YawPitch;
    }
    return GL::Level::MakeReboundDirections(m_params->m_reboundTableDivisions, shape);
}

GL::Level::ReboundChoice PlayerActor::ChooseReboundInput() const noexcept
{
    const GL::Player::TerrainReboundRecord& hit = m_airDash.m_last;
    if (m_input->DesiredSpeedScale() < m_params->StickDeadzone())
    {
        return GL::Level::ReboundChoice{.direction = hit.assigned};
    }
    if (m_params->m_reboundUsesReflection)
    {
        // 曲げた角度が、画面で同じに見える角度の差以下なら、入力が返る向きと合ったと数える
        const NS::Vector3 bent = BendReboundByStick(hit.assigned, hit.normal);
        GL::Level::ReboundInputResult result = GL::Level::ReboundInputResult::Matched;
        if (NS::AngleBetweenUnit(hit.assigned, bent) > ReboundLimits().screenTieRadians)
        {
            result = GL::Level::ReboundInputResult::Shifted;
        }
        return GL::Level::ReboundChoice{.direction = bent, .result = result};
    }
    return GL::Level::ChooseReboundDirection(
        ReboundTable(),
        GL::Level::ReboundHit{.assigned = hit.assigned, .normal = hit.normal, .incoming = hit.incoming},
        ReboundScreenAxes(),
        m_input->StickRight(),
        m_input->StickForward(),
        ReboundLimits());
}

GL::Level::ReboundChoiceLimits PlayerActor::ReboundLimits() const noexcept
{
    return GL::Level::ReboundChoiceLimits{
        .screenTieRadians = NS::ToRadians(NS::Degrees{m_params->m_reboundScreenTieDegrees}).value,
        .depthSlackRadians = NS::ToRadians(NS::Degrees{m_params->m_reboundDepthSlackDegrees}).value,
        .stepRadians = GL::Level::DirectionStepRadians(m_params->m_reboundTableDivisions),
        .matchVisibleLength = m_params->m_reboundMatchVisibleLength};
}

void PlayerActor::ApplyReboundChoice(const GL::Level::ReboundChoice& choice) noexcept
{
    if (choice.result == GL::Level::ReboundInputResult::Kept)
    {
        return;
    }
    GL::Player::TerrainReboundRecord& hit = m_airDash.m_last;
    hit.input = choice.result;
    if (choice.result == GL::Level::ReboundInputResult::Matched)
    {
        // 続けて当たる時は今の速さで返るので、合うたびに倍率が積もらないよう、エアダッシュで当てた速さの倍率までにする。
        // 落ちて当てた速さが上限を超えていても、合った時に遅くはしない
        const float scale = m_params->m_reboundMatchedSpeedScale;
        float matched = hit.speed * scale;
        const float dashMatched = m_airDash.m_dashSpeed * m_params->m_terrainReboundSpeedScale * scale;
        if (NS::HasPositiveMagnitude(dashMatched))
        {
            matched = std::max(hit.speed, std::min(matched, dashMatched));
        }
        if (NS::HasPositiveMagnitude(hit.speed))
        {
            m_body->SetVelocity(m_body->Velocity() * (matched / hit.speed));
            hit.speed = matched;
        }
        // 割り当てた向きと画面で同じに見える、奥と手前の動きが少ない向きを選んだ時は、その向きへ飛ぶ。
        // 速度を向けるのは、この後の TurnReboundTowardChosen
        hit.shifted = choice.direction;
        return;
    }
    hit.shifted = choice.direction;
    // 反射から決める時は、倒して押して向きを変えるのが成功なので、当たったフレームの束を弱めない。
    // 表から選ぶ時だけ、隣の向きへずれた事を弱めた演出と重ねた振動で知らせる
    if (!m_params->m_reboundUsesReflection)
    {
        StartShiftedReboundReaction();
    }
}

void PlayerActor::StartShiftedReboundReaction() noexcept
{
    NS::HitReaction* reaction = HitReactionClassObj();
    NS::HitSensor* self = m_bodyHitSensor;
    if (reaction == nullptr || self == nullptr)
    {
        return;
    }
    const float scale = m_params->m_reboundShiftedEffectScale;
    reaction->ScaleRunning(NS::HitReactionSelf{.actor = this, .model = ModelClassObj()}, scale);
    if (GL::Level::HitScreenDirector* screen = GL::Level::HitScreenOf(this))
    {
        screen->Scale(this, scale);
    }
    m_ghost->ScaleOpacity(scale);
    (void)StartHitReaction("地形の反動[ずらし]", TransformObj().Position(), self, self);
}

GL::Level::ScreenAxes PlayerActor::ReboundScreenAxes() const noexcept
{
    // 水平の右と前は、スティックを世界へ回す入力用の行列の行をそのまま使う。画面の上と見る向きはカメラの傾きから作る
    const NS::Matrix& input = m_input->InputMatrix();
    const NS::Vector3 right{input._11, input._12, input._13};
    const NS::Vector3 flatForward{input._31, input._32, input._33};
    NS::Vector3 forward = flatForward;
    const std::optional<NS::CameraPose> pose = NS::GetCameraViewPose(this);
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
    return GL::Level::ScreenAxes{.right = right, .up = up, .forward = forward, .flatForward = flatForward};
}

NS::Vector3 PlayerActor::ReboundShiftInput(const NS::Vector3& assigned) const noexcept
{
    if (m_input->DesiredSpeedScale() < m_params->StickDeadzone())
    {
        return NS::Vector3{};
    }
    const GL::Level::ScreenAxes screen = ReboundScreenAxes();
    return GL::Level::ShiftInputOnScreen(assigned,
                                         screen.right,
                                         screen.up,
                                         screen.forward,
                                         m_input->StickRight(),
                                         m_input->StickForward());
}
