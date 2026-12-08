#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Interpolated.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreObject/SubObjs/SceneSubObj.h"
#include "NSlib/Gfx/D3DShader.h"
#include "NSlib/Gfx/Render/DrawItem.h"
#include "NSlib/Gfx/Render/RenderBounds.h"

#include <array>
#include <cstddef>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace NS
{
    struct ModelDraw
    {
        std::optional<Matrix> world;
        std::optional<Vector3> offset;
        float opacity = 1.0f;
        bool useCustomSceneConstants = true;
        bool useCustomObjectConstants = true;
    };

    namespace Gfx
    {
        class D3DBuffer;
        struct RenderContext;
    }
}

namespace NS
{
    // 震えの定数の 16 バイト整列を値で抱えるため、想定どおりのパディングが入る
#pragma warning(push)
#pragma warning(disable : 4324)
    class Model : public SceneSubObj
    {
    public:
        Model();

        void SetColorOverride(const std::optional<Color>& color) noexcept { m_colorOverride = color; }
        [[nodiscard]] const std::optional<Color>& ColorOverride() const noexcept { return m_colorOverride; }
        [[nodiscard]] Color DrawColor() const noexcept;

        void SetMesh(Mesh* mesh) noexcept { m_shownMesh = mesh; }
        [[nodiscard]] const Mesh* MeshField() const noexcept { return m_mesh; }
        [[nodiscard]] const Mesh* GetMesh() const noexcept;

        [[nodiscard]] const std::string& MeshRef() const noexcept { return AssetFieldName(m_mesh); }
        void SetMeshRef(std::string_view ref);

        [[nodiscard]] const Material* MaterialField() const noexcept { return m_material; }
        [[nodiscard]] const std::string& MaterialRef() const noexcept { return AssetFieldName(m_material); }
        void SetMaterialRef(std::string_view ref);
        //! スロットごとに差した .mat。書いていないスロットは glb のマテリアルで描く
        [[nodiscard]] const std::vector<MaterialSlot>& MaterialSlots() const noexcept { return m_materialSlots; }
        //! フィールドのマテリアルとメッシュの組で、メッシュの素材ごとの Material を引き直し、スロットの名前を素材の番号へ直す。
        //! フィールドを書き換えた後に呼ぶ (SetMeshRef・SetMaterialRef・SceneActor::ReloadAssets は自分で呼ぶ)
        void LoadMeshMaterials();
        //! メッシュの素材ごとに範囲を分けて描く場合 true
        [[nodiscard]] bool DrawsMeshMaterials() const;

        void SetPerObjectVsConstant(const Gfx::D3DBuffer* cb,
                                    const void* cpuData,
                                    std::size_t cpuDataSize,
                                    uint slot) noexcept;

        //! skinned など mesh 固定の LocalBounds では現在ポーズを包めない時に、同じ object のサブオブジェクトが毎フレーム
        void SetLocalBoundsOverride(const AABB& localBounds) noexcept
        {
            m_localBoundsOverride = localBounds;
            m_hasLocalBoundsOverride = true;
        }

        void SetLocalRotation(const Quaternion& rotation) noexcept { m_localRotation.Set(rotation); }
        //! 補間せずに局所回転を切り替える
        void SnapLocalRotation(const Quaternion& rotation) noexcept { m_localRotation.Teleport(rotation); }
        [[nodiscard]] const Quaternion& LocalRotation() const noexcept { return m_localRotation.Current(); }

        //! 形の原点を中心に、局所の回転より先に掛ける倍率を設定する
        [[nodiscard]] bool SetLocalScale(const Vector3& scale) noexcept;
        [[nodiscard]] const Vector3& LocalScale() const noexcept { return m_localScale; }

