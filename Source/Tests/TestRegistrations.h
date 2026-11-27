#pragma once

#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/System/CameraManager.h"

#include <cstddef>

//! 部品がシーンの管理クラスへ入れた数。無効の組も数える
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
