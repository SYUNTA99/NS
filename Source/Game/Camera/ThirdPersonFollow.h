#pragma once

#include "NSlib/Core/Interpolated.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/SubObjs/VirtualCamera.h"
#include "NSlib/CoreObject/Reflection/ActorRef.h"

namespace NS
{
    class SceneActor;
    class Transform;
    namespace Phys
    {
        class PhysicsSystem;
    }
}

class PlayerActor;

struct FollowReboundState
{
    bool rebounding = false;
    float verticalLean = 0.0f;
    bool widenView = false;
    NS::Vector3 chosenDirection{};
};

class ThirdPersonFollow : public NS::VirtualCamera
{
public:
    ThirdPersonFollow() noexcept;

    [[nodiscard]] const NS::Transform* Target() const noexcept;
    [[nodiscard]] const NS::SceneActor* TargetActor() const noexcept { return m_target; }

    [[nodiscard]] NS::ActorRef TargetRef() const noexcept { return m_targetRef; }

    void SetTarget(const NS::SceneActor* target, const ::PlayerActor* player) noexcept
    {
        m_target = target;
        m_targetPlayer = player;
    }

    void ResetPose() noexcept;

    void SetFollowMotion(bool grounded, const NS::Vector3& velocity) noexcept;
    //! ルートを上下させても見る高さを保つためのずれ
    void SetTargetHeightOffset(float offset) noexcept;

    bool SetFollowRebound(const FollowReboundState& desc) noexcept;

    void ClearRebound() noexcept;

    void SetSensX(float radPerPixel) noexcept;
    [[nodiscard]] float SensX() const noexcept { return m_sensX; }
    void SetSensY(float radPerPixel) noexcept;
    [[nodiscard]] float SensY() const noexcept { return m_sensY; }
    void SetInvertX(bool invert) noexcept;
    [[nodiscard]] bool IsInvertX() const noexcept { return m_invertX; }
    void SetInvertY(bool invert) noexcept;
    [[nodiscard]] bool IsInvertY() const noexcept { return m_invertY; }

    [[nodiscard]] float Distance() const noexcept { return m_distance; }

    [[nodiscard]] float Yaw() const noexcept { return m_yaw; }
    [[nodiscard]] float Pitch() const noexcept { return m_pitch; }

    [[nodiscard]] const NS::Vector3& Look() const noexcept { return m_look.Current(); }

    [[nodiscard]] float InitialYaw() const noexcept { return m_initialYaw; }
    [[nodiscard]] float InitialPitch() const noexcept { return m_initialPitch; }

    void OnUpdate(const NS::Phys::PhysicsSystem& physics) override;

    //! alpha で補間した target を追う最終姿勢を返す
    [[nodiscard]] NS::CameraPose EvaluatePose(float alpha) const noexcept override;

    NS_REFLECT_CLASS(ThirdPersonFollow, NS::VirtualCamera)

private:
    void UpdateReboundPhase(bool began, bool rebounding, const NS::Vector3& head) noexcept;

    [[nodiscard]] NS::Vector3 UpdateReboundLook(const NS::Vector3& head,
                                                const NS::Vector3& ball,
                                                float verticalLean,
                                                float dt) noexcept;

    // 追う相手の先頭から置きたいカメラの位置への光線で地形を探し、見せる距離の上限を 1 フレーム進める
    void UpdateOcclusion(const NS::Phys::PhysicsSystem& physics,
                         const NS::Vector3& root,
                         const NS::Vector3& head,
                         const NS::Vector3& look,
                         float dt);

    // 反動の後に落ちる間、真下の床を画面の下端の内側へ入れる角度を 1 フレーム進める
    void UpdateFloorView(const NS::Phys::PhysicsSystem& physics,
                         const NS::Vector3& root,
                         const NS::Vector3& look,
                         bool began,
                         bool rebounding,
                         bool pitchMoved,
                         float dt);

    // 回り込む間はヨーの入力を捨てて、飛ぶ先を必ず正面へ寄せる
    void UpdateReboundYaw(const NS::Vector3& chosenDirection, float yawBeforeInput, float dt) noexcept;

    [[nodiscard]] float FollowPositionPitch() const noexcept;

    [[nodiscard]] float ViewFovRadians() const noexcept;
    [[nodiscard]] float ShownDistance() const noexcept;

    enum class ReboundPhase
    {
        None,
        Following,
        Returning,
    };

    NS_SHARED("追従対象", m_targetRef);
    NS::ActorRef m_targetRef{};
    const NS::SceneActor* m_target = nullptr;
    const ::PlayerActor* m_targetPlayer = nullptr;

    bool m_followGrounded = false;
    float m_followHorizontalSpeed = 0.0f; // 速度の向きは使わないので水平の大きさへ畳んで持つ
    float m_followVerticalSpeed = 0.0f;
    bool m_hasFollowMotion = false;
    float m_targetHeightOffset = 0.0f;

    float m_yaw = 0.0f;
    float m_pitch = -0.2618f;

    NS_SHARED("初期ヨー", m_initialYaw);
    float m_initialYaw = 0.0f;
    NS_PROTECTED("初期ピッチ", m_initialPitch);
    float m_initialPitch = -0.2618f;

    float m_distance = 6.0f;
    NS_SHARED("バネ角速度", m_springOmega);
    float m_springOmega = 6.0f;

