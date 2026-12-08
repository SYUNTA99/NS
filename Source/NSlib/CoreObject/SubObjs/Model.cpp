#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Types.h"

#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/Asset/Mesh.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/System/SceneRenderer.h"
#include "NSlib/Gfx/D3DMaterial.h"
#include "NSlib/Gfx/D3DMesh.h"
#include "NSlib/Gfx/Render/RenderContext.h"
#include <algorithm>
#include <cmath>

namespace
{
    const NS::Vector3 NO_DRAW_SCALE{1.0f, 1.0f, 1.0f};

    // SetNeverCulled の後に返す境界の半分の長さ
    constexpr float NEVER_CULLED_EXTENT = 1000000.0f;

    // 0 以下と非数・無限大の成分を弾き、全部が有限の正の時だけ真を返す
    [[nodiscard]] bool IsPositiveFiniteScale(const NS::Vector3& scale) noexcept
    {
        return NS::IsPositiveFinite(scale.x) && NS::IsPositiveFinite(scale.y) && NS::IsPositiveFinite(scale.z);
    }

    // 描く色は .mat と同じく表示の値で持つので、線形の値で書かれたファイルの色を 1/2.2 乗で寄せる
    constexpr float DISPLAY_GAMMA = 2.2f;

    [[nodiscard]] NS::Float3 ToDisplayValue(const NS::Float3& linear)
    {
        const float exponent = 1.0f / DISPLAY_GAMMA;
        return NS::Float3{std::pow(std::max(linear.x, 0.0f), exponent),
                          std::pow(std::max(linear.y, 0.0f), exponent),
                          std::pow(std::max(linear.z, 0.0f), exponent)};
    }

    // 形の原点で局所の倍率を掛けてから matrix を掛ける
    [[nodiscard]] NS::Matrix WithLocalScale(const NS::Vector3& localScale, const NS::Matrix& matrix) noexcept
    {
        if (localScale == NO_DRAW_SCALE)
        {
            return matrix;
        }
        return NS::Matrix::Scale(localScale) * matrix;
    }
}

namespace NS
{
    Model::Model()
    {
        LoadAssetField(m_mesh, "");
        LoadAssetField(m_material, "");
    }

    void Model::OnSceneAttach(Scene& scene, SceneActor& owner)
    {
        scene.GetSceneRenderer()->RegisterModel(this, &owner.Transform());
        OnOwnerPresenceChanged(scene, owner);
    }

    void Model::OnOwnerPresenceChanged(Scene& scene, SceneActor& owner) noexcept
    {
        scene.GetSceneRenderer()->SetModelEnabled(this, owner.IsAppeared());
    }

    void Model::OnSceneDetach(Scene& scene, SceneActor&) noexcept
    {
        scene.GetSceneRenderer()->UnregisterModel(this);
    }

    void Model::SetMeshRef(std::string_view ref)
    {
        LoadAssetField(m_mesh, ref);
        LoadMeshMaterials();
    }

    void Model::SetMaterialRef(std::string_view ref)
    {
        LoadAssetField(m_material, ref);
        LoadMeshMaterials();
    }

    void Model::LoadMeshMaterials()
    {
        NS::LoadMeshMaterials(m_meshMaterials, m_material, m_mesh);
        m_meshMaterialsMesh = m_mesh;
        LoadRangeMaterials();
    }

    void Model::LoadRangeMaterials()
    {
        m_rangeMaterials.clear();
        if (m_mesh == nullptr)
        {
            return;
        }
        const std::vector<MeshMaterial>& sources = m_mesh->Materials();
        for (const MaterialSlot& slot : m_materialSlots)
        {
            bool found = false;
            // 同じ名前の素材が複数あれば、全部をこのスロットで描く
            for (std::size_t i = 0; i < sources.size() && !slot.name.empty(); ++i)
            {
                if (sources[i].name != slot.name)
                {
                    continue;
                }
                found = true;
                // スロットが 1 つも当たらない Model は並びを確保しない
                if (m_rangeMaterials.empty())
                {
                    m_rangeMaterials.assign(sources.size(), nullptr);
                }
                m_rangeMaterials[i] = slot.material;
            }
            if (!found)
            {
                NS_LOG_WARN("メッシュ {} にマテリアル {} が無いので、スロットの {} で描かない",
                            AssetFieldName(m_mesh),
                            slot.name,
                            AssetFieldName(slot.material));
            }
        }
    }

