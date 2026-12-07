#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/Gfx/D3DPipeline.h"
#include "NSlib/Gfx/D3DShader.h"

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    namespace Gfx
    {
        class D3DMaterial;
    }
    class Mesh;
    class Shader;
    class Texture;

    inline constexpr std::size_t MATERIAL_TEXTURE_SLOTS = 4;

    //! シェーダーの MaterialParams の項目 1 つに当てる値
    struct MaterialParamValue
    {
        bool isBool = false;
        std::vector<double> numbers;

        bool operator==(const MaterialParamValue&) const = default;
    };

    using MaterialParamValues = std::map<std::string, MaterialParamValue>;

    struct MaterialFileDesc
    {
        std::string vertexShader;
        std::string pixelShader;
        std::vector<std::string> textures;
        Float3 baseColor{1.0f, 1.0f, 1.0f};
        Gfx::BlendMode blend = Gfx::BlendMode::Opaque;
        MaterialParamValues params;
        //! 真なら、範囲を持つメッシュをファイルの素材ごとに分けて描く (.mat の meshMaterials)
        bool meshMaterials = false;
    };

    [[nodiscard]] bool FitsParam(const Gfx::ShaderParam& param, const MaterialParamValue& value) noexcept;
    [[nodiscard]] MaterialParamValue InitialParamValue(const Gfx::ShaderParam& param);
    [[nodiscard]] std::vector<std::byte> PackMaterialParams(const Gfx::ShaderParamLayout& layout,
                                                           const MaterialParamValues& values);

    [[nodiscard]] std::optional<Gfx::BlendMode> ParseBlend(std::string_view name) noexcept;
    [[nodiscard]] std::string_view BlendName(Gfx::BlendMode blend) noexcept;

    class Material : public Object
    {
    public:
        //! file の値と、AssetManager が file のパスから引いたシェーダーとテクスチャで D3DMaterial を作る
        Material(std::string path,
                 MaterialFileDesc file,
                 Shader* vertexShader,
                 Shader* pixelShader,
                 std::span<Texture* const> textures);
        explicit Material(std::string path);
        ~Material() noexcept override;

        [[nodiscard]] const std::string& Path() const noexcept;
        //! 自分の D3DMaterial を持たない場合 true
        [[nodiscard]] bool IsEmpty() const noexcept;

        //! 描く D3DMaterial
        [[nodiscard]] Gfx::D3DMaterial* D3D() const noexcept;
        void SetStandIn(const Material* standIn) noexcept;
        [[nodiscard]] Shader* VertexShader() const noexcept;
        [[nodiscard]] Shader* PixelShader() const noexcept;
        [[nodiscard]] const MaterialFileDesc& File() const noexcept;

        //! 今の値と、AssetManager が現在のパスから引いたシェーダーとテクスチャで D3DMaterial を作り直す
        [[nodiscard]] bool Rebuild(Shader* vertexShader, Shader* pixelShader, std::span<Texture* const> textures);

        [[nodiscard]] const Gfx::ShaderParamLayout& ParamLayout() const noexcept;
        [[nodiscard]] MaterialParamValue ParamValue(const Gfx::ShaderParam& param) const;
        //! param の値を value にし、D3DMaterial へ送る
        bool SetParamValue(const Gfx::ShaderParam& param, const MaterialParamValue& value);

        [[nodiscard]] Color BaseColor() const noexcept;
        [[nodiscard]] Color DrawColor() const noexcept;
        //! 透明度は .mat に無いので捨てる
        void SetBaseColor(const Color& color) noexcept;
        [[nodiscard]] std::string BlendText() const;
        void SetBlendText(const std::string& text);
        [[nodiscard]] const std::string& VertexShaderPath() const noexcept;
        [[nodiscard]] std::string TexturePath(std::size_t slot) const;
        //! フィールドの設定の口は引数を 1 つしか取らないので、枠の番号を型の引数で受ける
        template <std::size_t Slot> void SetTexturePath(const std::string& path)
        {
            SetTexturePathAt(Slot, path);
        }

        NS_REFLECT_BEGIN(Material, Object)
        NS_ACCESSOR(Color, "基本の色", BaseColor(), SetBaseColor)
        NS_ACCESSOR(std::string, "混ぜ方", BlendText(), SetBlendText)
        NS_FIELD(m_file.vertexShader, "頂点シェーダー")
        NS_FIELD(m_file.pixelShader, "ピクセルシェーダー")
        NS_ACCESSOR(std::string, "テクスチャ 1", TexturePath(0), SetTexturePath<0>)
        NS_ACCESSOR(std::string, "テクスチャ 2", TexturePath(1), SetTexturePath<1>)
        NS_ACCESSOR(std::string, "テクスチャ 3", TexturePath(2), SetTexturePath<2>)
        NS_ACCESSOR(std::string, "テクスチャ 4", TexturePath(3), SetTexturePath<3>)
        NS_FIELD(m_file.meshMaterials, "メッシュの素材で描く")
        NS_REFLECT_END()

    private:
        [[nodiscard]] const Material& MaterialToDraw() const noexcept;
        void SetTexturePathAt(std::size_t slot, const std::string& path);

        std::string m_path;
        const Material* m_standIn = nullptr;
        MaterialFileDesc m_file;
        Shader* m_vertexShader = nullptr;
        Shader* m_pixelShader = nullptr;
        Gfx::ShaderParamLayout m_paramLayout;
        std::unique_ptr<Gfx::D3DMaterial> m_material;
    };

    //! メッシュのファイルの素材ごとに .mat から作った Material の組。並びはメッシュの素材の番号
    struct MeshMaterialSet
    {
        //! 組を作った元の .mat。元を書き換えたら AssetManager::RebuildMaterial が組も作り直す
        const Material* base = nullptr;
        //! 素材を読んだメッシュ
        const Mesh* mesh = nullptr;
        std::vector<std::unique_ptr<Material>> owned;
        //! 発光を持つ物
        std::vector<const Material*> lit;
        //! 発光を 0 にした物。色を上書きして描く時に使う。発光の無い素材は lit と同じ物を指す
        std::vector<const Material*> plain;
    };
}
