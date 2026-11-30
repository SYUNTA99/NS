#pragma once

#include "Game/Level/ReboundActionItems.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/SubObjs/CameraModifier.h"
#include "NSlib/CoreObject/Reflection/Curve.h"

#include <memory>

namespace NS
{
    class CameraManager;
    class SceneActor;
} // namespace NS

namespace GL
{
    namespace Level
    {
        struct CameraZoomRoll
        {
            float zoom = 1.0f;
            float rollDegrees = 0.0f; // 視線軸まわりの傾き (度、正は画面上端をカメラの右へ倒す向き)
        };

        //! 寄りと傾き。寄りは視野角、傾きは視線の軸まわりの上の向きで掛け、視線ベクトルは変えない
        class CameraZoomRollModifier final : public NS::CameraModifier
        {
        public:
            //! info.delayFrames の後に倍率と傾きを適用して保ち、末尾の info.returnFrames で滑らかに元へ戻す
            //! frames は保つフレーム数と戻すフレーム数の和。戻すフレーム数は 0〜frames に収める
            //! rollSign が負なら上端を左へ、それ以外は右へ倒す
            //! info.zoom か info.rollDegrees が有限でない・zoom が 0 以下・負の frames や delayFrames の場合は nullptr を返す
            [[nodiscard]] static std::unique_ptr<CameraZoomRollModifier> Create(const HitZoomRollInfo& info,
                                                                                int frames,
                                                                                float rollSign);

            [[nodiscard]] static const void* StaticKind() noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }
            [[nodiscard]] int Order() const noexcept override { return NS::k_CameraLensOrder; }

            void Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept override;
            [[nodiscard]] bool IsFinished() const noexcept override;

            //! 現在のフレームの寄りと傾き。完了後は zoom = 1, rollDegrees = 0
            [[nodiscard]] CameraZoomRoll Current() const noexcept;

        private:
            CameraZoomRollModifier() noexcept = default;

            [[nodiscard]] int ZoomFrame() const noexcept { return Frame() - m_delayFrames; }

            CameraZoomRoll m_full{};
            int m_holdFrames = 0;
            int m_returnFrames = 0;
            int m_delayFrames = 0;
        };

        //! 開始を 0 とした frame の、沈む向きのずれ (画素、沈む側が負)。frames は開始フレームを含む総フレーム数で、範囲外は 0
        //! 沈む・震える・底で保つの順に進み、bounceStartFrame から跳ね返る
        [[nodiscard]] float CameraSinkPixelsAt(const HitCameraSinkInfo& info,
                                               int frames,
                                               int bounceStartFrame,
                                               int frame) noexcept;

        //! 射影後の画面を、衝突点への向きを映した画面の向きへずらす。向きが決まらない時は下へずらす。
        //! カメラとの距離や入力方向には影響しない
        class CameraSinkModifier final : public NS::CameraModifier
        {
        public:
            //! towardContact は持ち主から衝突点へ向かう世界の向き。長さ 1 か、向きが無い時は 0
            //! frames は開始フレームを含む総フレーム数。跳ね返りは Release が来るまで始めず、来なければ底のまま終わる
            //! 非有限値・負の深さや振幅・frames <= 0・周期 < 1・overshootRatio が (0, 1) 外・画面の高さが正でない・
            //! minScreenShare が負の場合は nullptr を返す
            [[nodiscard]] static std::unique_ptr<CameraSinkModifier> Create(const HitCameraSinkInfo& info,
                                                                            const NS::Vector3& towardContact,
                                                                            int frames);

            [[nodiscard]] static const void* StaticKind() noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }
            [[nodiscard]] int Order() const noexcept override { return NS::k_CameraShakeOrder; }

            void Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept override;
            [[nodiscard]] bool IsFinished() const noexcept override;
            [[nodiscard]] bool IsShake() const noexcept override { return true; }

