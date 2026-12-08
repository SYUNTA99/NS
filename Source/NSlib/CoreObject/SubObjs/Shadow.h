#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreObject/SubObjs/SceneSubObj.h"
#include "NSlib/Gfx/Render/DrawItem.h"
#include "NSlib/Gfx/Render/RenderBounds.h"

#include <optional>
#include <vector>

namespace NS
{
    namespace Gfx
    {
        struct RenderContext;
    }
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

        void Collect(const Gfx::RenderContext& context, const Matrix& root, std::vector<Gfx::DrawItem>& out) const;
        [[nodiscard]] Gfx::RenderBounds Bounds(const Matrix& root) const noexcept;

        [[nodiscard]] static float ComputeFade(float dist, float maxDist) noexcept;

        // 接地シャドウの見た目を Inspector へ公開する
        NS_REFLECT_CLASS(Shadow, SceneSubObj)

    private:
        void OnSceneAttach(Scene& scene, SceneActor& owner) override;
        void OnOwnerPresenceChanged(Scene& scene, SceneActor& owner) noexcept override;
        void OnSceneDetach(Scene& scene, SceneActor& owner) noexcept override;

        NS_FIELD(Mesh*, m_mesh, "メッシュ") = nullptr;
        NS_FIELD(Material*, m_material, "マテリアル") = nullptr;

        NS_GLOBAL_FIELD(float, m_baseDiameter, "基本直径") = 1.2f;
        NS_FIELD(float, m_maxDrop, "最大投影距離") = 12.0f;
        NS_FIELD(float, m_surfaceOffset, "表面オフセット") = 0.02f;
        NS_FIELD(float, m_baseAlpha, "基本不透明度") = 0.5f;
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
