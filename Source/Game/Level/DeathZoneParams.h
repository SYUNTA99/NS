#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"

#include <algorithm>

class PlayerActor;

namespace NS
{
    class SceneActor;
}

namespace GL
{
    namespace Level
    {
        //! 自機を即死させる物が、その時に出す音とエフェクトと、やり直すまでの長さ
        class DeathZoneParams : public NS::Object
        {
        public:
            [[nodiscard]] const NS::Sound* EnterSound() const noexcept { return m_enterSound; }
            [[nodiscard]] float EnterVolume() const noexcept { return m_enterVolume; }
            [[nodiscard]] const NS::Effect* EnterEffect() const noexcept { return m_enterEffect; }
            [[nodiscard]] int RestartDelayFrames() const noexcept { return std::max(m_restartDelayFrames, 0); }

            void KillAndPlayEntry(const NS::SceneActor* owner, ::PlayerActor* player, const NS::Vector3& position) const;

            NS_REFLECT_BEGIN(DeathZoneParams, NS::Object)
            // 範囲ごとに違う物を出すので、シーンに置いた範囲でも替えられるフィールドにする
            NS_GLOBAL_FIELD(m_enterSound, "入った時の音")
            NS_GLOBAL_FIELD(m_enterVolume, "入った時の音の音量", NS::FieldRange::Unit())
            NS_GLOBAL_FIELD(m_enterEffect, "入った時のエフェクト")
            NS_GLOBAL_FIELD(m_restartDelayFrames, "やり直すまでのフレーム数")
            NS_REFLECT_END()

        private:
            NS::Sound* m_enterSound = nullptr;
            float m_enterVolume = 0.8f;
            NS::Effect* m_enterEffect = nullptr;
            int m_restartDelayFrames = 0;
        };
    }
}
