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

//! 自機を即死させる物が、その時に出す音とエフェクトと、やり直すまでの長さ
class DeathZoneParams : public NS::Object
{
public:
    [[nodiscard]] const NS::Sound* EnterSound() const noexcept { return m_enterSound; }
    [[nodiscard]] float EnterVolume() const noexcept { return m_enterVolume; }
    [[nodiscard]] const NS::Effect* EnterEffect() const noexcept { return m_enterEffect; }
    [[nodiscard]] int RestartDelayFrames() const noexcept { return std::max(m_restartDelayFrames, 0); }

    void KillAndPlayEntry(NS::SceneActor* owner, ::PlayerActor* player, const NS::Vector3& position) const;

    NS_REFLECT_CLASS(DeathZoneParams, NS::Object)

private:
    // 範囲ごとに違う物を出すので、シーンに置いた範囲でも替えられるフィールドにする
    NS_GLOBAL("入った時の音", m_enterSound);
    NS::Sound* m_enterSound = nullptr;
    NS_GLOBAL("入った時の音の音量", m_enterVolume, NS::FieldRange::Unit());
    float m_enterVolume = 0.8f;
    NS_GLOBAL("入った時のエフェクト", m_enterEffect);
    NS::Effect* m_enterEffect = nullptr;
    NS_GLOBAL("やり直すまでのフレーム数", m_restartDelayFrames);
    int m_restartDelayFrames = 0;
};
