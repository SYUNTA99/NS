#include "Game/Player/PlayerActor.h"

#include "Game/Scene/GameScene.h"
#include "Game/Player/ReboundPreview.h"
#include "Game/Camera/ThirdPersonFollow.h"
#include "Game/Player/PlayerAppearance.h"
#include "Game/Player/PlayerParams.h"
#include "Game/Player/PlayerActionEffects.h"
#include "Game/Player/States/AirDashPlayerState.h"
#include "Game/Player/States/BrakePlayerState.h"
#include "Game/Player/States/DashReboundPlayerState.h"
#include "Game/Player/States/FallPlayerState.h"
#include "Game/Player/States/IdlePlayerState.h"
#include "Game/Player/States/WalkPlayerState.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/ActorList.h"
#include "NSlib/CoreObject/Asset/AnimClip.h"
#include "NSlib/CoreObject/SubObjs/Animation.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "NSlib/CoreObject/SubObjs/EffectObj.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "Game/Player/PlayerInput.h"
#include "NSlib/CoreObject/SubObjs/Shadow.h"
#include "NSlib/CoreObject/SubObjs/SoundObj.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string_view>
#include <variant>

namespace
{
    constexpr std::string_view WAIT_ACTION = "Wait";
    constexpr std::string_view WALK_ACTION = "Walk";
    constexpr std::string_view RUN_ACTION = "Run";
    constexpr std::string_view JUMP_ACTION = "Jump";
    constexpr std::string_view FALL_ACTION = "Fall";
    constexpr std::string_view AIR_DASH_ROLL_ACTION = "AirDashRoll";

    // actions の name の動作の、最初のアニメーションの項目のクリップ
    const NS::AnimClip* ActionClip(const NS::ActorAction* actions, std::string_view name) noexcept
    {
        if (actions == nullptr)
        {
            return nullptr;
        }
        const NS::ActorActionInfo* action = actions->FindAction(name);
        if (action == nullptr)
        {
            return nullptr;
        }
        for (const NS::ActorActionEvent& event : action->events)
        {
            if (const NS::ActionAnimInfo* anim = event.item.As<NS::ActionAnimInfo>())
            {
                return anim->clip;
            }
        }
        return nullptr;
    }

    bool HasActionClip(const NS::ActorAction* actions, std::string_view name) noexcept
    {
        const NS::AnimClip* clip = ActionClip(actions, name);
        return clip != nullptr && !clip->Path().empty();
    }

    bool CanPlayAction(const NS::ActorAction* actions, std::string_view name) noexcept
    {
        const NS::AnimClip* clip = ActionClip(actions, name);
        return clip != nullptr && clip->Clip() != nullptr;
    }
}

NS_REFLECT_BEGIN_IMPL(PlayerActor, NS::EntityActor)
NS_SUBOBJ(m_appearance, "Appearance")
NS_SUBOBJ(m_input, "Input")
NS_SUBOBJ(m_params, "Params")
NS_SUBOBJ(m_reboundPreview, "ReboundPreview")
NS_SUBOBJ(m_ghost, "TackleGhost")
NS_REFLECT_END_IMPL()

NS_PLACEABLE(PlayerActor, "自機")

PlayerActor::PlayerActor() noexcept = default;

