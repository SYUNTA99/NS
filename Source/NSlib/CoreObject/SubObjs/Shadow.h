#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreObject/SubObjs/SceneSubObj.h"
#include "NSlib/CoreRender/DrawItem.h"
#include "NSlib/CoreRender/RenderBounds.h"

#include <optional>
#include <vector>

namespace NS
{
    struct RenderContext;
    namespace Phys
    {
        class PhysicsSystem;
    }
}

namespace NS
{
    class Shadow : public SceneSubObj
    {
    public:
        Shadow();

        void Update(const Phys::PhysicsSystem& physics, const Vector3& origin) noexcept;
        [[nodiscard]] bool HasGround() const noexcept { return m_hasGround; }
        [[nodiscard]] float GroundHeight() const noexcept { return m_groundY; }
        [[nodiscard]] std::optional<Matrix> DrawWorldMatrix(const Vector3& origin) const noexcept;

        void Collect(const RenderContext& context, const Matrix& root, std::vector<DrawItem>& out) const;
        [[nodiscard]] RenderBounds Bounds(const Matrix& root) const noexcept;

        [[nodiscard]] static float ComputeFade(float dist, float maxDist) noexcept;

        // 接地シャドウの見た目を Inspector へ公開する
        NS_REFLECT_CLASS(Shadow, SceneSubObj)

    private:
        void OnSceneAttach(Scene& scene, SceneActor& owner) override;
        void OnOwnerPresenceChanged(Scene& scene, SceneActor& owner) noexcept override;
        void OnSceneDetach(Scene& scene, SceneActor& owner) noexcept override;

        NS_SHARED("メッシュ", m_mesh);
        Mesh* m_mesh = nullptr;
        NS_SHARED("マテリアル", m_material);
        Material* m_material = nullptr;

        NS_GLOBAL("基本直径", m_baseDiameter);
        float m_baseDiameter = 1.2f;
        NS_SHARED("最大投影距離", m_maxDrop);
        float m_maxDrop = 12.0f;
        NS_SHARED("表面オフセット", m_surfaceOffset);
        float m_surfaceOffset = 0.02f;
        NS_SHARED("基本不透明度", m_baseAlpha);
        float m_baseAlpha = 0.5f;
        struct Plane
        {
            Matrix world = Matrix::Identity;
            float opacity = 0.0f;
        };
        [[nodiscard]] std::optional<Plane> PlaneAt(const Vector3& origin) const noexcept;

        float m_groundY = 0.0f;
        bool m_hasGround = false;
    };
}
