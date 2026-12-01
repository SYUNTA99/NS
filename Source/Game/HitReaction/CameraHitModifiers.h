#pragma once

#include "Game/HitReaction/ReboundActionItems.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/SubObjs/CameraModifier.h"
#include "NSlib/CoreObject/Reflection/Curve.h"

#include <memory>

namespace NS
{
    class CameraManager;
    class SceneActor;
}

namespace GL
{
    namespace Level
    {
        struct CameraZoomRoll
        {
            float zoom = 1.0f;
            float rollDegrees = 0.0f;
        };

        class CameraZoomRollModifier final : public NS::CameraModifier
        {
        public:
            //! info.delayFrames の後に倍率と傾きを適用して保ち、末尾の info.returnFrames で滑らかに元へ戻す
            [[nodiscard]] static std::unique_ptr<CameraZoomRollModifier> Create(const HitZoomRollInfo& info,
                                                                                int frames,
                                                                                float rollSign);

            [[nodiscard]] static const void* StaticKind() noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }
            [[nodiscard]] int Order() const noexcept override { return NS::k_CameraLensOrder; }

            void Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept override;
            [[nodiscard]] bool IsFinished() const noexcept override;

            [[nodiscard]] CameraZoomRoll Current() const noexcept;

        private:
            CameraZoomRollModifier() noexcept = default;

            [[nodiscard]] int ZoomFrame() const noexcept { return Frame() - m_delayFrames; }

            CameraZoomRoll m_full{};
            int m_holdFrames = 0;
            int m_returnFrames = 0;
            int m_delayFrames = 0;
        };

        //! 開始を 0 とした frame の、沈む向きのずれ
        [[nodiscard]] float CameraSinkPixelsAt(const HitCameraSinkInfo& info,
                                               int frames,
                                               int bounceStartFrame,
                                               int frame) noexcept;

        //! 射影後の画面を、衝突点への向きを映した画面の向きへずらす
        class CameraSinkModifier final : public NS::CameraModifier
        {
        public:
            [[nodiscard]] static std::unique_ptr<CameraSinkModifier> Create(const HitCameraSinkInfo& info,
                                                                            const NS::Vector3& towardContact,
                                                                            int frames);

            [[nodiscard]] static const void* StaticKind() noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }
            [[nodiscard]] int Order() const noexcept override { return NS::k_CameraShakeOrder; }

            void Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept override;
            [[nodiscard]] bool IsFinished() const noexcept override;
            [[nodiscard]] bool IsShake() const noexcept override { return true; }

            [[nodiscard]] float Pixels() const noexcept;

            void Release() noexcept { m_releasePending = true; }

        private:
            CameraSinkModifier() noexcept = default;
            void OnUpdate() noexcept override;

            HitCameraSinkInfo m_info{};
            NS::Vector3 m_towardContact{};
            int m_frames = 0;
            int m_bounceStartFrame = 0;
            bool m_releasePending = false;
        };

        class CameraStrainModifier final : public NS::CameraModifier
        {
        public:
            //! 非有限値・peakZoom が 0 以下・onsetStrain が 0〜1 の外・deepenFrames < 1・負の delayFrames や holdFrames やrestoreFrames・frames <= 0・springPeriodFrames が負か 1〜6・springDamping が 0〜1 の外の場合は nullptr を返す
            [[nodiscard]] static std::unique_ptr<CameraStrainModifier> Create(const HitCameraStrainInfo& info,
                                                                              const NS::Vector3& towardContact,
                                                                              int frames);

            [[nodiscard]] static const void* StaticKind() noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }
            [[nodiscard]] int Order() const noexcept override { return NS::k_CameraShakeOrder; }

            void Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept override;
            [[nodiscard]] bool IsFinished() const noexcept override;

            [[nodiscard]] float Strain() const noexcept { return StrainAt(Frame()); }

            [[nodiscard]] float BodyOffset() const noexcept;

            void RushToPeak(int frames) noexcept;

            void Release(const HitCameraStrainReleaseInfo& info, int frames) noexcept;

        private:
            enum class Segment
            {
                Deepen,
                Rush,
                Release,
            };

            CameraStrainModifier() noexcept = default;
            void OnUpdate() noexcept override;
            void SwitchSegment() noexcept;

            [[nodiscard]] float StrainAt(int frame) const noexcept;
            [[nodiscard]] float ReleasedStrainAt(int elapsed) const noexcept;
            [[nodiscard]] bool IsStrainOver() const noexcept;

            HitCameraStrainInfo m_info{};
            NS::Vector3 m_towardContact{};
            int m_frames = 0;
            Segment m_segment = Segment::Deepen;
            int m_segmentStartFrame = 0;
            float m_segmentFrom = 0.0f;
            int m_rushFrames = 0;
            HitCameraStrainReleaseInfo m_release{};
            int m_releaseFrames = 0;
            bool m_rushPending = false;
            bool m_releasePending = false;
            float m_bodyOffset = 0.0f;
            float m_bodyVelocity = 0.0f;
        };

        class CameraNudgeModifier final : public NS::CameraModifier
        {
        public:
            [[nodiscard]] static std::unique_ptr<CameraNudgeModifier> Create(const NS::Vector3& direction,
                                                                             const NS::Curve& distance,
                                                                             int frames,
                                                                             bool onScreen,
                                                                             float minScreenShare);

            [[nodiscard]] static const void* KindFor(bool onScreen) noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return KindFor(m_onScreen); }
            [[nodiscard]] int Order() const noexcept override { return NS::k_CameraShakeOrder; }

            void Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept override;
            [[nodiscard]] bool IsFinished() const noexcept override;
            [[nodiscard]] bool IsShake() const noexcept override { return true; }

            [[nodiscard]] float Distance() const noexcept;

        private:
            CameraNudgeModifier() noexcept = default;

            NS::Vector3 m_direction{};
            NS::Curve m_distance{};
            int m_frames = 0;
            bool m_onScreen = false;
            float m_minScreenShare = 0.0f;
        };

        bool StartCameraZoomRoll(NS::CameraManager& cameras,
                                 const NS::SceneActor* requester,
                                 const HitZoomRollInfo& info,
                                 const NS::Vector3& rollDirection,
                                 int frames);

        [[nodiscard]] CameraZoomRoll CurrentCameraZoomRoll(const NS::CameraManager& cameras) noexcept;

        void ReleaseCameraSink(NS::CameraManager& cameras, const NS::SceneActor* requester) noexcept;

        void RushCameraStrainToPeak(NS::CameraManager& cameras, const NS::SceneActor* requester, int frames) noexcept;

        //! requester が頼んだ歪みを、frames フレームで戻して終える
        void ReleaseCameraStrain(NS::CameraManager& cameras,
                                 const NS::SceneActor* requester,
                                 const HitCameraStrainReleaseInfo& info,
                                 int frames) noexcept;
    }
}
