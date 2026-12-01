#pragma once

#include "Game/Level/Health.h"
#include "Game/Level/TackleGhost.h"
#include "Game/Player/PlayerStatus.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Sphere.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/CoreObject/EntityActor.h"
#include "NSlib/CoreObject/StateMachineOf.h"

#include "NSlib/Core/Types.h"
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    class CharaCtrl;
    class ActorList;
    struct ActionPlayParams;
}

namespace GL
{
    namespace Player
    {
        class PlayerInput;
        class PlayerParams;
        class PlayerAppearance;
        class ReboundParticles;
        struct TerrainImpactItem;
        struct ReboundFlightItem;
        struct DashTrailItem;
    }
}

namespace GL
{
    namespace Level
    {
        class ReboundPreview;
        class ThirdPersonFollow;
    }
}

class PlayerActor : public NS::EntityActor
{
public:
    PlayerActor() noexcept;
    ~PlayerActor() override;

    NS_REFLECT_DECLARE()
    [[nodiscard]] NS::StateMachineOf<PlayerActor>& States() noexcept { return *m_states; }
    [[nodiscard]] const NS::StateMachineOf<PlayerActor>& States() const noexcept { return *m_states; }
    [[nodiscard]] GL::Player::PlayerInput& Input() noexcept { return *m_input; }
    [[nodiscard]] const GL::Player::PlayerInput& Input() const noexcept { return *m_input; }
    [[nodiscard]] NS::CharaCtrl& CharaCtrl() noexcept { return *m_charaCtrl; }
    [[nodiscard]] const NS::CharaCtrl& CharaCtrl() const noexcept { return *m_charaCtrl; }
    [[nodiscard]] GL::Player::PlayerParams& Params() noexcept { return *m_params; }
    [[nodiscard]] const GL::Player::PlayerParams& Params() const noexcept { return *m_params; }
    [[nodiscard]] bool IsLandingCueAllowed() const noexcept { return m_landingCue.IsAllowed(); }
    [[nodiscard]] GL::Player::PlayerAppearance& Appearance() noexcept { return *m_appearance; }
    [[nodiscard]] GL::Level::ReboundPreview& ReboundIndicator() noexcept { return *m_reboundPreview; }
    [[nodiscard]] GL::Level::TackleGhost* Ghost() noexcept { return m_ghost.get(); }
    [[nodiscard]] const GL::Level::TackleGhost* Ghost() const noexcept { return m_ghost.get(); }

    using NS::SceneActor::Update;
    void Update(bool slamHeld);
    void UpdateAnimation();
    void OnEndPlay() override;

    [[nodiscard]] int JumpsRemaining() const noexcept { return m_jumpsRemaining; }
    [[nodiscard]] int CoyoteRemaining() const noexcept { return m_coyoteTimer; }
    [[nodiscard]] float MaxSpeed() const noexcept;
    [[nodiscard]] float RunSpeed() const noexcept;
    //! 先にルートを出現位置へ置いて呼ぶ
    void ResetState() noexcept;
    void SyncGroundState() noexcept;

    [[nodiscard]] bool IsAirDashing() const noexcept;
    [[nodiscard]] bool IsDashRebounding() const noexcept;
    [[nodiscard]] const GL::Player::AirDashStatus& AirDash() const noexcept { return m_airDash; }
    void StartAirDashAction() noexcept;
    void KeepAirDashSpeed(float dt) noexcept;
    void KeepAirDashExitSpeed() noexcept;
    [[nodiscard]] bool IsAirDashOver() const noexcept;
    void ChangeToWalkOrFall() noexcept;
    void UpdateDashRebound(float dt) noexcept;
    [[nodiscard]] bool CanMoveBody() const noexcept;
    [[nodiscard]] bool IsCurled() const noexcept;
    [[nodiscard]] GL::Player::PlayerMotion Motion() const noexcept;

    void TickTimers() noexcept;
    void AccelerateToInputDirection(float dt) noexcept;
    void AdvanceAirControlReturn() noexcept;
    void StartAirControlReturn() noexcept;
    void ApplyFriction(float dt) noexcept;
    void ApplyBrake(float dt) noexcept;
    void Jump(float dt) noexcept;
    void CutJumpRelease() noexcept;
    void Gravity(float dt) noexcept;