    bool Model::DrawsMeshMaterials() const
    {
        if (m_meshMaterialsMesh == nullptr || GetMesh() != m_meshMaterialsMesh ||
            m_meshMaterialsMesh->SubMeshes().empty())
        {
            return false;
        }
        // 色の上書きの間はスロットを使わないので、スロットだけでは範囲に分けない
        return UsesMeshMaterialSet() || (!m_rangeMaterials.empty() && !m_colorOverride);
    }

    bool Model::UsesMeshMaterialSet() const
    {
        // 元の .mat で meshMaterials を外した時と、保存の関数からマテリアルの欄だけを書き換えた時は、
        // 組を引き直す前でも組を使わない
        if (m_meshMaterials == nullptr || m_meshMaterials->base != m_material ||
            !m_meshMaterials->base->File().meshMaterials)
        {
            return false;
        }
        // 組はメッシュの素材から作るので数が合う。合わないのは組とメッシュの取り違え
        const std::size_t materialCount = m_meshMaterialsMesh->Materials().size();
        NS_ASSERT(m_meshMaterials->lit.size() == materialCount && m_meshMaterials->plain.size() == materialCount,
                  "素材ごとの Material の数がメッシュの素材の数と合わない");
        return m_meshMaterials->lit.size() == materialCount && m_meshMaterials->plain.size() == materialCount;
    }

    const Material* Model::SlotMaterial(uint32 materialIndex) const
    {
        // 色の上書きは全部の範囲を同じ色で塗るので、スロットの .mat を使わない
        if (m_colorOverride || materialIndex >= m_rangeMaterials.size())
        {
            return nullptr;
        }
        return m_rangeMaterials[materialIndex];
    }

    bool Model::HasTranslucentRange() const
    {
        const bool usesSet = UsesMeshMaterialSet();
        const std::size_t materialCount = m_meshMaterialsMesh->Materials().size();
        for (std::size_t i = 0; i < materialCount; ++i)
        {
            const Material* material = SlotMaterial(static_cast<uint32>(i));
            if (material == nullptr && usesSet)
            {
                material = m_meshMaterials->lit[i];
            }
            if (material == nullptr)
            {
                continue;
            }
            const Gfx::D3DMaterial* drawn = material->D3D();
            if (drawn != nullptr && drawn->Blend() != Gfx::BlendMode::Opaque)
            {
                return true;
            }
        }
        return false;
    }

    const Mesh* Model::GetMesh() const noexcept
    {
        if (m_shownMesh != nullptr)
        {
            return m_shownMesh;
        }
        return m_mesh;
    }

    void Model::SetPerObjectVsConstant(const Gfx::D3DBuffer* cb,
                                       const void* cpuData,
                                       std::size_t cpuDataSize,
                                       uint slot) noexcept
    {
        m_perObjectVsCb = cb;
        m_perObjectVsData = cpuData;
        m_perObjectVsSize = cpuDataSize;
        m_perObjectVsSlot = slot;
    }

    void Model::Snapshot() noexcept
    {
        m_localRotation.Snapshot();
        m_shownDrawScale.Snapshot();
    }

    bool Model::SetDrawScale(const Vector3& scale) noexcept
    {
        if (!IsPositiveFiniteScale(scale))
        {
            return false;
        }
        m_drawScale = scale;
        m_shownDrawScale.Set(m_drawScale * m_drawShapeScale);
        return true;
    }

    bool Model::SnapDrawScale(const Vector3& scale) noexcept
    {
        if (!SetDrawScale(scale))
        {
            return false;
        }
        m_shownDrawScale.Teleport(GetDrawScale());
        return true;
    }

    bool Model::SetDrawOffset(const Vector3& offset) noexcept
    {
        if (!IsFinite(offset))
        {
            return false;
        }
        m_drawOffset = offset;
        return true;
    }

    bool Model::SetDrawShapeScale(const Vector3& scale) noexcept
    {
        if (!IsPositiveFiniteScale(scale))
        {
            return false;
        }
        m_drawShapeScale = scale;
        m_shownDrawScale.Set(m_drawScale * m_drawShapeScale);
        return true;
    }

    bool Model::SetLocalScale(const Vector3& scale) noexcept
    {
        if (!IsPositiveFiniteScale(scale))
        {
            return false;
        }
        m_localScale = scale;
        return true;
    }

