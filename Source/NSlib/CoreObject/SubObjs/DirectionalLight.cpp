#include "NSlib/CoreObject/SubObjs/DirectionalLight.h"

#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/System/SceneRenderer.h"

namespace NS
{
    void DirectionalLight::OnSceneAttach(Scene& scene, SceneActor& owner)
    {
        scene.GetSceneRenderer()->RegisterLight(this, &owner.Transform());
        OnOwnerPresenceChanged(scene, owner);
    }

    void DirectionalLight::OnOwnerPresenceChanged(Scene& scene, SceneActor& owner) noexcept
    {
        scene.GetSceneRenderer()->SetLightEnabled(this, owner.IsAppeared());
    }

    void DirectionalLight::OnSceneDetach(Scene& scene, SceneActor&) noexcept
    {
        scene.GetSceneRenderer()->UnregisterLight(this);
    }

    Vector3 DirectionalLight::Direction(const Matrix& root) const noexcept
    {
        Vector3 direction = Vector3::TransformNormal(Vector3::UnitZ, root);
        direction.Normalize();
        return direction;
    }
}
