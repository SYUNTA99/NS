#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/SubObjs/SceneSubObj.h"

namespace NS
{
    class DirectionalLight : public SceneSubObj
    {
    public:
        [[nodiscard]] Vector3 Direction(const Matrix& root) const noexcept;
        [[nodiscard]] const NS::Color& Color() const noexcept { return m_color; }
        [[nodiscard]] const NS::Color& Ambient() const noexcept { return m_ambient; }
        [[nodiscard]] const NS::Color& Ground() const noexcept { return m_ground; }
        [[nodiscard]] float Exposure() const noexcept { return m_exposure; }

        NS_REFLECT_BEGIN(DirectionalLight, SceneSubObj)
        NS_FIELD(m_color, "色")
        NS_FIELD(m_ambient, "環境光")
        NS_FIELD(m_ground, "地面環境光")
        NS_FIELD(m_exposure, "露出")
        NS_REFLECT_END()

    private:
        void OnSceneAttach(Scene& scene, SceneActor& owner) override;
        void OnOwnerPresenceChanged(Scene& scene, SceneActor& owner) noexcept override;
        void OnSceneDetach(Scene& scene, SceneActor& owner) noexcept override;

        NS::Color m_color{1.0f, 1.0f, 1.0f};
        NS::Color m_ambient{0.30f, 0.34f, 0.40f};
        NS::Color m_ground{0.24f, 0.21f, 0.18f};
        float m_exposure = 1.35f;
    };
}