    NS_PROTECTED("待機時距離", m_idleDistance);
    float m_idleDistance = 5.0f;
    NS_PROTECTED("走行時距離", m_runDistance);
    float m_runDistance = 6.0f;
    NS_SHARED("ジャンプ時距離", m_jumpDistance);
    float m_jumpDistance = 7.0f;
    NS_SHARED("走り判定速度", m_runSpeedThreshold);
    float m_runSpeedThreshold = 4.0f;

    NS_SHARED("頭の高さ", m_headHeight);
    float m_headHeight = 1.2f;

    NS_SHARED("感度 X", m_sensX);
    float m_sensX = 0.0030f;
    NS_SHARED("感度 Y", m_sensY);
    float m_sensY = 0.0030f;
    NS_SHARED("スティック感度 X", m_stickSensX);
    float m_stickSensX = 2.0f;
    NS_SHARED("スティック感度 Y", m_stickSensY);
    float m_stickSensY = 1.5f;
    NS_SHARED("反転 X", m_invertX);
    bool m_invertX = false;
    NS_SHARED("反転 Y", m_invertY);
    bool m_invertY = false;

    NS_SHARED("ピッチ下限", m_pitchMin);
    float m_pitchMin = -1.396f;
    NS_SHARED("ピッチ上限", m_pitchMax);
    float m_pitchMax = -0.0873f;

    NS_SHARED("反動の間の横と前後のバネ角速度", m_reboundFollowOmega);
    float m_reboundFollowOmega = 2.0f;
    NS_SHARED("反動の間の横と前後の遅れの上限", m_reboundMaxLag);
    float m_reboundMaxLag = 4.0f;
    // 反動でカメラへ向かう間に、注視点が自機より奥へ遅れてよい上限
    NS_SHARED("カメラへ向かう遅れの上限", m_reboundTowardCameraMaxLag);
    float m_reboundTowardCameraMaxLag = 0.5f;
    NS_SHARED("反動の間の上下の帯", m_reboundScreenBand);
    float m_reboundScreenBand = 0.5f;
    NS_SHARED("反動の縦の向きで帯をずらす割合", m_reboundBandLean);
    float m_reboundBandLean = 0.3f;
    NS_SHARED("速い間に広げる視野角", m_widenDegrees);
    float m_widenDegrees = 8.0f;
    NS_SHARED("視野角を寄せるバネ角速度", m_widenOmega);
    float m_widenOmega = 8.0f;
    NS_SHARED("遮った地形から離す距離", m_occlusionMargin);
    float m_occlusionMargin = 0.3f;
    NS_SHARED("反動の後に戻すフレーム数", m_reboundReturnFrames);
    int m_reboundReturnFrames = 20;
    NS_SHARED("足元を映す回り込みの上限", m_floorViewOrbitMax);
    float m_floorViewOrbitMax = 10.0f;
    NS_SHARED("足元を映す画面の位置", m_floorViewBottom);
    float m_floorViewBottom = 0.9f;
    NS_SHARED("足元を映すバネ角速度", m_floorViewOmega);
    float m_floorViewOmega = 5.0f;
    NS_SHARED("足元を探す距離", m_floorViewProbe);
    float m_floorViewProbe = 60.0f;
    NS_SHARED("足元を映し始める縦の速さ", m_floorViewStartSpeed);
    float m_floorViewStartSpeed = 8.0f;
    NS_SHARED("足元から戻すバネ角速度", m_floorViewReturnOmega);
    float m_floorViewReturnOmega = 8.0f;
    // カメラの前と反発方向の間の角度が、この 2 つの間にある反動だけ回す
    NS_SHARED("横の反動でカメラを回し始める角度", m_reboundYawStartDegrees);
    float m_reboundYawStartDegrees = 70.0f;
    NS_SHARED("横の反動でカメラを回す角度の上限", m_reboundYawMaxDegrees);
    float m_reboundYawMaxDegrees = 110.0f;
    NS_SHARED("横の反動でカメラを回すバネ角速度", m_reboundYawOmega);
    float m_reboundYawOmega = 10.0f;
    // 1 より小さいほど、向きが遅れて動き出した勢いで正面を行き過ぎてから戻る
    NS_SHARED("横の反動でカメラを回す減衰比", m_reboundYawDamping);
    float m_reboundYawDamping = 0.65f;
    NS_PROTECTED_ACCESSOR(float, "ファークリップ", FarPlane(), SetFarPlane);
    NS_ACCESSOR(int, "優先度", VcamPriority(), SetVcamPriority);

    FollowReboundState m_rebound{};
    bool m_wasRebounding = false;
    ReboundPhase m_reboundPhase = ReboundPhase::None;
    NS::Vector3 m_reboundAnchor{};
    NS::Vector3 m_reboundAnchorVelocity{};
    float m_reboundLagCap = 0.0f;
    NS::Vector3 m_reboundReturnOffset{};
    int m_reboundReturnFrame = 0;
    float m_reboundBaseDistance = 0.0f;
    float m_widenNow = 0.0f;
    float m_occludedDistance = 0.0f;
    bool m_hasOccludedDistance = false;
    NS::Interpolated<NS::Vector3> m_look{};
    bool m_hasLook = false;
    bool m_floorViewActive = false;
    bool m_floorViewStickUsed = false;
    float m_floorOrbit = 0.0f;
    float m_floorTilt = 0.0f;
    float m_floorOrbitVelocity = 0.0f;
    float m_floorTiltVelocity = 0.0f;
    float m_floorOrbitGoal = 0.0f;
    float m_floorTiltGoal = 0.0f;
    float m_reboundYawGoal = 0.0f;
    float m_reboundYawVelocity = 0.0f;
    bool m_reboundYawTurning = false;
    bool m_reboundYawDecided = false;
};