        [[nodiscard]] bool SetDrawScale(const Vector3& scale) noexcept;
        //! 描く時だけの倍率を、補間せずに切り替える
        bool SnapDrawScale(const Vector3& scale) noexcept;
        [[nodiscard]] bool SetDrawOffset(const Vector3& offset) noexcept;
        [[nodiscard]] bool SetDrawShapeScale(const Vector3& scale) noexcept;
        //! ゲーム側の動的定数バッファを b4..b13 の任意スロットへバインドする
        void SetCustomConstant(uint slot, const void* data, std::size_t size);
        template <typename T> void SetCustomConstant(uint slot, const T& value)
        {
            static_assert(std::is_trivially_copyable_v<T>, "カスタム定数バッファは trivially copyable 必須");
            static_assert((sizeof(T) % 16u) == 0u, "カスタム定数バッファは 16 バイト倍数必須");
            SetCustomConstant(slot, &value, sizeof(T));
        }
        void ClearCustomConstant() noexcept;
        [[nodiscard]] uint CustomConstantSlot() const noexcept { return m_customConstantSlot; }
        [[nodiscard]] std::span<const std::byte> CustomConstantBytes() const noexcept { return m_customConstantBytes; }
        template <typename T> [[nodiscard]] std::optional<T> CustomConstantAs(uint slot) const noexcept
        {
            static_assert(std::is_trivially_copyable_v<T>, "カスタム定数バッファは trivially copyable 必須");
            if (m_customConstantSlot != slot || m_customConstantBytes.size() != sizeof(T))
            {
                return std::nullopt;
            }
            T value{};
            std::memcpy(&value, m_customConstantBytes.data(), sizeof(T));
            return value;
        }
        [[nodiscard]] const Vector3& GetDrawOffset() const noexcept { return m_drawOffset; }
        [[nodiscard]] const Vector3& GetDrawScale() const noexcept { return m_shownDrawScale.Current(); }

        //! 局所回転と描画倍率を補間した描画姿勢を返す
        [[nodiscard]] Matrix DrawWorldMatrix(const Matrix& root, float alpha) const noexcept;
        [[nodiscard]] Matrix DrawWorldMatrixWithOffset(const Matrix& root, float alpha, const Vector3& offset) const noexcept;

        //! 描く形とフィールドのマテリアルの描く D3DMaterial が揃っている場合 true
        [[nodiscard]] bool CanDraw() const noexcept;
        //! メッシュ全体をフィールドのマテリアルで描く 1 つの DrawItem を作る
        [[nodiscard]] Gfx::DrawItem MakeDrawItem(const Matrix& world) const noexcept;
        [[nodiscard]] const AABB* DrawnLocalBounds() const noexcept;

        [[nodiscard]] Gfx::RenderBounds Bounds(const Matrix& root) const noexcept;
        void Collect(const Gfx::RenderContext& context, const Matrix& root, std::vector<Gfx::DrawItem>& out) const;

        void SetCopies(std::span<const ModelDraw> copies, int priority);
        [[nodiscard]] std::span<const ModelDraw> Copies() const noexcept { return m_copies; }
        [[nodiscard]] int CopyPriority() const noexcept { return m_copyPriority; }
        [[nodiscard]] bool DrawsCopies() const noexcept { return !m_copies.empty(); }
        [[nodiscard]] Gfx::RenderBounds CopiesBounds(const Matrix& root) const noexcept;
        void CollectCopies(const Gfx::RenderContext& context, const Matrix& root, std::vector<Gfx::DrawItem>& out) const;

        void SetDrawsAfterSky() noexcept { m_drawsAfterSky = true; }

        void SetNeverCulled() noexcept { m_neverCulled = true; }

        //! 固定更新の先頭で補間用の姿勢を保存する
        void Snapshot() noexcept;

        NS_REFLECT_BEGIN(Model, SceneSubObj)
        NS_GLOBAL_FIELD(m_colorOverride, "基本色", "色の上書き")
        NS_GLOBAL_FIELD(m_mesh, "メッシュ")
        NS_GLOBAL_FIELD(m_material, "マテリアル")
        NS_GLOBAL_FIELD(m_materialSlots, "マテリアルスロット")
        NS_REFLECT_END()