    [[nodiscard]] bool LedgeGrab() noexcept;
    [[nodiscard]] bool HoldLedge() noexcept;
    [[nodiscard]] bool LedgeJump() noexcept;
    void Shimmy(float dt) noexcept;
    void ClimbLedge() noexcept;
    void UpdateLedgeClimb() noexcept;
    void DropLedge() noexcept;

    void SetCurled(bool curled) noexcept;

    void WriteFollowState(GL::Level::ThirdPersonFollow* vcam) const;

    void InitAfterPlacement() override;

    void Restart() noexcept;

    void OnCourseStart() noexcept;

    void OnInstantDeath(int restartDelayFrames);

    void OnGoal(float fadeOutSeconds, float fadeInSeconds);

    void SetInputLocked(bool locked) noexcept;

    void ApplyDamage(int amount) noexcept;

    void Die() noexcept;

    void ResetHealth() noexcept;

    [[nodiscard]] bool IsDead() const noexcept;
    [[nodiscard]] int Health() const noexcept;

protected:
    void OnInit() override;
    void OnAssetsLoaded() override;
    void OnEntityUpdate() override;
    void OnEntityVisualUpdate() override;

private:
    [[nodiscard]] bool ReadInputAndDecide();

    void MoveBody(float dt) noexcept;
    [[nodiscard]] bool AcceptsAirDash() const noexcept;
    [[nodiscard]] bool CanStartAirDash() const noexcept;
    [[nodiscard]] NS::Vector3 AirDashStartDirection() const noexcept;
    [[nodiscard]] bool BeginAirDash() noexcept;
#if !defined(NS_SHIPPING)
    void UpdateReboundPreview();
#endif
    [[nodiscard]] float AirDashSpeed() const noexcept;
    [[nodiscard]] std::optional<int> AirDashStepsLeft() const noexcept;
    [[nodiscard]] bool IsAirDashFallingDeep() const noexcept;
    void TryBeginTerrainRebound() noexcept;
    void BeginTerrainRebound(const NS::Vector3& incoming,
                             const NS::Vector3& normal,
                             const NS::Vector3& assigned,
                             float baseSpeed) noexcept;
    [[nodiscard]] bool FloorReboundDirection(const NS::Vector3& normal, NS::Vector3& outDirection) const noexcept;
    [[nodiscard]] bool ReboundBaseDirection(const NS::Vector3& incoming,
                                            const NS::Vector3& normal,
                                            NS::Vector3& outDirection) const noexcept;
    [[nodiscard]] NS::Vector3 BendReboundByStick(const NS::Vector3& base, const NS::Vector3& normal) const noexcept;
    //! UpdateDashRebound から、反動のフレーム数を進めた直後に毎フレーム呼ぶ
    void TurnReboundTowardChosen() noexcept;
    void ObserveStick() noexcept;
    void ExtendReboundStop() noexcept;
    void HoldCameraForwardWhileReboundStickIsTilted() noexcept;
    void ObserveReboundPress() noexcept;
    void AdvanceMissedFrames() noexcept;
    [[nodiscard]] bool IsInAirDashStartState() const noexcept;
    [[nodiscard]] bool IsWaitingAfterMissedRebound() const noexcept;
    void CurlKeepingTheBodyCenter() noexcept;
    void ChooseReboundAtRelease() noexcept;
    void EndReboundChain() noexcept;
    void StartReboundChainCues(std::string_view prefix, int chain) noexcept;
    [[nodiscard]] float MoveMaxSlopeRadians() const noexcept;
    [[nodiscard]] GL::Level::ReboundChoice ChooseReboundInput() const noexcept;
    [[nodiscard]] GL::Level::ReboundChoiceLimits ReboundLimits() const noexcept;
    void ApplyReboundChoice(const GL::Level::ReboundChoice& choice) noexcept;
    [[nodiscard]] std::vector<NS::Vector3> ReboundTable() const;
    [[nodiscard]] GL::Level::ScreenAxes ReboundScreenAxes() const noexcept;
    void StartTerrainReboundCue(const NS::Vector3& contact, std::string_view name) noexcept;
    void StartReboundReleaseCue(std::string_view name) noexcept;
    //! 当たりのエフェクトを、最後の反動の記録と演出の項目 HitEffect の値から頼む
    friend struct GL::Player::TerrainImpactItem;
    friend struct GL::Player::ReboundFlightItem;
    friend struct GL::Player::DashTrailItem;
    [[nodiscard]] NS::ActionPlayParams ReboundCueParams(const NS::Vector3& contact);
    [[nodiscard]] std::string_view ReflectedReboundCueName() const;
    [[nodiscard]] bool IsReflectedReboundFull() const;
    void StartShiftedReboundReaction() noexcept;
    void DrawTerrainRebound() const;
    void DropPresses() noexcept;
    void StopTackleHitEffects() noexcept;
    void ChangeCurled(bool curled) noexcept;
    void UncurlWhenSettled() noexcept;
    [[nodiscard]] bool TryStickDirection(NS::Vector3& outDirection) const noexcept;
    [[nodiscard]] bool TryMoveInput(NS::Vector3& outDirection, float& outTopSpeed) const noexcept;
    [[nodiscard]] NS::Vector3 SnappedStickInWorld() const noexcept;
    // =========================================================================
    // 内部ヘルパー：接地復帰・状態進行・アニメーション選択
    // =========================================================================
    void RestoreOnLanding() noexcept;
    void RestoreWhileGrounded() noexcept;
    void LaunchJump() noexcept;
    void PrepareStateStep();
    void FinishStateStep();
    [[nodiscard]] bool PrepareStateStepOrDropPresses();
    [[nodiscard]] bool FindLedgeTopAt(const NS::Vector3& hangPos,
                                      float& outTop,
                                      NS::Vector3& outFaceNormal,
                                      NS::Vector3& outHangPos) const noexcept;
    void StartJumpAction() noexcept;
    [[nodiscard]] std::string_view ChooseMovementAction(float lateralSpeed) const noexcept;
    [[nodiscard]] float ChoosePlaybackSpeed(std::string_view action, float lateralSpeed) const noexcept;
    // =========================================================================
    // メンバ変数：所有コンポーネント・サブシステム・体力
    // =========================================================================
    std::unique_ptr<GL::Player::PlayerParams> m_params;
    std::unique_ptr<GL::Player::PlayerInput> m_input;
    std::unique_ptr<GL::Player::PlayerAppearance> m_appearance;
    std::unique_ptr<GL::Level::ReboundPreview> m_reboundPreview;
    GL::Player::LandingCueGate m_landingCue;
    NS::StateMachineOf<PlayerActor>* m_states = nullptr;
    GL::Level::Health m_health;
    std::unique_ptr<GL::Level::TackleGhost> m_ghost;
    std::unique_ptr<GL::Player::ReboundParticles> m_reboundParticles;
    std::optional<NS::Vector3> m_courseStartPosition;

    // =========================================================================
    // メンバ変数：通常移動・ジャンプ・反動・崖掴まり状態
    // =========================================================================
    bool m_inputInjected = false;
    bool m_prevJumpHeld = false;
    int m_jumpsRemaining = 1;
    int m_coyoteTimer = 0;
    int m_bufferTimer = 0;
    bool m_airControlReturning = false;
    int m_airControlReturnElapsed = 0;

    GL::Player::AirDashStatus m_airDash;
    NS::uint32 m_reboundEffectSequence = 0;

    NS::Vector3 m_facingDir{0.0f, 0.0f, 0.0f};
    float m_lastMoveDistance = 0.0f;           // 直前の Move で動いた距離 (m)
    float m_ledgeTopY = 0.0f;
    NS::Vector3 m_ledgeFaceNormal{0.0f, 0.0f, 0.0f};
    NS::Vector3 m_ledgeMantleStart{0.0f, 0.0f, 0.0f};
    NS::Vector3 m_ledgeMantleEnd{0.0f, 0.0f, 0.0f};
    int m_ledgeMantleTimer = 0;
};

[[nodiscard]] PlayerActor* FindPlayer(NS::ActorList& objects) noexcept;
