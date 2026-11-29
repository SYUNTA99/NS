#include "Game/PlayerActor.h"

#include "Game/Level/ReboundDirections.h"
#include "Game/Player/PlayerAcceleration.h"
#include "Game/Player/PlayerAppearance.h"
#include "Game/Player/PlayerJudges.h"
#include "Game/Player/PlayerParams.h"
#include "Game/Player/States/FallPlayerState.h"
#include "Game/Player/States/IdlePlayerState.h"
#include "Game/Player/States/LedgeClimbingPlayerState.h"
#include "Game/Player/States/LedgeHangingPlayerState.h"
#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"
#include "Game/Player/PlayerInput.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/Phys/JoltCharacter.h"
#include "NSlib/Phys/PhysicsSystem.h"

#include <algorithm>
#include <cmath>

namespace
{
    // 正の角度は +X を -Z の側へ回す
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
} // namespace

void PlayerActor::MoveBody(float dt) noexcept
{
    // 壁に当たった後の速度からは面へ向かう分が抜ける。掴む向きに使うので、抜ける前の向きを覚える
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

    const NS::Vector3 before = TransformObj().Position();
    m_airDash.m_intended = m_charaCtrl->Velocity();
    m_charaCtrl->Move(dt, m_params->m_maxStepHeight, MoveMaxSlopeRadians());
    // 床を離れた後の次の着地だけで着地の演出を鳴らす。出現した場所で最初に着いた時は鳴らさない
    if (m_charaCtrl->WasGrounded() && !m_charaCtrl->IsGrounded())
    {
        m_landingCue.Allow();
    }
    else if (!m_charaCtrl->WasGrounded() && m_charaCtrl->IsGrounded())
    {
        m_landingCue.Request(m_params->m_landActionMinInterval);
    }
    const NS::Vector3 delta = TransformObj().Position() - before;
    m_lastMoveDistance = delta.Length();
    SyncGroundState();
    TryBeginTerrainRebound();
    // 着地した歩だけで見ると、反動の状態のまま接地して後から歩きへ戻った時に戻らないので、接地している歩ごとに見る。
    // 接地したまま始まった反動と、床から飛び出した直後の歩は、反動の状態なので続く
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
    // 次の歩の頭で 1 引いてから比べるので、宙の m_coyoteFrames 歩を跳べるように 1 を足す
    m_coyoteTimer = m_params->m_coyoteFrames + 1;
    m_airDash.m_remaining = 1;
}