            //! 現在のフレームの、沈む向きのずれ (画素、沈む側が負)。完了後は 0
            [[nodiscard]] float Pixels() const noexcept;

            //! 次の OnUpdate のフレームから跳ね返りを開始する
            void Release() noexcept { m_releasePending = true; }

        private:
            CameraSinkModifier() noexcept = default;
            void OnUpdate() noexcept override;

            HitCameraSinkInfo m_info{};
            NS::Vector3 m_towardContact{};
            int m_frames = 0;
            int m_bounceStartFrame = 0; // 開始フレームを 0 とした、跳ね返りを始めるフレーム
            bool m_releasePending = false;
        };

        //! 衝突の歪み。歪みの量は 0 が元、1 が最大。積んでから delayFrames の間は 0 で、力が届いたフレームに
        //! onsetStrain になり、deepenFrames をかけて減速しながら 1 へ深まる (届いた直後が一番速い)。holdFrames の間
        //! 保ってから restoreFrames で 0 へ戻る
        //! 歪みの量を荷重にして、ばねで支えた体のずれで位置と注視点を衝突点の向きへ押し込み、沈めて、視線を上へ回す
        //! 画角と荷重の震えは歪みの量から出す。ばねを使わない設定では、体のずれは歪みの量と同じで、視線の向きは変えない
        //! 区間の切り替え (RushToPeak・Release) は次に進めたフレームから始まり、前のフレームに描いた量から続く
        //! ばねを使う時は、歪みの区間が終わった後も、体のずれと速さが収まるまで続ける
        class CameraStrainModifier final : public NS::CameraModifier
        {
        public:
            //! 非有限値・peakZoom が 0 以下・onsetStrain が 0〜1 の外・deepenFrames < 1・負の delayFrames や holdFrames や
            //! restoreFrames・frames <= 0・springPeriodFrames が負か 1〜6・springDamping が 0〜1 の外の場合は nullptr を返す
            //! towardContact は持ち主から衝突点へ向かう世界の向き。長さ 1 か、向きが無い時は 0 (押し込まず、画角だけを変える)
            //! frames は、戻す頼みが来ない時に終わるまでの、積んだフレームを含むフレーム数
            [[nodiscard]] static std::unique_ptr<CameraStrainModifier> Create(const HitCameraStrainInfo& info,
                                                                              const NS::Vector3& towardContact,
                                                                              int frames);

            [[nodiscard]] static const void* StaticKind() noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }
            [[nodiscard]] int Order() const noexcept override { return NS::k_CameraShakeOrder; }

            void Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept override;
            [[nodiscard]] bool IsFinished() const noexcept override;

            //! 現在のフレームの歪みの量。行き過ぎる戻しの間は負にもなる。完了後は 0
            [[nodiscard]] float Strain() const noexcept { return StrainAt(Frame()); }

            //! 現在のフレームの体のずれ。歪みの量をばねで追った値で、行き過ぎて 1 を越える事も、負になる事もある
            //! ばねを使わない設定では歪みの量と同じ
            [[nodiscard]] float BodyOffset() const noexcept;

            //! 次に進めたフレームから、その時の量から frames フレームで 1 へ進めて保つ。frames が 1 未満は 1
            void RushToPeak(int frames) noexcept;

            //! 次に進めたフレームから、その時の量から frames フレームで 0 へ戻して終える。frames が 1 未満は 1
            //! info の overshootRatio が 0 より大きく 1 未満で periodFrames が 1 以上なら、0 を越えて逆へ
            //! overshootRatio だけ出る減衰振動で戻す。それ以外は行き過ぎずに滑らかに戻す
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
            //! 頼まれていた区間の切り替えを始める
            void SwitchSegment() noexcept;

            [[nodiscard]] float StrainAt(int frame) const noexcept;
            [[nodiscard]] float ReleasedStrainAt(int elapsed) const noexcept;
            //! 歪みの区間 (長さか、戻しのフレーム数) を過ぎたか
            [[nodiscard]] bool IsStrainOver() const noexcept;

            HitCameraStrainInfo m_info{};
            NS::Vector3 m_towardContact{};
            int m_frames = 0;
            Segment m_segment = Segment::Deepen;
            int m_segmentStartFrame = 0; // 区間の量が m_segmentFrom だったフレーム
            float m_segmentFrom = 0.0f;
            int m_rushFrames = 0;
            HitCameraStrainReleaseInfo m_release{};
            int m_releaseFrames = 0;
            bool m_rushPending = false;
            bool m_releasePending = false;
            float m_bodyOffset = 0.0f;   // ばねで支えた体のずれ。書くのは OnUpdate だけ
            float m_bodyVelocity = 0.0f; // 体のずれの 1 フレームの進み。書くのは OnUpdate だけ
        };

        //! 位置と注視点を同じだけずらす。画面射影時の方向成分が微小なら動かさない
        //! 世界方向と画面方向は併用でき、同じ方式の再指定は前の効果を置き換える
        class CameraNudgeModifier final : public NS::CameraModifier
        {
        public:
            //! direction はずらす世界の向き (長さ 1)。distance は開始フレームを 0 とした移動距離 (m、負は逆の向き)
            //! frames は開始フレームを含む総フレーム数。onScreen が真なら、カメラの右と上の面へ写した向きへずらす
            //! onScreen の時、画面へ写した向きの長さが minScreenShare 以下なら動かさない。向きが画面の奥をほぼ真っすぐ
            //! 指していて、画面の上の向きが決まらないため
            //! 非有限値・direction が単位長でない・frames <= 0・onScreen で minScreenShare が正でない場合は nullptr を返す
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

            //! 現在のフレームの移動距離 (m)。完了後は 0
            [[nodiscard]] float Distance() const noexcept;

        private:
            CameraNudgeModifier() noexcept = default;

            NS::Vector3 m_direction{};
            NS::Curve m_distance{};
            int m_frames = 0;
            bool m_onScreen = false;
            float m_minScreenShare = 0.0f;
        };

        //! 寄りと傾きを始める。傾きの向きは、始めた時のカメラの右と rollDirection の内積が負なら上端を左へ、
        //! それ以外は右へ倒す。requester を頼んだ物にし、戻しの途中なら新しい倍率と傾きから始め直す
        //! rollDirection は画面の上端を倒す側を決める世界の向き。frames は保つフレーム数と戻すフレーム数の和
        //! @return 始めた場合 true。設定が壊れている場合は false
        bool StartCameraZoomRoll(NS::CameraManager& cameras,
                                 const NS::SceneActor* requester,
                                 const HitZoomRollInfo& info,
                                 const NS::Vector3& rollDirection,
                                 int frames);

        //! 今のフレームの寄りと傾き。始めていない時と戻し終えた後は倍率 1・傾き 0
        [[nodiscard]] CameraZoomRoll CurrentCameraZoomRoll(const NS::CameraManager& cameras) noexcept;

        //! requester が頼んだ沈む揺れを跳ね返す。沈みが無ければ何もしない。跳ね返りは次に進めたフレームから始まる
        void ReleaseCameraSink(NS::CameraManager& cameras, const NS::SceneActor* requester) noexcept;

        //! requester が頼んだ歪みを、frames フレームで最大まで進める。歪みが無ければ何もしない
        void RushCameraStrainToPeak(NS::CameraManager& cameras, const NS::SceneActor* requester, int frames) noexcept;

        //! requester が頼んだ歪みを、frames フレームで戻して終える。歪みが無ければ何もしない
        void ReleaseCameraStrain(NS::CameraManager& cameras,
                                 const NS::SceneActor* requester,
                                 const HitCameraStrainReleaseInfo& info,
                                 int frames) noexcept;
    } // namespace Level
} // namespace GL