PlayerActor::~PlayerActor() = default;
void PlayerActor::OnInit()
{
    // シーンに居ないアクターも OnInit を通るので、地形とカメラは居る時だけ受ける
    NS::Phys::PhysicsSystem* physics = nullptr;
    NS::CameraManager* cameras = nullptr;
    if (NS::Scene* scene = OwningScene())
    {
        physics = &scene->Physics();
        cameras = scene->GetCameraManager();
    }
    CreateSubObj(m_model);
    // ロボットのモデルの骨を動かす。クリップは .actor の動作が持つ
    CreateSubObj(m_animation);
    CreateSubObj(m_appearance);
    CreateSubObj(m_charaCtrl, physics, &Transform());
    CreateSubObj(m_input);
    CreateSubObj(m_params);
    CreateSubObj(m_shadow);
    CreateSubObj(m_ghost);
    CreateSubObj(m_effect);
    m_reboundParticles = std::make_unique<ReboundParticles>(m_effect.get(), cameras, physics);
    CreateSubObj(m_actorAction);
    CreateSubObj(m_reboundPreview);
    CreateSubObj(m_sound);
    // サブオブジェクトを全部作った後に組む
    (void)BuildStateMachine<PlayerActor,
                            IdlePlayerState,
                            WalkPlayerState,
                            FallPlayerState,
                            BrakePlayerState,
                            AirDashPlayerState,
                            DashReboundPlayerState>(this, m_states);
}

void PlayerActor::WriteFollowState(ThirdPersonFollow* vcam) const
{
    NS_ASSERT(vcam != nullptr, "書く先の追従カメラが無い");
    vcam->SetFollowMotion(m_charaCtrl->IsGrounded(), m_charaCtrl->Velocity());
    // 当たりの足元に立ち姿のカプセルを立てた時の中心を見る
    vcam->SetTargetHeightOffset(m_charaCtrl->StandingHalfHeight() - m_charaCtrl->CapsuleHalfHeight());
    FollowReboundState rebound{
        .widenView = IsAirDashing() || IsDashRebounding(),
    };
    // 帯の縦は表で丸めた向きから取るので、同じ当て方なら毎回同じ画面になる
    if (IsDashRebounding())
    {
        rebound.rebounding = true;
        rebound.verticalLean = std::clamp(m_airDash.LastRebound().shifted.y, -1.0f, 1.0f);
        NS::Vector3 horizontal{};
        if (m_airDash.m_reboundChosen && NS::TryNormalizeHorizontal(m_airDash.LastRebound().shifted, horizontal))
        {
            rebound.chosenDirection = horizontal;
        }
    }
    if (!vcam->SetFollowRebound(rebound))
    {
        NS_LOG_WARN("反動をカメラへ渡せない: 縦の向き {}", rebound.verticalLean);
    }
}

void PlayerActor::UpdateAnimation()
{
    NS::Animation* animation = GetAnimation();
    const NS::ActorAction* actions = GetActorAction();
    if (animation == nullptr || actions == nullptr)
    {
        return;
    }

    const float lateralSpeed = m_charaCtrl->LateralVelocity().Length();
    const std::string_view chosen = ChooseMovementAction(lateralSpeed);
    // 同じ動作を始め直すとクリップの時刻が先頭へ戻るので、名前が変わった時だけ始める
    if (!chosen.empty() && chosen != actions->CurrentName() && actions->FindAction(chosen) != nullptr)
    {
        (void)StartAction(chosen);
    }

    animation->SetSpeed(ChoosePlaybackSpeed(actions->CurrentName(), lateralSpeed));
}

void PlayerActor::Update(bool slamHeld)
{
    m_input->SetSlamHeld(slamHeld);
    m_inputInjected = true;
    NS::SceneActor::Update();
    m_inputInjected = false;
}

