#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/SubObjs/VirtualCamera.h"

#include <algorithm>

//! 中心の周りを決まった半径と高さで回り、いつも中心を向く仮想カメラ
class OrbitCamera : public NS::VirtualCamera
{
public:
    //! 回り始めの角度へ戻す
    void ResetPose() noexcept;

    //! 1 固定フレーム分回る
    void Advance() noexcept;

    [[nodiscard]] NS::CameraPose EvaluatePose(float alpha) const noexcept override;

    [[nodiscard]] int FramesPerTurn() const noexcept { return std::max(m_framesPerTurn, 0); }

    NS_REFLECT_BEGIN(OrbitCamera, NS::VirtualCamera)
    NS_FIELD(m_center, "中心")
    NS_FIELD(m_radius, "半径")
    NS_FIELD(m_height, "高さ")
    NS_FIELD(m_framesPerTurn, "1 周のフレーム数")
    NS_REFLECT_END()

private:
    //! 回り始めから frame 固定フレーム回った位置。frame は途中の値も取る
    [[nodiscard]] NS::Vector3 PositionAt(float frame) const noexcept;

    NS::Vector3 m_center{0.0f, 0.0f, 0.0f};
    // 中心から水平に離す距離
    float m_radius = 10.0f;
    // 中心から上へ離す距離
    float m_height = 5.0f;
    // 0 以下なら回らない
    int m_framesPerTurn = 3600;

    // 回り始めから進めた固定フレームの数。1 周で 1 周分戻す
    int m_frame = 0;
    // 1 つ前の固定フレームの m_frame。描く時に間を補間する
    int m_previousFrame = 0;
};
