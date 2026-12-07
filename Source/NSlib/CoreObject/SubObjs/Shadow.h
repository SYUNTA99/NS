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
        NS_REFLECT_BEGIN(Shadow, SceneSubObj)
        NS_FIELD(m_mesh, "メッシュ")
        NS_FIELD(m_material, "マテリアル")
        NS_GLOBAL_FIELD(m_baseDiameter, "基本直径")
        NS_FIELD(m_maxDrop, "最大投影距離")
        NS_FIELD(m_surfaceOffset, "表面オフセット")
        NS_FIELD(m_baseAlpha, "基本不透明度")
        NS_REFLECT_END()

    private:
        void OnSceneAttach(Scene& scene, SceneActor& owner) override;
        void OnOwnerPresenceChanged(Scene& scene, SceneActor& owner) noexcept override;
        void OnSceneDetach(Scene& scene, SceneActor& owner) noexcept override;

        Mesh* m_mesh = nullptr;
        Material* m_material = nullptr;

        float m_baseDiameter = 1.2f;
        float m_maxDrop = 12.0f;
        float m_surfaceOffset = 0.02f;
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
