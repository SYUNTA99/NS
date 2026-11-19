#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/ClassObjs/CameraModifier.h"
#include "NSlib/CoreObject/Reflection/Curve.h"

#include <memory>

namespace NS
{
    class CameraManager;
    class IGetCamera;
} // namespace NS

namespace GL
{
    namespace Level
    {
        //! delayFrames の後に倍率と傾きを適用し、holdFrames の間保ち、returnFrames で滑らかに元へ戻す
        struct CameraZoomRollDesc
        {
            float zoom = 1.0f;                           // 1 で等倍。1 未満は画角を広げて引く
            float rollDegrees = 0.0f;                    // 視線軸まわりの傾き (度)
            NS::Vector3 rollDirection{1.0f, 0.0f, 0.0f}; // 画面上端を倒す側を決める世界方向
            int holdFrames = 0;                          // 開始フレームを含む保持フレーム数
            int returnFrames = 0;
            int delayFrames = 0;
        };

        struct CameraZoomRoll
        {
            float zoom = 1.0f;
            float rollDegrees = 0.0f; // 視線軸まわりの傾き (度、正は画面上端をカメラの右へ倒す向き)
        };

        //! 寄りと傾き。寄りは視野角、傾きは視線の軸まわりの上の向きで掛け、視線ベクトルは変えない
        class CameraZoomRollModifier final : public NS::CameraModifier
        {
        public:
            //! rollSign が負なら上端を左へ、それ以外は右へ倒す
            //! 非有限値・zoom が 0 以下・負のフレーム数の場合は nullptr を返す
            [[nodiscard]] static std::unique_ptr<CameraZoomRollModifier> Create(const CameraZoomRollDesc& desc,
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

        //! 沈む・震える・保持・跳ね返りの縦揺れ。既定の 0 は設定の無い値で、当たりの項目 (HitCameraSinkInfo) が全部書く。高さ referenceHeightPixels の画面の画素で、下が負
        struct CameraSinkDesc
        {
            float bottomPixels = 0.0f;   // 底の深さ (画素、0 以上)
            int sinkFrames = 0;          // 開始フレームを含む底到達までのフレーム数。1 以上
            float tremblePixels = 0.0f;  // 震えの初期振幅 (画素)
            int trembleFrames = 0;
            int tremblePeriodFrames = 0; // 震え 1 往復のフレーム数。1 以上
            int bounceStartFrame = 0;    // 開始フレームを 0 とした跳ね返り開始フレーム
            float overshootRatio = 0.0f; // 底の深さに対する上方向オーバーシュート比 (0 より大きく 1 未満)
            int bouncePeriodFrames = 0;  // 跳ね返り 1 往復のフレーム数。1 以上
            int frames = 0;              // 開始フレームを含む総フレーム数
            //! 画素を測る画面の高さ。画面の座標 (縦 -1〜1) へ直す時の割る数で、解像度が違っても同じ割合だけ動く。正の数
            float referenceHeightPixels = 0.0f;
            //! 持ち主から衝突点へ向かう世界の向き。長さ 1 か、向きが無い時は 0。カメラの右と上へ映した画面の向きへ沈める
            NS::Vector3 towardContact{};
            //! towardContact を画面へ映した長さがこれ以下なら、画面の下へ沈める。向きがほぼ画面の奥を指す時と、
            //! 向きが無い時に当たる。0 以上
            float minScreenShare = 0.0f;
        };

        //! 開始を 0 とした frame の、沈む向きのずれ (画素、沈む側が負)。範囲外は 0
        [[nodiscard]] float CameraSinkPixelsAt(const CameraSinkDesc& desc, int frame) noexcept;

        //! 射影後の画面を、衝突点への向きを映した画面の向きへずらす。向きが決まらない時は下へずらす。
        //! カメラとの距離や入力方向には影響しない
        class CameraSinkModifier final : public NS::CameraModifier
        {
        public:
            //! 非有限値・負の深さや振幅・frames <= 0・周期 < 1・overshootRatio が (0, 1) 外・画面の高さが正でない・
            //! minScreenShare が負の場合は nullptr を返す
            [[nodiscard]] static std::unique_ptr<CameraSinkModifier> Create(const CameraSinkDesc& desc);

            [[nodiscard]] static const void* StaticKind() noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }
            [[nodiscard]] int Order() const noexcept override { return NS::k_CameraShakeOrder; }

            void Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept override;
            [[nodiscard]] bool IsFinished() const noexcept override;
            [[nodiscard]] bool IsShake() const noexcept override { return true; }

            //! 現在のフレームの、沈む向きのずれ (画素、沈む側が負)。完了後は 0
            [[nodiscard]] float Pixels() const noexcept;

            //! 次の Advance フレームから跳ね返りを開始する (設定の bounceStartFrame より遅くはしない)
            void Release() noexcept { m_releasePending = true; }

        private:
            CameraSinkModifier() noexcept = default;
            void Advance() noexcept override;

            CameraSinkDesc m_desc{};
            bool m_releasePending = false;
        };

