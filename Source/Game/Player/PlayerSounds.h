#pragma once

#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"

#include <limits>

namespace NS
{
    class IGetAudio;
} // namespace NS

namespace GL
{
    namespace Player
    {
        //! @brief 自機がどの出来事でどの音を鳴らすかを持つ部品
        //! @details 着地は出来事の受け手が頼み、閃光と同じ VisualStep の Update で鳴らす。跳ぶ音は自機の動作 Jump
        //! の項目が鳴らす。
        //!          ゴールはその場で鳴らす。知らせが毎フレーム届くため。 反動もその場で鳴らす。1 回の衝突に 1
        //!          回だけ呼ばれ、間引く物が無いため。死ぬ時の音は自機が持たず、落下死の範囲が鳴らす
        class PlayerSounds : public NS::Object
        {
        public:
            //! 音の欄は、作る時に既定の道の素材を AssetManager::Get() から引く
            PlayerSounds();

            //! 足場を離れたフレーム・跳んだフレーム・エアダッシュを始めたフレームに呼ぶ。次の着地の音を鳴らせるようにする
            void AllowLand() noexcept;

            //! 着いたフレームに呼ぶ。Reset の後、まだ足場を離れていなければ頼まない。
            //! 前に着地の音を鳴らしてから、着地の音の最短の間隔の秒が経っていなければ頼まない
            void RequestLand() noexcept;

            //! 頼まれた音を鳴らし、頼みを消す。dt は前の Update からの実際の秒 (アクターの時間の速さを掛けない)
            void Update(const NS::IGetAudio* audio, float dt);

            void PlayGoal(const NS::IGetAudio* audio) const;

            //! 地形の反動で飛び出すフレームに呼ぶ
            void PlayRebound(const NS::IGetAudio* audio) const;

            //! @brief 止めの間に押して飛び出すフレームに呼ぶ。連続の成功の数 chain の段階の音を鳴らす
            //! @details 当たったフレームの PlayRebound とは別に鳴らす。段階の欄に音が無ければ鳴らさない
            void PlayReboundSuccess(const NS::IGetAudio* audio, int chain) const;

            //! 連続の成功の数 chain の段階の音。3 回目より後は 3 回目の欄。成功が無ければ nullptr
            [[nodiscard]] const NS::Sound* ReboundSuccessSound(int chain) const noexcept;

            //! 頼みを捨て、次に足場を離れるまで着地の音を鳴らさない。やり直しとコースの開始の直後の着地で鳴らさないため
            void Reset() noexcept;

            //! 次の着地で着地の音を鳴らすか
            [[nodiscard]] bool IsLandAllowed() const noexcept { return m_landAllowed; }

            //! 次の Update で着地の音を鳴らすか
            [[nodiscard]] bool IsLandRequested() const noexcept { return m_landRequested; }

            NS_REFLECT_BEGIN(PlayerSounds, NS::Object)
            NS_FIELD(m_landSound, "着地の音")
            NS_FIELD(m_landVolume, "着地の音の音量", NS::FieldRange::Unit())
            NS_FIELD(m_landMinInterval, "着地の音の最短の間隔", NS::FieldRange::NonNegative())
            NS_FIELD(m_goalSound, "ゴールの音")
            NS_FIELD(m_goalVolume, "ゴールの音の音量", NS::FieldRange::Unit())
            NS_FIELD(m_reboundSound, "反動の音")
            NS_FIELD(m_reboundVolume, "反動の音の音量", NS::FieldRange::Unit())
            NS_FIELD(m_reboundSuccessSoundFirst, "連続の成功 1 回目の音")
            NS_FIELD(m_reboundSuccessSoundSecond, "連続の成功 2 回目の音")
            NS_FIELD(m_reboundSuccessSoundThird, "連続の成功 3 回目からの音")
            NS_FIELD(m_reboundSuccessVolume, "連続の成功の音の音量", NS::FieldRange::Unit())
            NS_REFLECT_END()

        private:
            NS::Sound* m_landSound = nullptr;
            float m_landVolume = 0.5f;
            float m_landMinInterval = 0.15f; // 着地の音を鳴らしてから、次を鳴らせるまでの秒
            NS::Sound* m_goalSound = nullptr;
            float m_goalVolume = 0.9f;
            NS::Sound* m_reboundSound = nullptr;
            float m_reboundVolume = 0.7f;
            // 止めの間に押して飛び出した時の音。連続の成功の段階ごとに別の素材を鳴らす
            NS::Sound* m_reboundSuccessSoundFirst = nullptr;
            NS::Sound* m_reboundSuccessSoundSecond = nullptr;
            NS::Sound* m_reboundSuccessSoundThird = nullptr;
            float m_reboundSuccessVolume = 0.7f;

            bool m_landRequested = false;
            bool m_landAllowed = false;                                      // Reset の後、足場を離れるまで偽
            float m_sinceLandSound = std::numeric_limits<float>::infinity(); // 前に着地の音を鳴らしてからの秒
        };
    } // namespace Player
} // namespace GL