    const AABB* Model::DrawnLocalBounds() const noexcept
    {
        if (m_hasLocalBoundsOverride)
        {
            return &m_localBoundsOverride;
        }
        return GetMesh()->LocalBounds();
    }

    Matrix Model::DrawWorldMatrix(const Matrix& root, float alpha) const noexcept
    {
        return DrawWorldMatrixWithOffset(root, alpha, m_drawOffset);
    }

    Matrix Model::DrawWorldMatrixWithOffset(const Matrix& root, float alpha, const Vector3& offset) const noexcept
    {
        const Quaternion local = m_localRotation.Lerp(alpha);
        const Matrix localMatrix = WithLocalScale(m_localScale, Matrix::CreateFromQuaternion(local));
        // 回転を先に掛ける
        Matrix drawn = localMatrix * root;
        // ずれは倍率の後に世界で足す
        Matrix shift = Matrix::Identity;
        const bool shifted = offset.x != 0.0f || offset.y != 0.0f || offset.z != 0.0f;
        if (shifted)
        {
            shift = Matrix::Translate(offset);
        }
        const Vector3 scale = m_shownDrawScale.Lerp(alpha);
        // 倍率が 1 でも、下端の真ん中へ移して戻す足し引きが下の桁を丸めることがある
        if (scale == NO_DRAW_SCALE)
        {
            if (shifted)
            {
                drawn = drawn * shift;
            }
            return drawn;
        }

        Vector3 pivot = root.Translation();
        if (const AABB* localBounds = DrawnLocalBounds())
        {
            AABB worldBounds{};
            localBounds->Transform(worldBounds, WithLocalScale(m_localScale, root));
            pivot =
                Vector3{worldBounds.Center.x, worldBounds.Center.y - worldBounds.Extents.y, worldBounds.Center.z};
        }
        Matrix scaled = drawn * Matrix::Translate(-pivot) * Matrix::Scale(scale) *
                            Matrix::Translate(pivot);
        if (shifted)
        {
            scaled = scaled * shift;
        }
        return scaled;
    }

    void Model::Collect(const Gfx::RenderContext& context, const Matrix& root, std::vector<Gfx::DrawItem>& out) const
    {
        if (!CanDraw())
        {
            return;
        }

        AppendDrawItems(DrawWorldMatrix(root, context.alpha), out);
    }

    void Model::AppendDrawItems(const Matrix& world, std::vector<Gfx::DrawItem>& out) const
    {
        const Gfx::DrawItem whole = MakeDrawItem(world);
        if (!DrawsMeshMaterials())
        {
            out.push_back(whole);
            return;
        }
        const std::vector<SubMesh>& subMeshes = m_meshMaterialsMesh->SubMeshes();
        const std::vector<MeshMaterial>& sources = m_meshMaterialsMesh->Materials();
        const bool usesSet = UsesMeshMaterialSet();
        const std::size_t firstRange = out.size();
        for (const SubMesh& subMesh : subMeshes)
        {
            Gfx::DrawItem item = whole;
            item.indexStart = subMesh.indexStart;
            item.indexCount = subMesh.indexCount;
            if (const Material* slot = SlotMaterial(subMesh.materialIndex))
            {
                // スロットで選んだ .mat の見た目をそのまま出すので、glb の色と透明度を掛けない
                Gfx::D3DMaterial* drawn = slot->D3D();
                if (drawn == nullptr)
                {
                    continue;
                }
                item.material = drawn;
                item.blend = drawn->Blend();
                item.constants.baseColor = slot->DrawColor().ToFloat3();
            }
            else if (usesSet)
            {
                // 素材の番号は読む時に確かめてある
                const MeshMaterial& source = sources[subMesh.materialIndex];
                // 色の上書きは全部の範囲を同じ色で塗るので、発光も消す
                const Material* material = m_meshMaterials->lit[subMesh.materialIndex];
                if (m_colorOverride)
                {
                    material = m_meshMaterials->plain[subMesh.materialIndex];
                }
                Gfx::D3DMaterial* drawn = material->D3D();
                if (drawn == nullptr)
                {
                    continue;
                }
                item.material = drawn;
                item.blend = drawn->Blend();
                if (!m_colorOverride)
                {
                    const Float3 display = ToDisplayValue(source.baseColor);
                    item.constants.baseColor = Float3{whole.constants.baseColor.x * display.x,
                                                      whole.constants.baseColor.y * display.y,
                                                      whole.constants.baseColor.z * display.z};
                }
                item.constants.opacity = whole.constants.opacity * source.baseAlpha;
            }
            // どちらでもない範囲は、元の .mat でメッシュ全体を 1 つで描く時の値のまま描く
            out.push_back(item);
        }
        // 描く順は Model ごとにしか並べ替えないので、透ける範囲は同じ Model の不透明の範囲を全部描いた後に描く
        std::vector<Gfx::DrawItem> translucent;
        std::size_t opaqueEnd = firstRange;
        for (std::size_t i = firstRange; i < out.size(); ++i)
        {
            if (out[i].blend == Gfx::BlendMode::Opaque)
            {
                out[opaqueEnd] = out[i];
                ++opaqueEnd;
            }
            else
            {
                translucent.push_back(out[i]);
            }
        }
        out.resize(opaqueEnd);
        out.insert(out.end(), translucent.begin(), translucent.end());
        // 骨の行列は同じ Model の範囲で同じなので、最初の範囲だけが送り、残りは差すだけにする
        for (std::size_t i = firstRange + 1; i < out.size(); ++i)
        {
            out[i].extraVsData = nullptr;
        }
    }