        //! 衝突の歪み。歪みの量は 0 が元、1 が最大。積んでから delayFrames の間は 0 で、力が届いたフレームに
        //! onsetStrain になり、deepenFrames をかけて減速しながら 1 へ深まる (届いた直後が一番速い)。holdFrames の間
        //! 保ってから restoreFrames で 0 へ戻る。既定の 0 は設定の無い値で、当たりの項目が全部書く
        struct CameraStrainDesc
        {
            //! 持ち主から衝突点へ向かう世界の向き。長さ 1 か、向きが無い時は 0 (押し込まず、画角だけを変える)
            NS::Vector3 towardContact{};
            //! 量が 1 の時に、位置と注視点を towardContact へずらす距離 (m)。負は衝突点から離れる向き
            float pushMeters = 0.0f;
            float peakZoom = 0.0f;    // 量が 1 の時の寄りの倍率。1 未満は画角を広げる。正の数
            int delayFrames = 0;      // 積んでから力が届くまでのフレーム数。この間の量は 0。0 以上
            float onsetStrain = 0.0f; // 力が届いたフレームの量 (0〜1)
            int deepenFrames = 0;     // onsetStrain から 1 へ深まるフレーム数。1 以上
            int holdFrames = 0;       // 1 に届いた後、自分で戻り始めるまで保つフレーム数。0 以上
            //! 保った後に 0 へ戻るフレーム数。0 なら自分では戻らず、戻す頼みが来るまで 1 を保つ。0 以上
            int restoreFrames = 0;
            int frames = 0;           // 戻す頼みが来ない時に終わるまでの、積んだフレームを含むフレーム数
            //! 体を支えるばねの 1 往復のフレーム数。0 ならばねを使わず、体のずれを歪みの量と同じにする
            //! 1 フレームずつ進める式が発散しないよう、0 でなければ 2π より大きい事
            int springPeriodFrames = 0;
            float springDamping = 0.0f; // ばねの減衰比 (0〜1)。小さいほど行き過ぎて押し返す
            float sinkMeters = 0.0f;    // 体のずれが 1 の時に、位置と注視点を上の軸の逆へ下げる距離 (m)
            float tiltDegrees = 0.0f;   // 体のずれが 1 の時に、視線を上へ回す角度 (度)
            //! 歪みの量 (荷重) が 1 の時に、視線を縦に震わせる振れ幅 (度)。荷重が抜けると震えも消える
            float tremorDegrees = 0.0f;
            int tremorPeriodFrames = 0; // 荷重の震えの 1 往復のフレーム数。1 未満なら震わせない
        };

        //! 歪みの戻し方。overshootRatio が 0 より大きく 1 未満で periodFrames が 1 以上なら、0 を越えて逆へ
        //! overshootRatio だけ出る減衰振動で戻す。それ以外は行き過ぎずに滑らかに戻す
        struct CameraStrainReleaseDesc
        {
            float overshootRatio = 0.0f; // 戻し始めの量に対する、逆の側へ出る量の割合
            int periodFrames = 0;        // 減衰振動の 1 往復のフレーム数
            int frames = 0;              // 戻し終えるまでのフレーム数。1 未満は 1
        };

        //! 歪みの量を荷重にして、ばねで支えた体のずれで位置と注視点を衝突点の向きへ押し込み、沈めて、視線を上へ回す
        //! 画角と荷重の震えは歪みの量から出す。ばねを使わない設定では、体のずれは歪みの量と同じで、視線の向きは変えない
        //! 区間の切り替え (RushToPeak・Release) は次に進めたフレームから始まり、前のフレームに描いた量から続く
        //! ばねを使う時は、歪みの区間が終わった後も、体のずれと速さが収まるまで続ける
        class CameraStrainModifier final : public NS::CameraModifier
        {
        public:
            //! 非有限値・peakZoom が 0 以下・onsetStrain が 0〜1 の外・deepenFrames < 1・負の delayFrames や holdFrames や
            //! restoreFrames・frames <= 0・springPeriodFrames が負か 1〜6・springDamping が 0〜1 の外の場合は nullptr を返す
            [[nodiscard]] static std::unique_ptr<CameraStrainModifier> Create(const CameraStrainDesc& desc);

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

