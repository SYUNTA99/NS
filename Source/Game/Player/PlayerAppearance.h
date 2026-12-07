#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"

//! 自機のモデルの向きと、歩き・走りのアニメーションの調整を持つサブオブジェクト。丸まる姿はモデルのクリップが描く
class PlayerAppearance : public NS::Object
{
public:
    //! モデルの前 (-Z) を direction の水平の向きへ向ける。水平の成分が無い時は直前の向きのまま
    void Face(NS::Model& model, const NS::Vector3& direction) const noexcept;

    //! renderer の描く倍率を補間なしで 1 へ戻す。やり直しとプレイの終わりで所有者が呼ぶ
    void ResetDrawScale(NS::Model* renderer) noexcept;

    [[nodiscard]] float RunBlendRatio() const noexcept { return m_runBlendRatio; }
    [[nodiscard]] float MinPlaybackSpeed() const noexcept { return m_minPlaybackSpeed; }

    NS_REFLECT_BEGIN(PlayerAppearance, NS::Object)
    NS_GROUP("歩きと走り")
    NS_FIELD(m_runBlendRatio, "走りへ移る速さの比")
    NS_FIELD(m_minPlaybackSpeed, "再生速度の下限")
    NS_REFLECT_END()

private:
    float m_runBlendRatio = 0.4f;
    float m_minPlaybackSpeed = 0.5f;
};