void PlayerActor::OnEntityUpdate()
{
    const bool stateStepPrepared = ReadInputAndDecide();
    // ヒットストップ中と、体を動かせないフレームは、状態機械を進めない
    if (!IsStopped() && stateStepPrepared)
    {
        StepStateMachine();
        FinishStateStep();
    }
    // 状態機械の中でヒットストップを要求した時は、そのフレームの体から止める
    if (!IsStopped())
    {
        const float dt = NS::OS::FrameTimer::FixedDelta();
        if (CanMoveBody() && dt > 0.0f)
        {
            MoveBody(dt);
        }
    }
    SyncAfterBody();
    // 記録する姿は、当たりの反応が Model を進めた後・見た目を更新する前の物
    m_ghost->Step(this, m_model.get());
    UpdateAnimation();
#if !defined(NS_SHIPPING)
    UpdateReboundPreview();
    m_reboundPreview->Draw();
#endif
    const PlayerMotion motion = Motion();
    // 丸まっている間は飛ぶ向きへ、立っている間は入力で向いた向きへモデルの前を向ける。止めの間は向きも止める
    if (motion.canMoveBody)
    {
        NS::Vector3 facing = m_facingDir;
        if (motion.curled)
        {
            facing = motion.velocity;
        }
        m_appearance->Face(*m_model, facing);
    }
    if (m_landingCue.Advance(NS::OS::FrameTimer::FixedDelta()))
    {
        (void)StartCue("Land");
    }
    const NS::Vector3 center = Transform().Position();
    const NS::Phys::Capsule capsule = m_charaCtrl->CapsuleAt(center);
    const auto landing = m_reboundParticles->Update(
        motion, ImpactSelf{.position = center,
                                      .foot = capsule.center - capsule.axis * (capsule.halfHeight + capsule.radius),
                                      .radius = m_charaCtrl->CapsuleRadius(),
                                      .grounded = m_charaCtrl->IsGrounded(),
                                      .stopFrames = HitStopFramesRemaining()});
    if (landing)
    {
        (void)StartCue("ReboundLandDust", NS::ActionPlayParams{.origin = landing->position, .scale = landing->speed});
    }
    DrawTerrainRebound();
}

bool PlayerActor::ReadInputAndDecide()
{
    // 機器の押した瞬間は固定フレームの終わりに下りるので、固定フレームごとに 1 回ここで読む
    if (!m_inputInjected)
    {
        NS_ASSERT(OwningScene() != nullptr, "シーンに居ない");
        m_input->Update(*OwningScene()->GetCameraManager());
    }
    const bool hitAtStepStart = IsHitStopping();
    const bool pressHeld = m_input->SlamHeld();
    m_airDash.m_pressed = pressHeld && !m_airDash.m_prevPressHeld;
    m_airDash.m_prevPressHeld = pressHeld;
    ObserveStick();
    AdvanceMissedFrames();
    ObserveReboundPress();
    ExtendReboundStop();
    HoldCameraForwardWhileReboundStickIsTilted();
    // ヒットストップの間は押下フラグを消費しないので、その間の押しはヒットストップ終了フレームまで残る
    if (m_input->RespawnPressed() && !hitAtStepStart)
    {
        if (GameScene* game = NS::Cast<GameScene>(OwningScene()))
        {
            game->RequestRespawnActors();
        }
    }
    return PrepareStateStepOrDropPresses();
}

bool PlayerActor::PrepareStateStepOrDropPresses()
{
    if (IsHitStopping())
    {
        return false;
    }
    const float dt = NS::OS::FrameTimer::FixedDelta();
    if (CanMoveBody() && dt > 0.0f)
    {
        PrepareStateStep();
        return true;
    }
    // 移動処理にも止まっている時の押下の消費を置くと、dt が 0 以下の時に 2 回走る
    DropPresses();
    return false;
}

void PlayerActor::ChangeToWalkOrFall() noexcept
{
    if (m_charaCtrl->IsGrounded())
    {
        (void)m_states->Change<WalkPlayerState>();
    }
    else
    {
        (void)m_states->Change<FallPlayerState>();
    }
}

