#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/Asset/Mesh.h"
#include "NSlib/Core/Animation/AnimClip.h"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace NS
{
    namespace Phys
    {
        struct MeshShape;
    }
    namespace Gfx
    {
        struct BuiltinShaders;
    }
}

namespace NS
{
    namespace Audio
    {
        class AudioDevice;
    }
}

namespace NS
{
    class Object;
    class Effect;
    class AnimClip;
    class AssetManager;
    class Shader;
    class Sound;
    class Texture;

    [[nodiscard]] std::optional<std::string> ResolveContentPath(const std::string& relative);

    //! アプリ寿命で素材を重複なく持つ
    class AssetManager : public NonCopyable
    {
    public:
        explicit AssetManager(std::string baseDir) noexcept;
        ~AssetManager();

        [[nodiscard]] static AssetManager& Get() noexcept;

        [[nodiscard]] Shader* LoadShader(std::string_view path);
        [[nodiscard]] Gfx::BuiltinShaders LoadBuiltinShaders();
        [[nodiscard]] Texture* LoadTexture(std::string_view path);
        [[nodiscard]] Mesh* LoadMesh(std::string_view name);

        [[nodiscard]] const Phys::MeshShape* LoadMeshShape(std::string_view name);

        [[nodiscard]] AnimClip* LoadAnimClip(std::string_view name);

        void SetAudioDevice(Audio::AudioDevice* device) noexcept;
        [[nodiscard]] Sound* LoadSound(std::string_view path);

        [[nodiscard]] static std::span<const std::string_view> BuiltinMeshNames() noexcept;
        [[nodiscard]] static std::string_view DefaultMaterialPath() noexcept;
        [[nodiscard]] Material* LoadMaterial(std::string_view name);
        //! base が meshMaterials を選び、mesh が範囲と素材を持つ時に、素材ごとの Material の組を返す。
        //! 組は base と同じシェーダー・混ぜ方・値で、テクスチャ 1 は素材の色テクスチャ、テクスチャ 2 は素材の法線テクスチャ
        //! (無ければ平らな法線) にし、発光を値 emissive に入れる。当てはまらない時は nullptr
        [[nodiscard]] const MeshMaterialSet* LoadMeshMaterials(const Material& base, const Mesh& mesh);

        [[nodiscard]] std::optional<std::string> MakeMaterialFileJson(const Material& material) const;
        //! material の今の値で、シェーダーとテクスチャを引き直して中の D3DMaterial を作り直す。
        //! material から作った素材ごとの組も、material の今の値で中身を作り直す (組を指すポインタは変わらない)
        [[nodiscard]] bool RebuildMaterial(Material& material);

        [[nodiscard]] bool Reload(std::string_view path);

        std::size_t ReloadAllShaders();

        [[nodiscard]] Effect* LoadEffect(std::string_view path);

        //! 全キャッシュを解放する
        void Clear() noexcept;

    private:
        [[nodiscard]] std::unique_ptr<Mesh> CreateMesh(const std::string& key);
        [[nodiscard]] std::unique_ptr<Material> ReadMaterial(const std::string& key);
        [[nodiscard]] std::unique_ptr<Material> MakeUnreadableMaterial(const std::string& key);
        struct MaterialSources
        {
            Shader* vertexShader = nullptr;
            Shader* pixelShader = nullptr;
            std::vector<Texture*> textures;
        };

        [[nodiscard]] std::unique_ptr<Material> CreateMaterial(std::string_view name, MaterialFileDesc file);
        [[nodiscard]] MaterialSources LoadMaterialSources(const MaterialFileDesc& file);
        // set.base の今の値と set.mesh の素材から、組の Material を全部作り直す
        void FillMeshMaterials(MeshMaterialSet& set);
        // 読み直したシェーダーは MaterialParams の並びが変わり得るので、全部のマテリアルの b2 と値を組み直す
        void RebuildAllMaterials();

        [[nodiscard]] std::unique_ptr<AnimClip> CreateAnimClip(const std::string& key);
        [[nodiscard]] const AnimSource* GetOrLoadAnimationSource(std::string_view path);

        std::string m_baseDir;
        std::map<std::string, std::unique_ptr<Shader>> m_shaders;
        std::map<std::string, std::unique_ptr<Texture>> m_textures;
        std::map<std::string, std::unique_ptr<Mesh>> m_meshes;
        std::map<std::string, std::unique_ptr<Material>> m_materials;
        // キーは .mat とメッシュのパスの組
        std::map<std::string, std::unique_ptr<MeshMaterialSet>> m_meshMaterialSets;
        std::map<std::string, std::unique_ptr<AnimSource>>  m_animationSources;
        // 読めなかった名前も、中身の空のクリップとして覚える
        std::map<std::string, std::unique_ptr<AnimClip>> m_animClips;
        // 読めなかったパスも、中身の空の Effect として覚える
        std::map<std::string, std::unique_ptr<Effect>> m_effects;
        Audio::AudioDevice* m_audioDevice = nullptr;
        // 読めなかったパスも、音の無い Sound として覚える
        std::map<std::string, std::unique_ptr<Sound>> m_soundClips;
    };

    //! 生きている間だけ AssetManager::Get が assets を返すようにし、壊れる時に前の物へ戻す
    class AssetManagerScope : public NonCopyable
    {
    public:
        explicit AssetManagerScope(AssetManager& assets) noexcept;
        ~AssetManagerScope() noexcept;

    private:
        AssetManager* m_previous = nullptr;
    };
}
