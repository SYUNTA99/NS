#include "Game/Camera/OrbitCamera.h"

#include <cmath>

void OrbitCamera::ResetPose() noexcept
{
    m_frame = 0;
    m_previousFrame = 0;
}

void OrbitCamera::Advance() noexcept
{
    m_previousFrame = m_frame;
    ++m_frame;
    // 角度は 1 周で同じなので、数が溢れないよう 1 周ごとに両方を 1 周分戻す
    const int turn = FramesPerTurn();
    if (turn > 0 && m_frame >= turn)
    {
        m_frame -= turn;
        m_previousFrame -= turn;
    }
}

NS::CameraPose OrbitCamera::EvaluatePose(float alpha) const noexcept
{
    const float frame = NS::Lerp(static_cast<float>(m_previousFrame), static_cast<float>(m_frame), alpha);
    return MakePose(PositionAt(frame), m_center, NS::Vector3{0.0f, 1.0f, 0.0f});
}

NS::Vector3 OrbitCamera::PositionAt(float frame) const noexcept
{
    float angle = 0.0f;
    const int turn = FramesPerTurn();
    if (turn > 0)
    {
        angle = 2.0f * NS::k_Pi * frame / static_cast<float>(turn);
    }
    // 回り始めは中心の -Z 側から +Z を向く
    return m_center + NS::Vector3{-std::sin(angle) * m_radius, m_height, -std::cos(angle) * m_radius};
}
