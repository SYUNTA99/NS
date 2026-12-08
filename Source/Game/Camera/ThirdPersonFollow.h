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

    void UpdateReboundYaw(const NS::Vector3& chosenDirection, bool yawInput, float dt) noexcept;

    [[nodiscard]] float FollowPositionPitch() const noexcept;

    [[nodiscard]] float ViewFovRadians() const noexcept;
    [[nodiscard]] float ShownDistance() const noexcept;

    enum class ReboundPhase
    {
        None,
        Following,
        Returning,
    };

    NS_FIELD(NS::ActorRef, m_targetRef, "追従対象"){};
    const NS::SceneActor* m_target = nullptr;
    const ::PlayerActor* m_targetPlayer = nullptr;

    bool m_followGrounded = false;
    float m_followHorizontalSpeed = 0.0f; // 速度の向きは使わないので水平の大きさへ畳んで持つ
    float m_followVerticalSpeed = 0.0f;
    bool m_hasFollowMotion = false;
    float m_targetHeightOffset = 0.0f;

    float m_yaw = 0.0f;
    float m_pitch = -0.2618f;

    NS_FIELD(float, m_initialYaw, "初期ヨー") = 0.0f;
    NS_PROTECTED_FIELD(float, m_initialPitch, "初期ピッチ") = -0.2618f;

    float m_distance = 6.0f;
    NS_FIELD(float, m_springOmega, "バネ角速度") = 6.0f;

    NS_PROTECTED_FIELD(float, m_idleDistance, "待機時距離") = 5.0f;
    NS_PROTECTED_FIELD(float, m_runDistance, "走行時距離") = 6.0f;
    NS_FIELD(float, m_jumpDistance, "ジャンプ時距離") = 7.0f;
    NS_FIELD(float, m_runSpeedThreshold, "走り判定速度") = 4.0f;

    NS_FIELD(float, m_headHeight, "頭の高さ") = 1.2f;

    NS_FIELD(float, m_sensX, "感度 X") = 0.0030f;
    NS_FIELD(float, m_sensY, "感度 Y") = 0.0030f;
    NS_FIELD(float, m_stickSensX, "スティック感度 X") = 2.0f;
    NS_FIELD(float, m_stickSensY, "スティック感度 Y") = 1.5f;
    NS_FIELD(bool, m_invertX, "反転 X") = false;
    NS_FIELD(bool, m_invertY, "反転 Y") = false;

    NS_FIELD(float, m_pitchMin, "ピッチ下限") = -1.396f;
    NS_FIELD(float, m_pitchMax, "ピッチ上限") = -0.0873f;

    NS_FIELD(float, m_reboundFollowOmega, "反動の間の横と前後のバネ角速度") = 4.0f;
    NS_FIELD(float, m_reboundMaxLag, "反動の間の横と前後の遅れの上限") = 1.5f;
    // 反動でカメラへ向かう間に、注視点が自機より奥へ遅れてよい上限
    NS_FIELD(float, m_reboundTowardCameraMaxLag, "カメラへ向かう遅れの上限") = 0.5f;
    NS_FIELD(float, m_reboundScreenBand, "反動の間の上下の帯") = 0.5f;
    NS_FIELD(float, m_reboundBandLean, "反動の縦の向きで帯をずらす割合") = 0.3f;
    NS_FIELD(float, m_widenDegrees, "速い間に広げる視野角") = 8.0f;
    NS_FIELD(float, m_widenOmega, "視野角を寄せるバネ角速度") = 8.0f;
    NS_FIELD(float, m_occlusionMargin, "遮った地形から離す距離") = 0.3f;
    NS_FIELD(int, m_reboundReturnFrames, "反動の後に戻すフレーム数") = 20;
    NS_FIELD(float, m_floorViewOrbitMax, "足元を映す回り込みの上限") = 10.0f;
    NS_FIELD(float, m_floorViewBottom, "足元を映す画面の位置") = 0.9f;
    NS_FIELD(float, m_floorViewOmega, "足元を映すバネ角速度") = 5.0f;
    float m_floorViewReturnOmega = 8.0f;
    NS_FIELD(float, m_floorViewProbe, "足元を探す距離") = 60.0f;
    NS_FIELD(float, m_floorViewStartSpeed, "足元を映し始める縦の速さ") = 8.0f;
    // カメラの前と反発方向の間の角度が、この 2 つの間にある反動だけ回す
    NS_BIND_FIELD(m_floorViewReturnOmega, "足元から戻すバネ角速度");
    NS_FIELD(float, m_reboundYawStartDegrees, "横の反動でカメラを回し始める角度") = 45.0f;
    NS_FIELD(float, m_reboundYawMaxDegrees, "横の反動でカメラを回す角度の上限") = 135.0f;
    NS_FIELD(float, m_reboundYawOmega, "横の反動でカメラを回すバネ角速度") = 8.0f;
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