std::string_view PlayerActor::ChooseMovementAction(float lateralSpeed) const noexcept
{
    // エアダッシュ・反動の状態は、動きの動作を始めない
    if (m_states->IsCurrent<AirDashPlayerState>() ||
        m_states->IsCurrent<DashReboundPlayerState>())
    {
        return {};
    }
    const NS::ActorAction* actions = GetActorAction();
    // 反動の後とダッシュの後の空中では転がり、丸まりを解くと歩き・走りの動作へ戻る
    if (IsCurled() && CanPlayAction(actions, AIR_DASH_ROLL_ACTION))
    {
        return AIR_DASH_ROLL_ACTION;
    }
    // 跳んだ所で始めた Jump は、上がっている間は残す
    if (actions->CurrentName() == JUMP_ACTION && m_charaCtrl->VerticalVelocity() > 0.0f)
    {
        return {};
    }
    std::string_view chosen = WAIT_ACTION;
    if (!m_charaCtrl->IsGrounded())
    {
        if (HasActionClip(actions, FALL_ACTION))
        {
            chosen = FALL_ACTION;
        }
    }
    else if (!NS::IsNearlyZero(lateralSpeed))
    {
        const float maxSpeed = MaxSpeed();
        if (HasActionClip(actions, WALK_ACTION))
        {
            chosen = WALK_ACTION;
        }
        if (maxSpeed > 0.0f && lateralSpeed >= maxSpeed * m_appearance->RunBlendRatio() &&
            HasActionClip(actions, RUN_ACTION))
        {
            chosen = RUN_ACTION;
        }
    }
    if (!CanPlayAction(actions, chosen))
    {
        return WAIT_ACTION;
    }
    return chosen;
}

void PlayerActor::StartJumpAction() noexcept
{
    (void)StartAction(JUMP_ACTION);
}

float PlayerActor::ChoosePlaybackSpeed(std::string_view action, float lateralSpeed) const noexcept
{
    if (action != WALK_ACTION && action != RUN_ACTION)
    {
        return 1.0f;
    }

    const float maxSpeed = MaxSpeed();
    if (maxSpeed <= 0.0f)
    {
        return 1.0f;
    }
    return std::max(m_appearance->MinPlaybackSpeed(), lateralSpeed / maxSpeed);
}

void PlayerActor::OnEndPlay()
{
    ResetState();
    NS::SceneActor::OnEndPlay();
}

void PlayerActor::InitAfterPlacement()
{
    ResetHealth();
}

void PlayerActor::OnCourseStart() noexcept
{
    m_courseStartPosition = Transform().Position();
}

void PlayerActor::OnInstantDeath(int restartDelayFrames)
{
    Die();
    if (GameScene* game = NS::Cast<GameScene>(OwningScene()))
    {
        game->NotifyPlayerDead(restartDelayFrames);
    }
}

void PlayerActor::OnGoal(float fadeOutSeconds,
                         float fadeInSeconds,
                         std::string_view resultScene,
                         const NS::Gfx::FadeShape& fadeShape)
{
    if (GameScene* game = NS::Cast<GameScene>(OwningScene()))
    {
        // ゴールは触れている間ずっと呼ばれうるので、クリアを始めた 1 回だけ鳴らす
        if (game->NotifyGoal(fadeOutSeconds, fadeInSeconds, std::string{resultScene}, fadeShape))
        {
            (void)StartCue("Goal");
        }
    }
}

void PlayerActor::SetInputLocked(bool locked) noexcept
{
    m_input->SetLocked(locked);
}

void PlayerActor::Restart() noexcept
{
    if (m_courseStartPosition.has_value())
    {
        Transform().Teleport(*m_courseStartPosition);
    }
    ResetState();
    ResetHealth();
    Appear();
}

void PlayerActor::ApplyDamage(int amount) noexcept
{
    m_health.ApplyDamage(amount);
}

void PlayerActor::Die() noexcept
{
    m_health.Deplete();
    Disappear();
}

void PlayerActor::ResetHealth() noexcept
{
    m_health.SetMaxHealth(m_params->MaxHealth());
    m_health.Reset();
}

bool PlayerActor::IsDead() const noexcept
{
    return m_health.IsDead();
}

int PlayerActor::Health() const noexcept
{
    return m_health.Current();
}

float PlayerActor::MaxSpeed() const noexcept
{
    return std::max(m_params->m_runSpeed, 0.0f);
}

