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

        NS_REFLECT_CLASS(DirectionalLight, SceneSubObj)

    private:
        void OnSceneAttach(Scene& scene, SceneActor& owner) override;
        void OnOwnerPresenceChanged(Scene& scene, SceneActor& owner) noexcept override;
        void OnSceneDetach(Scene& scene, SceneActor& owner) noexcept override;

        NS_SHARED("色", m_color);
        NS::Color m_color{1.0f, 1.0f, 1.0f};
        NS_SHARED("環境光", m_ambient);
        NS::Color m_ambient{0.30f, 0.34f, 0.40f};
        NS_SHARED("地面環境光", m_ground);
        NS::Color m_ground{0.24f, 0.21f, 0.18f};
        NS_SHARED("露出", m_exposure);
        float m_exposure = 1.35f;
    };
}