    private:
        void OnSceneAttach(Scene& scene, SceneActor& owner) override;
        void OnOwnerPresenceChanged(Scene& scene, SceneActor& owner) noexcept override;
        void OnSceneDetach(Scene& scene, SceneActor& owner) noexcept override;

        // m_materialSlots の名前を m_mesh の素材の番号へ直して m_rangeMaterials を作る
        void LoadRangeMaterials();
        // glb の素材ごとの組 (m_meshMaterials) で範囲を描く場合 true。DrawsMeshMaterials が真の時だけ呼ぶ
        [[nodiscard]] bool UsesMeshMaterialSet() const;
        // 素材の番号 materialIndex の範囲を描く、スロットに差した .mat。色の上書きの間と、差していない番号は nullptr
        [[nodiscard]] const Material* SlotMaterial(uint32 materialIndex) const;
        // 範囲ごとに描く時に、混ぜて描く範囲が 1 つでもあれば true。DrawsMeshMaterials が真の時だけ呼ぶ
        [[nodiscard]] bool HasTranslucentRange() const;
        [[nodiscard]] AABB WorldBounds(const Matrix& root) const noexcept;
        // メッシュの素材ごとに描く時は範囲ごとに、それ以外はメッシュ全体の 1 つを out へ積む
        void AppendDrawItems(const Matrix& world, std::vector<Gfx::DrawItem>& out) const;
        // copies のコピーごとに、この Model の姿で半透明の DrawItem を積む
        void CollectDraws(const Gfx::RenderContext& context,
                          const Matrix& root,
                          std::span<const ModelDraw> copies,
                          std::vector<Gfx::DrawItem>& out) const;
        [[nodiscard]] AABB DrawsWorldBounds(const Matrix& root, std::span<const ModelDraw> copies) const noexcept;

        std::vector<ModelDraw> m_copies;
        int m_copyPriority = 0;

        Mesh* m_mesh = nullptr;
        Material* m_material = nullptr;
        Mesh* m_shownMesh = nullptr;
        // m_meshMaterialsMesh を描く時だけ使う。描くメッシュが替わったら全体を 1 つで描く
        const MeshMaterialSet* m_meshMaterials = nullptr;
        const Mesh* m_meshMaterialsMesh = nullptr;
        std::vector<MaterialSlot> m_materialSlots;
        // m_meshMaterialsMesh の素材の番号ごとの、スロットに差した .mat (差していない番号は nullptr)。
        // スロットが 1 つもメッシュの名前に当たらない時は空のまま
        std::vector<const Material*> m_rangeMaterials;
        std::optional<Color> m_colorOverride;
        bool m_drawsAfterSky = false;
        bool m_neverCulled = false;

        const Gfx::D3DBuffer* m_perObjectVsCb = nullptr;
        const void* m_perObjectVsData = nullptr;
        std::size_t m_perObjectVsSize = 0;
        uint m_perObjectVsSlot = Gfx::BONE_PALETTE_SLOT;

        // Animation が現在ポーズから与える局所境界
        AABB m_localBoundsOverride{};
        bool m_hasLocalBoundsOverride = false;

        Interpolated<Quaternion> m_localRotation{Quaternion::Identity};

        Vector3 m_localScale{1.0f, 1.0f, 1.0f};

        Vector3 m_drawOffset{0.0f, 0.0f, 0.0f};
        Vector3 m_drawScale{1.0f, 1.0f, 1.0f};
        Vector3 m_drawShapeScale{1.0f, 1.0f, 1.0f};
        Interpolated<Vector3> m_shownDrawScale{Vector3{1.0f, 1.0f, 1.0f}};
        uint m_customConstantSlot = 0;
        std::vector<std::byte> m_customConstantBytes;
    };
#pragma warning(pop)
}