    void Model::SetCopies(std::span<const ModelDraw> copies, int priority)
    {
        m_copies.assign(copies.begin(), copies.end());
        m_copyPriority = priority;
    }

    Gfx::RenderBounds Model::CopiesBounds(const Matrix& root) const noexcept
    {
        NS_ASSERT(DrawsCopies(), "写しを描かない Model で呼んでいる");
        return Gfx::RenderBounds{.bounds = DrawsWorldBounds(root, m_copies),
                                 .sortCenter = root.Translation(),
                                 .sortPriority = m_copyPriority,
                                 .pass = Gfx::RenderPass::Transparent};
    }

    void Model::CollectCopies(const Gfx::RenderContext& context,
                              const Matrix& root,
                              std::vector<Gfx::DrawItem>& out) const
    {
        NS_ASSERT(DrawsCopies(), "写しを描かない Model で呼んでいる");
        CollectDraws(context, root, m_copies, out);
    }

    Color Model::DrawColor() const noexcept
    {
        if (m_colorOverride)
        {
            return *m_colorOverride;
        }
        return m_material->DrawColor();
    }

    void Model::CollectDraws(const Gfx::RenderContext& context,
                             const Matrix& root,
                             std::span<const ModelDraw> copies,
                             std::vector<Gfx::DrawItem>& out) const
    {
        if (!CanDraw())
        {
            return;
        }
        for (const ModelDraw& draw : copies)
        {
            Matrix world = Matrix::Identity;
            if (draw.world.has_value())
            {
                world = *draw.world;
            }
            else if (draw.offset.has_value())
            {
                world = DrawWorldMatrixWithOffset(root, context.alpha, *draw.offset);
            }
            else
            {
                world = DrawWorldMatrix(root, context.alpha);
            }
            const std::size_t firstItem = out.size();
            AppendDrawItems(world, out);
            for (std::size_t i = firstItem; i < out.size(); ++i)
            {
                Gfx::DrawItem& item = out[i];
                item.blend = Gfx::BlendMode::Alpha;
                item.constants.opacity = item.constants.opacity * draw.opacity;
                if (!draw.useCustomSceneConstants)
                {
                    item.suppressSceneCustomConstants = true;
                }
                if (!draw.useCustomObjectConstants)
                {
                    item.customConstant = {};
                }
            }
        }
    }

    AABB Model::DrawsWorldBounds(const Matrix& root, std::span<const ModelDraw> copies) const noexcept
    {
        const AABB base = WorldBounds(root);
        AABB out = base;
        for (const ModelDraw& draw : copies)
        {
            AABB bounds = base;
            if (draw.world.has_value())
            {
                const AABB* local = DrawnLocalBounds();
                if (local == nullptr)
                {
                    continue;
                }
                local->Transform(bounds, *draw.world);
            }
            else if (draw.offset.has_value())
            {
                const Vector3& offset = *draw.offset;
                const Vector3& sourceOffset = GetDrawOffset();
                bounds.Extents.x += std::abs(offset.x) + std::abs(sourceOffset.x);
                bounds.Extents.y += std::abs(offset.y) + std::abs(sourceOffset.y);
                bounds.Extents.z += std::abs(offset.z) + std::abs(sourceOffset.z);
            }
            AABB merged{};
            AABB::CreateMerged(merged, out, bounds);
            out = merged;
        }
        return out;
    }

