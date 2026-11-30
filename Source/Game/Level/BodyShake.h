#pragma once

#include "Game/Level/ReboundActionItems.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/SubObjs/VirtualCamera.h"

#include <array>

namespace NS
{
    class SceneActor;
    class Model;
}

// 当たりで持ち主の描く形だけを動かす 3 つの見た目 (横揺れ・描く形の倍率・衝撃の震え) と、その計算
// 走る物 (ModelMotionRun) が毎フレーム持ち主の Model へ書く。根の位置と当たりは動かさない

namespace GL
{
    namespace Level
    {
        struct ModelMotionTarget
        {
            const NS::SceneActor* actor = nullptr;
            NS::Model* model = nullptr;
        };

        class ModelMotionRun
        {
        public:
            virtual ~ModelMotionRun() = default;
            [[nodiscard]] virtual bool OnUpdate(const ModelMotionTarget& target) = 0;
            virtual void Scale(float scale) noexcept = 0;
            virtual void Stop(const ModelMotionTarget& target) noexcept = 0;
            [[nodiscard]] virtual const void* Kind() const noexcept = 0;
        };
        //! 横揺れの、frame フレーム目の振れ幅の包みを返す
        //! 振れ幅 × (1 − frame ÷ length)。BodyShakeRun::OffsetAt の大きさはこれを超えない
        //! @param[in] frame 揺れの何フレーム目か。始まりのフレームが 1
        //! @param[in] length 揺れのフレーム数。0 以下は揺らさない
        //! @return 包み。frame が 1 より前か length 以降は 0
        [[nodiscard]] float BodyShakeReach(int frame, int length, float amplitude) noexcept;

        //! 1 フレームの震え。Model の描く値 (Model::SetDrawValues) の 4 つの Vector4 に並べ、Shaders/Game/SurfaceHooks.hlsli が読む
        //! 並びは [contactOffset, amplitude] [right, elapsedFrames] [up, framesPerMeter] [ringFrames, 0, 0, 0]
        struct BodyTremor
        {
            NS::Vector3 contactOffset{}; // 根の位置からの衝突点のずれ (m)
            float amplitude = 0.0f;      // 振れ幅 (m)。0 なら震えない
            NS::Vector3 right{};         // 画面の右の世界の長さ 1 の向き
            float elapsedFrames = 0.0f;  // 震え始めからの経過フレーム数
            NS::Vector3 up{};            // 画面の上の世界の長さ 1 の向き
            float framesPerMeter = 0.0f; // 衝突点から 1 m 離れるごとに遅れて震え始めるフレーム数
            float ringFrames = 0.0f;     // 1 か所が震えるフレーム数。0 以下なら震えない

            //! Model::SetDrawValues へ渡す並びにする
            [[nodiscard]] std::array<NS::Vector4, 4> DrawValues() const noexcept;
            //! DrawValues の並びから読み戻す
            [[nodiscard]] static BodyTremor FromDrawValues(const std::array<NS::Vector4, 4>& values) noexcept;
            //! 全部の欄が有限の場合 true。有限でない震えを描くと形が消える
            [[nodiscard]] bool IsFinite() const noexcept;
        };

        //! 横揺れを毎フレーム Model::SetDrawOffset へ書く。始めた後の最初の OnUpdate を 1 フレーム目に数え、
        //! 長さの次のフレームで 0 を書いて終わる
        class BodyShakeRun final : public ModelMotionRun
        {
        public:
            //! @param[in] info 横揺れの項目。左右を入れ替えるフレーム数と振れ幅のばらつきを読む
            //! @param[in] axis 揺らす世界の長さ 1 の向き
            //! @param[in] amplitudeMeters 最初の振れ幅 (m)
            //! @param[in] length 揺れのフレーム数
            //! @param[in] seed 振れ幅のばらつきの種
            //! @param[in] firstSign 1 フレーム目の向き。負なら −、ほかは +
            BodyShakeRun(const HitBodyShakeInfo& info,
                         const NS::Vector3& axis,
                         float amplitudeMeters,
                         int length,
                         NS::uint32 seed,
                         float firstSign) noexcept
                : m_info(info), m_axis(axis), m_amplitude(amplitudeMeters), m_length(length), m_seed(seed),
                  m_firstSign(firstSign)
            {
            }
            [[nodiscard]] bool OnUpdate(const ModelMotionTarget& owner) override;
            void Scale(float scale) noexcept override { m_amplitude *= scale; }
            void Stop(const ModelMotionTarget& owner) noexcept override;
            [[nodiscard]] static const void* StaticKind() noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }

