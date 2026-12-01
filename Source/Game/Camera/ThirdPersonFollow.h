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

namespace GL
{
    namespace Level
    {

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

            void SetInitialPoseFromCameraPosition(const NS::Vector3& cameraPosition) noexcept;

            void OnUpdate(const NS::Phys::PhysicsSystem& physics) override;

            //! alpha で補間した target を追う最終姿勢を返す
            [[nodiscard]] NS::CameraPose EvaluatePose(float alpha) const noexcept override;

            NS_REFLECT_BEGIN(ThirdPersonFollow, NS::VirtualCamera)
            NS_FIELD(m_targetRef, "追従対象")
            NS_FIELD(m_initialYaw, "初期ヨー")
            NS_PROTECTED_FIELD(m_initialPitch, "初期ピッチ")
            NS_FIELD(m_springOmega, "バネ角速度")
            NS_PROTECTED_FIELD(m_idleDistance, "待機時距離")
            NS_PROTECTED_FIELD(m_runDistance, "走行時距離")
            NS_FIELD(m_jumpDistance, "ジャンプ時距離")
            NS_FIELD(m_runSpeedThreshold, "走り判定速度")
            NS_FIELD(m_headHeight, "頭の高さ")
            NS_FIELD(m_sensX, "感度 X")
            NS_FIELD(m_sensY, "感度 Y")
            NS_FIELD(m_stickSensX, "スティック感度 X")
            NS_FIELD(m_stickSensY, "スティック感度 Y")
            NS_FIELD(m_invertX, "反転 X")
            NS_FIELD(m_invertY, "反転 Y")
            NS_FIELD(m_pitchMin, "ピッチ下限")
            NS_FIELD(m_pitchMax, "ピッチ上限")
            NS_FIELD(m_reboundFollowOmega, "反動の間の横と前後のバネ角速度")
            NS_FIELD(m_reboundMaxLag, "反動の間の横と前後の遅れの上限")
            NS_FIELD(m_reboundTowardCameraMaxLag, "カメラへ向かう遅れの上限")
            NS_FIELD(m_reboundScreenBand, "反動の間の上下の帯")
            NS_FIELD(m_reboundBandLean, "反動の縦の向きで帯をずらす割合")
            NS_FIELD(m_widenDegrees, "速い間に広げる視野角")
            NS_FIELD(m_widenOmega, "視野角を寄せるバネ角速度")
            NS_FIELD(m_occlusionMargin, "遮った地形から離す距離")
            NS_FIELD(m_reboundReturnFrames, "反動の後に戻すフレーム数")
            NS_FIELD(m_floorViewOrbitMax, "足元を映す回り込みの上限")
            NS_FIELD(m_floorViewBottom, "足元を映す画面の位置")
            NS_FIELD(m_floorViewOmega, "足元を映すバネ角速度")
            NS_FIELD(m_floorViewProbe, "足元を探す距離")
            NS_FIELD(m_floorViewStartSpeed, "足元を映し始める縦の速さ")
            NS_FIELD(m_floorViewReturnOmega, "足元から戻すバネ角速度")
            NS_FIELD(m_reboundYawStartDegrees, "横の反動でカメラを回し始める角度")
            NS_FIELD(m_reboundYawMaxDegrees, "横の反動でカメラを回す角度の上限")
            NS_FIELD(m_reboundYawOmega, "横の反動でカメラを回すバネ角速度")
            NS_PROTECTED_ACCESSOR(float, "ファークリップ", FarPlane(), SetFarPlane)
            NS_ACCESSOR(int, "優先度", VcamPriority(), SetVcamPriority)
            NS_REFLECT_END()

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

            float m_initialYaw = 0.0f;
            float m_initialPitch = -0.2618f;

            float m_distance = 6.0f;
            float m_springOmega = 6.0f;

            float m_idleDistance = 5.0f;
            float m_runDistance = 6.0f;
            float m_jumpDistance = 7.0f;
            float m_runSpeedThreshold = 4.0f;

            float m_headHeight = 1.2f;

            float m_sensX = 0.0030f;
            float m_sensY = 0.0030f;
            float m_stickSensX = 2.0f;
            float m_stickSensY = 1.5f;
            bool m_invertX = false;
            bool m_invertY = false;

            float m_pitchMin = -1.396f;
            float m_pitchMax = -0.0873f;

            float m_reboundFollowOmega = 4.0f;
            float m_reboundMaxLag = 1.5f;
            // 反動でカメラへ向かう間に、注視点が自機より奥へ遅れてよい上限
            float m_reboundTowardCameraMaxLag = 0.5f;
            float m_reboundScreenBand = 0.5f;
            float m_reboundBandLean = 0.3f;
            float m_widenDegrees = 8.0f;
            float m_widenOmega = 8.0f;
            float m_occlusionMargin = 0.3f;
            int m_reboundReturnFrames = 20;
            float m_floorViewOrbitMax = 10.0f;
            float m_floorViewBottom = 0.9f;
            float m_floorViewOmega = 5.0f;
            float m_floorViewReturnOmega = 8.0f;
            float m_floorViewProbe = 60.0f;
            float m_floorViewStartSpeed = 8.0f;
            // カメラの前と反発方向の間の角度が、この 2 つの間にある反動だけ回す
            float m_reboundYawStartDegrees = 45.0f;
            float m_reboundYawMaxDegrees = 135.0f;
            float m_reboundYawOmega = 8.0f;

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

    }
}