            //! 次に進めたフレームから、その時の量から 0 へ戻して終える
            void Release(const CameraStrainReleaseDesc& release) noexcept;

        private:
            enum class Segment
            {
                Deepen,
                Rush,
                Release,
            };

            CameraStrainModifier() noexcept = default;
            void Advance() noexcept override;
            //! 頼まれていた区間の切り替えを始める
            void SwitchSegment() noexcept;

            [[nodiscard]] float StrainAt(int frame) const noexcept;
            [[nodiscard]] float ReleasedStrainAt(int elapsed) const noexcept;
            //! 歪みの区間 (長さか、戻しのフレーム数) を過ぎたか
            [[nodiscard]] bool IsStrainOver() const noexcept;

            CameraStrainDesc m_desc{};
            Segment m_segment = Segment::Deepen;
            int m_segmentStartFrame = 0; // 区間の量が m_segmentFrom だったフレーム
            float m_segmentFrom = 0.0f;
            int m_rushFrames = 0;
            CameraStrainReleaseDesc m_release{};
            bool m_rushPending = false;
            bool m_releasePending = false;
            float m_bodyOffset = 0.0f;   // ばねで支えた体のずれ。書くのは Advance だけ
            float m_bodyVelocity = 0.0f; // 体のずれの 1 フレームの進み。書くのは Advance だけ
        };

        //!位置と注視点を同じだけずらす設定
        struct CameraNudgeDesc
        {
            NS::Vector3 direction{}; // ずらす世界方向 (単位ベクトル)
            NS::Curve distance{};    // 開始フレームを 0 とした移動距離 (m、負は逆方向)
            int frames = 0;          // 開始フレームを含む総フレーム数
            bool onScreen = false;   // true ならカメラの右・上平面へ射影した方向へずらす
            //! onScreen の時、画面へ写した向きの長さがこれ以下なら動かさない。向きが画面の奥をほぼ真っすぐ指していて、
            //! 画面の上の向きが決まらないため
            float minScreenShare = 0.0f;
        };

        //! 位置と注視点を同じだけずらす。画面射影時の方向成分が微小なら動かさない
        //! 世界方向と画面方向は併用でき、同じ方式の再指定は前の効果を置き換える
        class CameraNudgeModifier final : public NS::CameraModifier
        {
        public:
            //! 非有限値・direction が単位長でない・frames <= 0・onScreen で minScreenShare が正でない場合は nullptr を返す
            [[nodiscard]] static std::unique_ptr<CameraNudgeModifier> Create(const CameraNudgeDesc& desc);

            [[nodiscard]] static const void* KindFor(bool onScreen) noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return KindFor(m_desc.onScreen); }
            [[nodiscard]] int Order() const noexcept override { return NS::k_CameraShakeOrder; }

            void Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept override;
            [[nodiscard]] bool IsFinished() const noexcept override;
            [[nodiscard]] bool IsShake() const noexcept override { return true; }

            [[nodiscard]] const CameraNudgeDesc& Desc() const noexcept { return m_desc; }

            //! 現在のフレームの移動距離 (m)。完了後は 0
            [[nodiscard]] float Distance() const noexcept;

        private:
            CameraNudgeModifier() noexcept = default;

            CameraNudgeDesc m_desc{};
        };

        //! 寄りと傾きを始める。傾きの向きは、始めた時のカメラの右と rollDirection の内積が負なら上端を左へ、
        //! それ以外は右へ倒す。user を頼んだ物にし、戻しの途中なら新しい倍率と傾きから始め直す
        //! @return 始めた場合 true。カメラの管理役が無いか、設定が壊れている場合は false
        bool StartCameraZoomRoll(const NS::IGetCamera* user, const CameraZoomRollDesc& desc);

        //! 今のフレームの寄りと傾き。始めていない時と戻し終えた後は倍率 1・傾き 0
        [[nodiscard]] CameraZoomRoll CurrentCameraZoomRoll(const NS::CameraManager& cameras) noexcept;

        //! user が頼んだ沈む揺れを跳ね返す。沈みが無ければ何もしない。跳ね返りは次に進めたフレームから始まる
        void ReleaseCameraSink(const NS::IGetCamera* user) noexcept;

        //! user が頼んだ歪みを、frames フレームで最大まで進める。歪みが無ければ何もしない
        void RushCameraStrainToPeak(const NS::IGetCamera* user, int frames) noexcept;

        //! user が頼んだ歪みを戻して終える。歪みが無ければ何もしない
        void ReleaseCameraStrain(const NS::IGetCamera* user, const CameraStrainReleaseDesc& release) noexcept;
    } // namespace Level
} // namespace GL
