#include "NSlib/CoreObject/SubObjs/Shadow.h"
#include "NSlib/Core/AABB.h"

#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/Asset/Mesh.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/System/SceneRenderer.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/Gfx/D3DMaterial.h"
#include "NSlib/Gfx/D3DMesh.h"
#include "NSlib/Gfx/Render/RenderContext.h"
#include "NSlib/Phys/PhysicsSystem.h"

namespace NS
{
    Shadow::Shadow()
    {
        LoadAssetField(m_mesh, "shadowQuad");
        LoadAssetField(m_material, "Assets/Materials/shadow.mat");
    }

    void Shadow::OnSceneAttach(Scene& scene, SceneActor& owner)
    {
        scene.GetSceneRenderer()->RegisterShadow(this, &owner.Transform());
        OnOwnerPresenceChanged(scene, owner);
    }

    void Shadow::OnOwnerPresenceChanged(Scene& scene, SceneActor& owner) noexcept
    {
        scene.GetSceneRenderer()->SetShadowEnabled(this, owner.IsAppeared());
    }

    void Shadow::OnSceneDetach(Scene& scene, SceneActor&) noexcept
    {
        scene.GetSceneRenderer()->UnregisterShadow(this);
    }

    Gfx::RenderBounds Shadow::Bounds(const Matrix& root) const noexcept
    {
        const Vector3 origin = root.Translation();
        // 影はルートの直下 [-maxDrop, 0] のどこかに baseDiameter 幅で落ちる
        const Vector3 center{origin.x, origin.y - m_maxDrop * 0.5f, origin.z};
        const Vector3 extents{m_baseDiameter, m_maxDrop * 0.5f, m_baseDiameter};
        return Gfx::RenderBounds{
            .bounds = AABB{center, extents}, .sortCenter = origin, .pass = Gfx::RenderPass::Transparent};
    }

    float Shadow::ComputeFade(float dist, float maxDist) noexcept
    {
        if (maxDist <= 0.0f)
        {
            return 0.0f;
        }
        return Clamp(1.0f - dist / maxDist, 0.0f, 1.0f);
    }

    void Shadow::Update(const Phys::PhysicsSystem& physics, const Vector3& origin) noexcept
    {
        float dist = 0.0f;
        m_hasGround = physics.Raycast(origin, Vector3{0.0f, -1.0f, 0.0f}, m_maxDrop, dist);
        m_groundY = 0.0f;
        if (m_hasGround)
        {
            m_groundY = origin.y - dist;
        }
    }

    std::optional<Shadow::Plane> Shadow::PlaneAt(const Vector3& origin) const noexcept
    {
        if (!m_hasGround)
        {
            return std::nullopt;
        }
        const float fade = ComputeFade(origin.y - m_groundY, m_maxDrop);
        const float opacity = fade * m_baseAlpha;
        if (opacity <= 0.0f)
        {
            return std::nullopt;
        }
        const float scale = m_baseDiameter * (0.6f + 0.4f * fade);
        return Plane{.world = Matrix::Scale(scale, 1.0f, scale) *
                              Matrix::Translate(origin.x, m_groundY + m_surfaceOffset, origin.z),
                     .opacity = opacity};
    }

    std::optional<Matrix> Shadow::DrawWorldMatrix(const Vector3& origin) const noexcept
    {
        const std::optional<Plane> plane = PlaneAt(origin);
        if (!plane.has_value())
        {
            return std::nullopt;
        }
        return plane->world;
    }

    void Shadow::Collect([[maybe_unused]] const Gfx::RenderContext& context,
                         const Matrix& root,
                         std::vector<Gfx::DrawItem>& out) const
    {
        // 影の板の値は物ごとの定数だけで決まり、ビューの値は SceneRenderer がビューごとの定数で送る
        if (m_mesh->D3D() == nullptr || m_material->D3D() == nullptr)
        {
            return;
        }
        const std::optional<Plane> plane = PlaneAt(root.Translation());
        if (!plane.has_value())
        {
            return;
        }

        Gfx::DrawItem item{};
        item.mesh = m_mesh->D3D();
        item.material = m_material->D3D();
        item.blend = Gfx::BlendMode::Alpha;
        item.constants.world = plane->world.ToFloat4x4();
        item.constants.baseColor = m_material->DrawColor().ToFloat3();
        item.constants.opacity = plane->opacity;
        out.push_back(item);
    }
}