void PlayerActor::TickTimers() noexcept
{
    NS::CharaCtrl& body = *m_charaCtrl;
    m_bufferTimer = std::max(0, m_bufferTimer - 1);
    if (m_input->JumpPressed())
    {
        // 押した歩の後に m_jumpBufferFrames 歩を残す。次の歩の頭で 1 引いてから比べるので 1 を足す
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
    return GL::Player::JudgeMoveInput(m_input->DesiredSpeedScale(), m_params->StickDeadzone()) &&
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
    // カメラで世界へ回してからそろえる。そろう先を世界の軸に固定し、カメラの角度で反動の表の向きからずれないようにする
    return GL::Level::SnapHorizontalDirection(m_input->DesiredDirection(), m_params->m_reboundStickDivisions);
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
        // 空中は反動の入力と同じ数の向きへそろえる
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
        // 返った軌道を落ちた最初のフレームで折らない。0 から滑らかに上げ、戻りの初めほどゆっくり効かせる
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
    GL::Player::Accelerate(&body, direction, turningDrag, acceleration, topSpeed, dt);
}

void PlayerActor::StartAirControlReturn() noexcept
{
    m_airControlReturning = true;
    m_airControlReturnElapsed = 0;
}

void PlayerActor::AdvanceAirControlReturn() noexcept
{
    // 失敗の後の待ちの間は進めない。待ちが明けてから、今までと同じ長さで戻す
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
    GL::Player::Decelerate(m_charaCtrl.get(), m_params->m_friction, dt);
}

void PlayerActor::ApplyBrake(float dt) noexcept
{
    GL::Player::Decelerate(m_charaCtrl.get(), m_params->m_deceleration, dt);
}

void PlayerActor::Jump(float) noexcept
{
    NS::CharaCtrl& body = *m_charaCtrl;
    if (GL::Player::JudgeJump(
            body.IsGrounded(), m_coyoteTimer, m_jumpsRemaining, m_input->JumpPressed(), m_bufferTimer))
    {
        LaunchJump();
    }
}

void PlayerActor::LaunchJump() noexcept
{
    m_charaCtrl->SetVerticalVelocity(m_params->m_jumpImpulse);
    // 縁からは跳べる回数を見ずに跳ぶので、0 から先へは減らさない
    m_jumpsRemaining = std::max(0, m_jumpsRemaining - 1);
    m_bufferTimer = 0;
    m_coyoteTimer = 0;
    // オデッセイの Player::exeJump と同じく、跳ぶ所で動作を始める。跳ぶ音はこの動作のフレーム 0 の項目が鳴らす
    StartJumpAction();
    // 跳んだ後の着地で、着地の音を鳴らせるようにする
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
    // 掴まっている間に玉にすると縁を測り直す手の高さが下がり、押したフレームに縁を放して 0.5 m 落ちた
    if (curled && (m_states->IsCurrent<GL::Player::LedgeHangingPlayerState>() ||
                   m_states->IsCurrent<GL::Player::LedgeClimbingPlayerState>()))
    {
        return;
    }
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
    // 半長ぶん根を上げ下げして、立ち姿と玉の当たりの下端を揃える
    float rise = charaCtrl.StandingHalfHeight();
    if (curled)
    {
        rise = -rise;
    }
    // TODO: 低い天井で立ち姿へ戻す検査は無い。現在のコースでは次の接触解決に任せる
    // 形の変更を動きとして補間しないよう、前フレームの位置もずらす
    TransformObj().ShiftPosition(NS::Vector3{0.0f, rise, 0.0f});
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
    // 反動が明けたフレームは接地のフラグが残ったまま上向きの速度が入る。速度を見ないと宙へ出る前に解ける
    if (body.VerticalVelocity() > 0.0f)
    {
        return;
    }
    ChangeCurled(false);
}

namespace
{
    struct LedgeSpot
    {
        NS::Vector3 hangPos;
        NS::Vector3 faceNormal; // 掴む面の、自機の側を向く水平の向き
        float topY = 0.0f;
    };

    // よじ登りを終えた体の中心。塞がっているかの確かめと登る先の両方がこの点を使う
    // ぶら下がりの中心は面から半径ぶん外。直径ぶん奥へ進めると中心が縁から半径ぶん内側に入り、体が上面に乗る
    // halfHeight は円柱の半分の高さで、掴む時は立ち姿、掴まった後は今の当たりの形で測る
    [[nodiscard]] NS::Vector3 MantleEnd(const NS::CharaCtrl& charaCtrl, float halfHeight, const LedgeSpot& ledge) noexcept
    {
        const float mantleStep = 2.0f * charaCtrl.CapsuleRadius();
        return NS::Vector3{
            ledge.hangPos.x - ledge.faceNormal.x * mantleStep,
            ledge.topY + halfHeight + charaCtrl.CapsuleRadius(),
            ledge.hangPos.z - ledge.faceNormal.z * mantleStep,
        };
    }

    struct LedgeBand
    {
        float handY = 0.0f;
        float below = 0.0f;
        float above = 0.0f;
    };

    // 縁を当たりの本当の形で探す。境界箱で探すと、傾いた坂や回した壁の周りの空中に縁ができる。
    // 壁の面は、上面が帯に入る壁なら必ず当たる帯の一番下の高さで、dir へ撃って見つける。
    // 上面は、面から reach だけ奥を帯の上から下へ撃って見つける。傾きが maxSlopeRadians 以下の登れる面は、壁にしない
    // 上面は登れる面だけにする
    [[nodiscard]] bool FindLedge(const NS::Phys::PhysicsSystem& physics,
                                 const NS::CharaCtrl& charaCtrl,
                                 const NS::Vector3& center,
                                 const NS::Vector3& dir,
                                 const LedgeBand& band,
                                 float reach,
                                 float halfHeight,
                                 float maxSlopeRadians,
                                 LedgeSpot& outLedge)
    {
        const float radius = charaCtrl.CapsuleRadius();
        const NS::Vector3 faceOrigin{center.x, band.handY - band.below, center.z};
        float faceDistance = 0.0f;
        NS::Vector3 faceHitNormal{};
        if (!physics.Raycast(faceOrigin, dir, radius + reach, faceDistance, faceHitNormal, JPH::BodyID{}) ||
            NS::Phys::IsWalkableNormal(faceHitNormal.y, maxSlopeRadians))
        {
            return false;
        }
        NS::Vector3 faceNormal{};
        if (!NS::TryNormalizeHorizontal(faceHitNormal, faceNormal))
        {
            return false;
        }

        const NS::Vector3 facePoint = faceOrigin + dir * faceDistance;
        const NS::Vector3 topOrigin{
            facePoint.x - faceNormal.x * reach, band.handY + band.above + radius, facePoint.z - faceNormal.z * reach};
        float topDistance = 0.0f;
        NS::Vector3 topNormal{};
        if (!physics.Raycast(topOrigin,
                             NS::Vector3{0.0f, -1.0f, 0.0f},
                             band.above + band.below + 2.0f * radius,
                             topDistance,
                             topNormal,
                             JPH::BodyID{}) ||
            !NS::Phys::IsWalkableNormal(topNormal.y, maxSlopeRadians))
        {
            return false;
        }
        const float top = topOrigin.y - topDistance;
        if (!GL::Player::IsLedgeTopInBand(band.handY, top, band.below, band.above))
        {
            return false;
        }

        const LedgeSpot ledge{
            NS::Vector3{facePoint.x + faceNormal.x * radius, top - halfHeight, facePoint.z + faceNormal.z * radius},
            faceNormal,
            top,
        };
        // 登り終えた体が地形に入るなら縁ではない。オーバーハングと低い天井の下では掴めない。
        // 体と同じ太さで、上面から半径だけ上から頭の上端までを見る。足元は上面に触れるので見ない
        const NS::Vector3 mantleEnd = MantleEnd(charaCtrl, halfHeight, ledge);
        const float headTop = mantleEnd.y + halfHeight + radius;
        const float lowestCenter = top + 2.0f * radius;
        const float highestCenter = std::max(lowestCenter, headTop - radius);
        const NS::Phys::Capsule climbed{
            .center = NS::Vector3{mantleEnd.x, 0.5f * (lowestCenter + highestCenter), mantleEnd.z},
            .halfHeight = 0.5f * (highestCenter - lowestCenter),
            .radius = radius,
        };
        if (physics.OverlapsCapsule(climbed))
        {
            return false;
        }
        outLedge = ledge;
        return true;
    }
} // namespace

bool PlayerActor::LedgeGrab() noexcept
{
    NS::CharaCtrl& body = *m_charaCtrl;
    // 玉の間は掴まない。エアダッシュで玉になった体は、着地まで玉のまま飛ぶ
    if (IsCurled())
    {
        return false;
    }
    if (!GL::Player::JudgeLedgeGrab(body.IsGrounded(), body.VerticalVelocity()))
    {
        return false;
    }

    NS::Vector3 dir{};
    if (!NS::TryNormalizeHorizontal(m_facingDir, dir))
    {
        return false;
    }

    // 縁は立ち姿の手の高さで測る。玉の寸法では低すぎる所を探し、落下中に掴めない
    const NS::CharaCtrl& charaCtrl = *m_charaCtrl;
    const float halfHeight = charaCtrl.StandingHalfHeight();
    NS::Vector3 pos = TransformObj().Position();
    pos.y += halfHeight - charaCtrl.CapsuleHalfHeight();
    // 帯の上は今フレーム動いた距離まで。速く落ちると 1 フレームで縁の上端を通り過ぎて掴み損ねる
    const LedgeBand band{pos.y + halfHeight, m_params->m_ledgeGrabBelowHand, m_lastMoveDistance};
    LedgeSpot ledge{};
    NS_ASSERT(Game, OwningScene() != nullptr, "LedgeGrab: シーンに居ないアクターで縁を探している");
    if (!FindLedge(OwningScene()->Physics(),
                   charaCtrl,
                   pos,
                   dir,
                   band,
                   m_params->m_ledgeReach,
                   halfHeight,
                   m_params->MaxSlopeRadians(),
                   ledge))
    {
        return false;
    }

    // 立ち姿でぶら下がる。ぶら下がる位置は立ち姿の中心なので、
    // 置く前に解く。置いた後に解くと根が半長ぶん上がる
    ChangeCurled(false);
    TransformObj().SetPosition(ledge.hangPos);
    body.SetVelocity(NS::Vector3{0.0f, 0.0f, 0.0f});
    m_ledgeTopY = ledge.topY;
    m_ledgeFaceNormal = ledge.faceNormal;
    EndReboundChain();
    (void)m_states->Change<GL::Player::LedgeHangingPlayerState>();
    return true;
}

bool PlayerActor::HoldLedge() noexcept
{
    NS::CharaCtrl& body = *m_charaCtrl;
    float top = 0.0f;
    NS::Vector3 faceNormal{};
    NS::Vector3 hangPos{};
    if (!FindLedgeTopAt(TransformObj().Position(), top, faceNormal, hangPos))
    {
        DropLedge();
        return false;
    }

    m_ledgeTopY = top;
    m_ledgeFaceNormal = faceNormal;
    m_facingDir = -faceNormal;
    TransformObj().SetPosition(hangPos);
    body.SetVelocity(NS::Vector3{0.0f, 0.0f, 0.0f});
    return true;
}

bool PlayerActor::LedgeJump() noexcept
{
    if (!m_input->JumpPressed())
    {
        return false;
    }

    LaunchJump();
    m_charaCtrl->SetGrounded(false);
    (void)m_states->Change<GL::Player::FallPlayerState>();
    return true;
}

void PlayerActor::ClimbLedge() noexcept
{
    NS::CharaCtrl& body = *m_charaCtrl;
    const NS::CharaCtrl& charaCtrl = *m_charaCtrl;
    const NS::Vector3 pos = TransformObj().Position();
    m_ledgeMantleStart = pos;
    m_ledgeMantleEnd =
        MantleEnd(charaCtrl, charaCtrl.CapsuleHalfHeight(), LedgeSpot{pos, m_ledgeFaceNormal, m_ledgeTopY});
    m_ledgeMantleTimer = 0;
    (void)m_states->Change<GL::Player::LedgeClimbingPlayerState>();
    body.SetVelocity(NS::Vector3{0.0f, 0.0f, 0.0f});
}

void PlayerActor::DropLedge() noexcept
{
    NS::CharaCtrl& body = *m_charaCtrl;
    (void)m_states->Change<GL::Player::FallPlayerState>();
    body.SetVelocity(NS::Vector3{0.0f, 0.0f, 0.0f});
    body.SetGrounded(false);
    // 壁と逆を向いて落ちる。壁を向いたままだと、帯の上の余白に縁が入って次のフレームで掴み直す
    m_facingDir = m_ledgeFaceNormal;
}

void PlayerActor::Shimmy(float dt) noexcept
{
    if (m_input->StickRight() != 0.0f)
    {
        // 面法線に水平直交する縁方向へ進め、移動先で見つけた面から半径だけ外と上面の高さへ置き直す。面が折れていても面に沿う
        const NS::Vector3 pos = TransformObj().Position();
        const NS::Vector3 alongDir{-m_ledgeFaceNormal.z, 0.0f, m_ledgeFaceNormal.x};
        const NS::Vector3 step = alongDir * (m_input->StickRight() * m_params->m_ledgeShimmySpeed * dt);
        const NS::Vector3 shimmied = pos + step;
        // 移動先にも掴める縁が続いている時だけ動く。端なら止めて落とさない
        float top = 0.0f;
        NS::Vector3 faceNormal{};
        NS::Vector3 hangPos{};
        if (FindLedgeTopAt(shimmied, top, faceNormal, hangPos))
        {
            // 面が手前へ折れている所で見つけた面の前へ置くと、面に沿って進んだ向きの逆へ跳ぶ。
            // その時は見つけた面に垂直な向きだけ寄せる。奥へ折れている所は面の前へ置き、角を回り込む
            NS::Vector3 placed = hangPos;
            if (NS::DotHorizontal(faceNormal, step) < 0.0f)
            {
                const float awayFromFace = NS::DotHorizontal(shimmied - hangPos, faceNormal);
                placed = shimmied - NS::HorizontalPart(faceNormal) * awayFromFace;
                placed.y = hangPos.y;
            }
            // 折れた面へ持ち替えたら、向きも上面の高さも新しい面に合わせる
            m_ledgeFaceNormal = faceNormal;
            m_ledgeTopY = top;
            m_facingDir = -faceNormal;
            TransformObj().SetPosition(placed);
        }
    }
}

void PlayerActor::UpdateLedgeClimb() noexcept
{
    NS::CharaCtrl& body = *m_charaCtrl;
    ++m_ledgeMantleTimer;
    float t = 1.0f;
    if (m_params->m_ledgeClimbFrames > 0)
    {
        t = NS::Clamp(static_cast<float>(m_ledgeMantleTimer) / static_cast<float>(m_params->m_ledgeClimbFrames), 0.0f, 1.0f);
    }

    // 2 段に割るのは角への食い込みを避けるため。前半は上昇だけで前へ進まない
    NS::Vector3 pos{0.0f, 0.0f, 0.0f};
    if (t < 0.5f)
    {
        const float u = t / 0.5f;
        pos.x = m_ledgeMantleStart.x;
        pos.z = m_ledgeMantleStart.z;
        pos.y = NS::Lerp(m_ledgeMantleStart.y, m_ledgeMantleEnd.y, u);
    }
    else
    {
        const float u = (t - 0.5f) / 0.5f;
        pos.x = NS::Lerp(m_ledgeMantleStart.x, m_ledgeMantleEnd.x, u);
        pos.z = NS::Lerp(m_ledgeMantleStart.z, m_ledgeMantleEnd.z, u);
        pos.y = m_ledgeMantleEnd.y;
    }
    TransformObj().SetPosition(pos);
    body.SetVelocity(NS::Vector3{0.0f, 0.0f, 0.0f});

    if (t >= 1.0f)
    {
        TransformObj().SetPosition(m_ledgeMantleEnd);
        (void)m_states->Change<GL::Player::IdlePlayerState>();
        body.SetGrounded(true);
        // SetGrounded は前の接地も真にするので、次の移動は着地と読まない。ここで着地の分を戻す
        RestoreOnLanding();
    }
}

bool PlayerActor::FindLedgeTopAt(const NS::Vector3& hangPos,
                                 float& outTop,
                                 NS::Vector3& outFaceNormal,
                                 NS::Vector3& outHangPos) const noexcept
{
    const NS::CharaCtrl& charaCtrl = *m_charaCtrl;
    const NS::Vector3 inward{-m_ledgeFaceNormal.x, 0.0f, -m_ledgeFaceNormal.z};
    // 手の高さは前のフレームに測った上面。撃った線で測り直す上面は誤差で手より少し上に出るので、その分を許す
    const LedgeBand band{
        hangPos.y + charaCtrl.CapsuleHalfHeight(), m_params->m_ledgeGrabBelowHand, m_params->m_ledgeHoldAboveHand};
    LedgeSpot ledge{};
    NS_ASSERT(Game, OwningScene() != nullptr, "FindLedgeTopAt: シーンに居ないアクターで縁を探している");
    if (!FindLedge(OwningScene()->Physics(),
                   charaCtrl,
                   hangPos,
                   inward,
                   band,
                   m_params->m_ledgeReach,
                   charaCtrl.CapsuleHalfHeight(),
                   m_params->MaxSlopeRadians(),
                   ledge))
    {
        return false;
    }
    outTop = ledge.topY;
    outFaceNormal = ledge.faceNormal;
    outHangPos = ledge.hangPos;
    return true;
}
