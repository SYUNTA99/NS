#pragma once

#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/System/CameraManager.h"

#include <cstddef>

struct Registrations
{
    std::size_t renderables = 0;
    std::size_t lights = 0;
    std::size_t cameras = 0;

    bool operator==(const Registrations&) const = default;
};

inline Registrations CountRegistrations(NS::Scene& scene)
{
    return Registrations{scene.GetSceneRenderer()->ModelCount() + scene.GetSceneRenderer()->ShadowCount(),
                         scene.GetSceneRenderer()->LightCount(),
                         scene.GetCameraManager()->VirtualCameraCount()};
}