    void Model::SetCustomConstant(uint slot, const void* data, std::size_t size)
    {
        NS_ASSERT(slot >= Gfx::FIRST_CUSTOM_CONSTANT_SLOT && slot < Gfx::MAX_CONSTANT_BUFFER_SLOTS,
                  "スロットがカスタムの範囲 (b4..b13) の外");
        NS_ASSERT(data != nullptr && size > 0u && (size % 16u) == 0u, "データが空か 16 バイトの倍数でない");
        m_customConstantSlot = slot;
        m_customConstantBytes.resize(size);
        std::memcpy(m_customConstantBytes.data(), data, size);
    }

    void Model::ClearCustomConstant() noexcept
    {
        m_customConstantSlot = 0;
        m_customConstantBytes.clear();
    }

    bool Model::CanDraw() const noexcept { return GetMesh()->D3D() != nullptr && m_material->D3D() != nullptr; }

    Gfx::DrawItem Model::MakeDrawItem(const Matrix& world) const noexcept
    {
        // 光・カメラ・シーンの値はビューごとの定数で SceneRenderer が送るので、ここでは物の値だけを書く
        Gfx::DrawItem item{};
        item.mesh = GetMesh()->D3D();
        item.material = m_material->D3D();
        item.blend = item.material->Blend();
        item.constants.world = world.ToFloat4x4();
        item.constants.baseColor = DrawColor().ToFloat3();
        item.extraVsCb = m_perObjectVsCb;
        item.extraVsData = m_perObjectVsData;
        item.extraVsSize = m_perObjectVsSize;
        item.extraVsSlot = m_perObjectVsSlot;
        if (!m_customConstantBytes.empty())
        {
            item.customConstant = Gfx::CustomConstantView{
                .slot = m_customConstantSlot,
                .data = m_customConstantBytes.data(),
                .size = m_customConstantBytes.size(),
            };
        }
        return item;
    }

    Gfx::RenderBounds Model::Bounds(const Matrix& root) const noexcept
    {
        Gfx::RenderBounds out{.bounds = WorldBounds(root), .sortCenter = root.Translation()};
        const Gfx::D3DMaterial* material = m_material->D3D();
        if (material != nullptr)
        {
            out.sortPriority = material->RenderPriority();
        }
        if (m_drawsAfterSky)
        {
            out.pass = Gfx::RenderPass::AfterSky;
        }
        else if (material != nullptr && material->Blend() != Gfx::BlendMode::Opaque)
        {
            out.pass = Gfx::RenderPass::Transparent;
        }
        else if (DrawsMeshMaterials() && HasTranslucentRange())
        {
            // 範囲は Model ごとにまとめて 1 つの組へ入るので、1 つでも混ぜる範囲があれば全体を半透明の組で描く
            out.pass = Gfx::RenderPass::Transparent;
        }
        return out;
    }

    AABB Model::WorldBounds(const Matrix& root) const noexcept
    {
        if (m_neverCulled)
        {
            AABB everywhere{};
            everywhere.Extents = {NEVER_CULLED_EXTENT, NEVER_CULLED_EXTENT, NEVER_CULLED_EXTENT};
            return everywhere;
        }
        if (GetMesh()->D3D() == nullptr)
        {
            return {};
        }
        AABB out{};
        // m_mesh は確認済みで、描画の境界を取得できる
        DrawnLocalBounds()->Transform(out, WithLocalScale(m_localScale, root));

        // 描く時は前と今の倍率の間を補間するので、成分ごとの大きい方で包む
        const Vector3 scale = Vector3::Max(m_shownDrawScale.Previous(), GetDrawScale());
        if (scale != NO_DRAW_SCALE)
        {
            const float bottom = out.Center.y - out.Extents.y;
            out.Extents.x *= scale.x;
            out.Extents.y *= scale.y;
            out.Extents.z *= scale.z;
            out.Center.y = bottom + out.Extents.y;
        }
        out.Center.x += m_drawOffset.x;
        out.Center.y += m_drawOffset.y;
        out.Center.z += m_drawOffset.z;
        return out;
    }
}