            //! frame フレーム目の、描く形の世界のずれを返す。BodyShakeReach の範囲で弱め、同じ種とフレームでは同じ値
            //! @param[in] frame 揺れの何フレーム目か。始まりのフレームが 1
            //! @return ずれ。frame が 1 より前か長さ以降、長さが 0 以下で 0 ベクトル
            [[nodiscard]] NS::Vector3 OffsetAt(int frame) const noexcept;

        private:
            HitBodyShakeInfo m_info;
            NS::Vector3 m_axis;
            float m_amplitude = 0.0f;
            int m_length = 0;
            NS::uint32 m_seed = 0;
            float m_firstSign = 1.0f;
            int m_frame = 0; // 書いたフレーム。始まりが 1
        };

        //! 描く倍率の曲線を毎フレーム Model::SetDrawShapeScale へ書く。始めた後の最初の OnUpdate を 0 フレーム目に数え、
        //! 長さのフレームで元の倍率へ戻して終わる。振れ幅を持たないので Scale では弱めない
        class BodyShapeRun final : public ModelMotionRun
        {
        public:
            //! @param[in] info 描く形の項目。3 本の倍率の曲線を読む。点の無い曲線は 1
            //! @param[in] alongDirection 水平の長さ 1 の向き。0 ベクトルなら水平の倍率は掛けない
            //! @param[in] length 再生するフレーム数
            BodyShapeRun(const HitShapeInfo& info, const NS::Vector3& alongDirection, int length) noexcept
                : m_info(info), m_alongDirection(alongDirection), m_length(length)
            {
            }
            [[nodiscard]] bool OnUpdate(const ModelMotionTarget& owner) override;
            void Scale(float) noexcept override {}
            void Stop(const ModelMotionTarget& owner) noexcept override;
            [[nodiscard]] static const void* StaticKind() noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }

            //! frame フレーム目の世界の軸ごとの倍率を返す
            //! 水平の向きの成分の 2 乗で along と side を x と z に混ぜる。軸に沿う向きでは元の倍率のまま
            [[nodiscard]] NS::Vector3 ScaleAt(int frame) const noexcept;

        private:
            HitShapeInfo m_info;
            NS::Vector3 m_alongDirection;
            int m_length = 0;
            int m_frame = -1; // 書いたフレーム。始まりが 0
        };

        //! 震えを毎フレーム Model::SetDrawValues へ書く。始めた後の最初の OnUpdate を 0 フレーム目に数え、
        //! 振れ幅は持ち主のカメラの視点から根までの距離で決める。長さのフレームで振れ幅 0 を書いて終わる
        class BodyTremorRun final : public ModelMotionRun
        {
        public:
            //! @param[in] info 衝撃の震えの項目
            //! @param[in] contactOffset 衝突点の、根の位置からのずれ (m)。体と一緒に動く
            //! @param[in] length 震えのフレーム数。裏まで届くのは、項目のフレーム数と長さの半分の小さい方
            //! @param[in] bodyLength 衝突点から裏まで届く長さ (m)。0 以下なら全体が同時に震え始める
            BodyTremorRun(const HitBodyTremorInfo& info,
                          const NS::Vector3& contactOffset,
                          int length,
                          float bodyLength) noexcept;
            [[nodiscard]] bool OnUpdate(const ModelMotionTarget& owner) override;
            void Scale(float scale) noexcept override;
            void Stop(const ModelMotionTarget& owner) noexcept override;
            [[nodiscard]] static const void* StaticKind() noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }

        private:
            //! 描く震えを作る。正の振れ幅の割合をピクセルの欄より先に使う
            //! @param[in] elapsedFrames 始まりを 0 とする経過フレーム数
            //! @param[in] root 今の根の位置。ピクセルの振れ幅をカメラからの距離で m に直す
            //! @return 震え。経過が 0 より前か長さ以降、震える期間が無い時は振れ幅 0
            [[nodiscard]] BodyTremor MakeBodyTremor(int elapsedFrames,
                                                    const NS::Vector3& root,
                                                    const NS::CameraPose& pose) const noexcept;

            HitBodyTremorInfo m_info;
            NS::Vector3 m_contactOffset;
            int m_reachFrames = 0; // 衝突点から体の一番遠い所へ届くまでのフレーム数
            int m_length = 0;
            float m_bodyLength = 0.0f;
            int m_elapsed = -1; // 書いた経過フレーム。始まりが 0
        };
    } // namespace Level
} // namespace GL
