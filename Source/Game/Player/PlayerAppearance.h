#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"

#include "NSlib/Core/Types.h"
#include <string>

namespace GL
{
    namespace Player
    {
        struct PlayerMotion;

        //! 自機の立ち姿・玉と、描画時の回転・変形を管理するサブオブジェクト
        class PlayerAppearance : public NS::Object
        {
        public:
            PlayerAppearance();

            void Curl(NS::Model* renderer) noexcept;
            void Uncurl(NS::Model* renderer) noexcept;

            void Update(NS::Model* renderer, float dt, const PlayerMotion& motion);

            //! renderer の描く倍率を補間なしでへ戻すやり直しとプレイの終わりで所有者が呼ぶ
            void ResetDrawScale(NS::Model* renderer) noexcept;

            //! 直前の Update で玉が回った角度を度で返す
            [[nodiscard]] float SpinDegreesThisFrame() const noexcept { return m_spinDegreesThisFrame; }
            [[nodiscard]] NS::Vector3 SpinAxis() const noexcept { return m_spinAxis; }

            [[nodiscard]] float RunBlendRatio() const noexcept { return m_runBlendRatio; }
            [[nodiscard]] float MinPlaybackSpeed() const noexcept { return m_minPlaybackSpeed; }

            NS_REFLECT_BEGIN(PlayerAppearance, NS::Object)
            NS_GROUP("姿")
            NS_FIELD(m_standingMesh, "立ち姿のメッシュ")
            NS_FIELD(m_ballMesh, "玉のメッシュ")
            NS_FIELD(m_standingScale, "立ち姿の倍率")
            NS_FIELD(m_ballScale, "玉の倍率")
            NS_GROUP("エアダッシュの転がり")
            NS_FIELD(m_dashRollDegreesPerMeter, "エアダッシュの 1 m で回る角度")
            NS_GROUP("歩きと走り")
            NS_FIELD(m_runBlendRatio, "走りへ移る速さの比")
            NS_FIELD(m_minPlaybackSpeed, "再生速度の下限")
            NS_REFLECT_END()

        private:
            void ShowLook(NS::Model* renderer, NS::Mesh* mesh, const NS::Vector3& scale) noexcept;

            NS::Mesh* m_standingMesh = nullptr;
            NS::Mesh* m_ballMesh = nullptr;
            NS::Vector3 m_standingScale{1.3f, 1.15f, 1.3f};
            NS::Vector3 m_ballScale{1.3f, 1.3f, 1.3f};

            // 玉の回る速さは 1 フレーム 180 度未満で使う

            NS::Quaternion m_spin = NS::Quaternion::Identity;
            NS::Vector3 m_spinAxis = NS::Vector3::UnitX; // 直前のフレームに回した軸
            float m_spinSpeed = 0.0f;                    // 直前のフレームに回した速さ
            float m_spinDegreesThisFrame = 0.0f;         // 直前の Update で回った角度

            // エアダッシュと地形の反動の間、1 m 進むごとに玉が回る角度
            float m_dashRollDegreesPerMeter = 88.0f;

            float m_runBlendRatio = 0.4f;
            float m_minPlaybackSpeed = 0.5f;
        };
    }
}