float PlayerActor::RunSpeed() const noexcept
{
    return m_params->m_runSpeed;
}

bool PlayerActor::IsAirDashing() const noexcept
{
    // 状態機械を組む前はまだ預かっていないので nullptr を見る
    return m_states != nullptr && m_states->IsCurrent<AirDashPlayerState>();
}

bool PlayerActor::IsDashRebounding() const noexcept
{
    return m_states != nullptr && m_states->IsCurrent<DashReboundPlayerState>();
}

bool PlayerActor::CanMoveBody() const noexcept
{
    return IsAppeared() && !IsHitStopping();
}

void PlayerActor::StopTackleHitEffects() noexcept
{
    for (const std::string_view name : {"地形の反動[全部]", "地形の反動[弱い]", "地形の反動の明け[全部]",
                                        "地形の反動の明け[弱い]", "地形の反動の追加[3 回目]"})
    {
        StopCue(name);
    }
    m_ghost->Stop(m_model.get());
}

PlayerMotion PlayerActor::Motion() const noexcept
{
    return PlayerMotion{
        .curled = IsCurled(),
        .canMoveBody = CanMoveBody(),
        .airDashing = IsAirDashing(),
        .dashRebounding = IsDashRebounding(),
        .velocity = m_charaCtrl->Velocity(),
    };
}

void PlayerActor::ResetState() noexcept
{
    m_charaCtrl->SetVelocity(NS::Vector3{0.0f, 0.0f, 0.0f});
    m_input->ResetMovementInput();
    m_input->SetCameraForwardHeld(false);
    m_prevJumpHeld = false;
    m_jumpsRemaining = 1;
    m_coyoteTimer = 0;
    m_bufferTimer = 0;
    m_airControlReturning = false;
    m_airControlReturnElapsed = 0;
    m_charaCtrl->SetGrounded(false);
    m_facingDir = NS::Vector3{0.0f, 0.0f, 0.0f};
    m_airDash.Reset();
    m_reboundPreview->Hide();
    m_charaCtrl->SetSphereShape(false);
    m_states->Reset();
    OverrideHitStop(0);
    StopTackleHitEffects();
    m_reboundParticles->Reset();
    StopAllActions();
    OwningScene()->RequestStopScene(this, 0);
    // 潰れたままの描く形から出現位置の形へ補間されないよう、前のフレームの倍率ごと揃える
    m_appearance->ResetDrawScale(m_model.get());
    // 向く先 m_facingDir も消したので、モデルの向きも前のプレイの向きを残さず既定へ戻す
    m_model->SnapLocalRotation(NS::Quaternion::Identity);
    // 状態機械は立ちへ戻したので、立ちのクリップを前の姿勢から混ぜずに先頭から流す
    if (NS::Animation* animation = GetAnimation())
    {
        animation->Play(nullptr);
        // OnEndPlayからも呼ばれるので、動作は始めずクリップだけを流す
        if (CanPlayAction(GetActorAction(), WAIT_ACTION))
        {
            animation->Play(ActionClip(GetActorAction(), WAIT_ACTION)->Clip());
        }
    }
    m_landingCue = {};
}

void PlayerActor::DropPresses() noexcept
{
    m_input->ConsumePressed();
    m_prevJumpHeld = m_input->JumpHeld();
}

void PlayerActor::PrepareStateStep()
{
    if (CanStartAirDash() && BeginAirDash())
    {
        m_landingCue.Allow();
    }
}

void PlayerActor::FinishStateStep()
{
    UncurlWhenSettled();
    m_prevJumpHeld = m_input->JumpHeld();
    m_input->ConsumePressed();
}

namespace PlayerFunc
{
    PlayerActor* FindPlayer(NS::ActorList& objects) noexcept
    {
        for (NS::SceneActor* obj : objects)
        {
            if (PlayerActor* player = NS::Cast<PlayerActor>(obj))
            {
                return player;
            }
        }
        return nullptr;
    }
}
