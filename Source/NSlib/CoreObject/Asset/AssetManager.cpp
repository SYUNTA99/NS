#include "NSlib/CoreObject/Asset/AssetManager.h"

#include "NSlib/Audio/XA2Sound.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Geometry/MeshGeometry.h"
#include "NSlib/Core/Geometry/SkinnedBounds.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/CoreObject/Asset/AnimClip.h"
#include "NSlib/CoreObject/Asset/Effect.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/Asset/MaterialFile.h"
#include "NSlib/CoreObject/Asset/Mesh.h"
#include "NSlib/CoreObject/Asset/Shader.h"
#include "NSlib/CoreObject/Asset/Sound.h"
#include "NSlib/CoreObject/Asset/Texture.h"
#include "NSlib/Gfx/D3DEffect.h"
#include "NSlib/Gfx/D3DMaterial.h"
#include "NSlib/Gfx/D3DMesh.h"
#include "NSlib/Gfx/D3DShader.h"
#include "NSlib/Gfx/D3DSkeletalMesh.h"
#include "NSlib/Gfx/D3DStaticMesh.h"
#include "NSlib/Gfx/D3DTexture.h"
#include "NSlib/Gfx/Render/BuiltinShaders.h"
#include "NSlib/Phys/MeshShape.h"

#include "NSlib/Core/Types.h"
#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace NS
{
    std::optional<std::string> ResolveContentPath(const std::string& relative)
    {
        // ディレクトリトラバーサルの防止は ResolveUnder が持つ
        return OS::FileSystem::ResolveUnder(OS::FileSystem::ContentRoot(), relative);
    }

    namespace
    {
        struct BuiltinShape
        {
            const char* name;
            std::optional<float> slopeAngleDegrees;
            MeshGeometry (*make)(const BuiltinShape& shape);
        };

        [[nodiscard]] MeshGeometry MakeBuiltinSlope(const BuiltinShape& shape)
        {
            return MakeSlope(*shape.slopeAngleDegrees, Vector3{0.5f, 0.5f, 0.5f});
        }

        constexpr std::array<BuiltinShape, 8> BUILTIN_SHAPES = {{
            {"cube", std::nullopt, [](const BuiltinShape&) { return MakeCube(Vector3{0.5f, 0.5f, 0.5f}); }},
            {"sphere", std::nullopt, [](const BuiltinShape&) { return MakeSphere(0.5f); }},
            {"capsule", std::nullopt, [](const BuiltinShape&) { return MakeCapsule(0.5f, 0.5f); }},
            {"wedge45", 45.0f, MakeBuiltinSlope},
            {"wedge30", 30.0f, MakeBuiltinSlope},
            {"wedge22", 22.5f, MakeBuiltinSlope},
            {"wedge15", 15.0f, MakeBuiltinSlope},
            {"shadowQuad", std::nullopt, [](const BuiltinShape&) { return MakePlane(Vector2{0.5f, 0.5f}); }},
        }};

        constexpr std::string_view MISSING_MATERIAL_PATH = "Assets/Materials/missing.mat";
        // メッシュの素材にも .mat にも色テクスチャが無い時の白
        constexpr std::string_view WHITE_TEXTURE_PATH = "Assets/Textures/white.png";
        // 法線テクスチャの無い素材に差す、接線空間で真上を向いた法線
        constexpr std::string_view FLAT_NORMAL_TEXTURE_PATH = "Assets/Textures/flat_normal.png";
        // メッシュの素材の発光を入れる MaterialParams の項目の名前
        constexpr std::string_view EMISSIVE_PARAM_NAME = "emissive";

        [[nodiscard]] bool HasEmissive(const MeshMaterial& source)
        {
            return source.emissive.x > 0.0f || source.emissive.y > 0.0f || source.emissive.z > 0.0f;
        }

        // テクスチャのパスは .mat と同じく baseDir からの相対で、メッシュの素材のファイル名はメッシュのフォルダから引く
        [[nodiscard]] MaterialFileDesc MakeMeshMaterialFile(const MaterialFileDesc& base,
                                                            const MeshMaterial& source,
                                                            const std::string& meshFolder,
                                                            bool withEmissive)
        {
            MaterialFileDesc file = base;
            file.meshMaterials = false;
            // ファイルの素材が透ける (glTF の BLEND で透明度が 1 未満) 時は、不透明の .mat からでも混ぜて描く
            if (source.baseAlpha < 1.0f && file.blend == Gfx::BlendMode::Opaque)
            {
                file.blend = Gfx::BlendMode::Alpha;
            }
            if (file.textures.size() < 2u)
            {
                file.textures.resize(2u);
            }
            if (!source.baseColorTexture.empty())
            {
                file.textures[0] = OS::FileSystem::Combine(meshFolder, source.baseColorTexture);
            }
            else if (file.textures[0].empty())
            {
                file.textures[0] = std::string{WHITE_TEXTURE_PATH};
            }
            if (!source.normalTexture.empty())
            {
                file.textures[1] = OS::FileSystem::Combine(meshFolder, source.normalTexture);
            }
            else
            {
                file.textures[1] = std::string{FLAT_NORMAL_TEXTURE_PATH};
            }
            MaterialParamValue emissive{};
            emissive.numbers = {0.0, 0.0, 0.0};
            if (withEmissive)
            {
                emissive.numbers = {static_cast<double>(source.emissive.x),
                                    static_cast<double>(source.emissive.y),
                                    static_cast<double>(source.emissive.z)};
            }
            file.params[std::string{EMISSIVE_PARAM_NAME}] = std::move(emissive);
            return file;
        }

        [[nodiscard]] std::string NameKey(std::string_view name)
        {
            if (name.empty())
            {
                return {};
            }
            return OS::FileSystem::Normalize(name);
        }

        [[nodiscard]] std::string ClipKey(std::string_view name)
        {
            const std::size_t hash = name.find('#');
            if (hash == std::string_view::npos)
            {
                return NameKey(name);
            }
            return NameKey(name.substr(0, hash)) + std::string{name.substr(hash)};
        }

        template <class T, class Create>
        [[nodiscard]] T& FindOrAdd(std::map<std::string, std::unique_ptr<T>>& table,
                                   const std::string& key,
                                   Create create)
        {
            typename std::map<std::string, std::unique_ptr<T>>::iterator it = table.find(key);
            if (it == table.end())
            {
                std::unique_ptr<T> created = create();
                it = table.emplace(key, std::move(created)).first;
            }
            return *it->second;
        }

        [[nodiscard]] const BuiltinShape* FindBuiltinShape(std::string_view name) noexcept
        {
            for (const BuiltinShape& shape : BUILTIN_SHAPES)
            {
                if (name == shape.name)
                {
                    return &shape;
                }
            }
            return nullptr;
        }

        [[nodiscard]] std::vector<Phys::Triangle> MakeTriangles(const MeshGeometry& geom)
        {
            std::vector<Phys::Triangle> triangles;
            triangles.reserve(geom.indices.size() / 3);
            const std::size_t vertexCount = geom.vertices.size();
            for (std::size_t i = 0; i + 2 < geom.indices.size(); i += 3)
            {
                const uint32 a = geom.indices[i];
                const uint32 b = geom.indices[i + 1];
                const uint32 c = geom.indices[i + 2];
                if (a >= vertexCount || b >= vertexCount || c >= vertexCount)
                {
                    continue;
                }

                triangles.push_back(
                    Phys::Triangle{geom.vertices[a].position, geom.vertices[b].position, geom.vertices[c].position});
            }
            return triangles;
        }

        // Jolt の形は当たりを頼まれた時に 1 度だけ作る
        Phys::MeshShape* WithShape(Phys::MeshShape* collision)
        {
            if (collision != nullptr && collision->shape == nullptr)
            {
                collision->shape = Phys::CreateMeshShape(collision->triangles);
            }
            return collision;
        }

        [[nodiscard]] std::unique_ptr<Gfx::D3DStaticMesh> MakeStaticMesh(const MeshGeometry& geom)
        {
            Gfx::D3DStaticMeshDesc desc{};
            desc.vertices = geom.vertices.data();
            desc.vertexCount = geom.vertices.size();
            desc.indices = geom.indices.data();
            desc.indexCount = geom.indices.size();
            if (geom.hasBounds)
            {
                desc.precomputedBounds = &geom.bounds;
            }
            return Gfx::D3DStaticMesh::Create(desc);
        }

        // D3DDevice の無い場では作らずに黙る
        [[nodiscard]] std::unique_ptr<Gfx::D3DMesh> MakeDrawnMesh(const std::string& key, const MeshGeometry& geom)
        {
            std::unique_ptr<Gfx::D3DStaticMesh> mesh = MakeStaticMesh(geom);
            if (mesh == nullptr)
            {
                return nullptr;
            }
            if (!mesh->IsValid())
            {
                NS_LOG_ERROR("メッシュ {} を GPU に作れない。当たりだけ持つ", key);
                return nullptr;
            }
            return mesh;
        }

        [[nodiscard]] std::unique_ptr<Phys::MeshShape> MakeCollision(const MeshGeometry& geom)
        {
            std::unique_ptr<Phys::MeshShape> collision = std::make_unique<Phys::MeshShape>();
            collision->triangles = MakeTriangles(geom);
            return collision;
        }

        [[nodiscard]] std::unique_ptr<Mesh> CreateSkinnedMesh(const std::string& key, SkinnedMeshData skinned)
        {
            SkinnedMeshGeometry& geom = skinned.first;
            Anim::Skeleton& skeleton = skinned.second;
            if (geom.vertices.empty() || geom.indices.empty() || skeleton.BoneCount() == 0u)
            {
                return nullptr;
            }

            Gfx::D3DSkeletalMeshDesc desc{};
            desc.vertices = geom.vertices.data();
            desc.vertexCount = geom.vertices.size();
            desc.indices = geom.indices.data();
            desc.indexCount = geom.indices.size();
            std::unique_ptr<Gfx::D3DSkeletalMesh> mesh = Gfx::D3DSkeletalMesh::Create(desc);
            if (mesh != nullptr && !mesh->IsValid())
            {
                NS_LOG_ERROR("メッシュ {} を GPU に作れない。骨格だけ持つ", key);
                mesh = nullptr;
            }

            std::vector<BoneSphere> spheres =
                ComputeBoneSpheres(geom.vertices.data(), geom.vertices.size(), skeleton.BoneCount());
            std::unique_ptr<Mesh> created =
                std::make_unique<Mesh>(key, std::move(mesh), std::move(skeleton), std::move(spheres));
            created->SetSubMeshes(std::move(geom.subMeshes), std::move(geom.materials));
            return created;
        }

        [[nodiscard]] std::unique_ptr<Mesh> CreateStaticMesh(const std::string& key, MeshGeometry& geometry)
        {
            if (geometry.vertices.empty() || geometry.indices.empty())
            {
                return nullptr;
            }
            std::unique_ptr<Mesh> created =
                std::make_unique<Mesh>(key, MakeDrawnMesh(key, geometry), MakeCollision(geometry));
            created->SetSubMeshes(std::move(geometry.subMeshes), std::move(geometry.materials));
            return created;
        }

        [[nodiscard]] std::unique_ptr<Mesh> ReadMeshFile(const std::string& key)
        {
            const std::optional<std::string> path = ResolveContentPath(key);
            if (!path)
            {
                NS_LOG_ERROR("メッシュ {} は ContentRoot の外を指すので読まず、何も描かない", key);
                return nullptr;
            }
            const std::string compiledPath = *path + std::string{COMPILED_MESH_SUFFIX};
            // 読めない時は ReadAllBytes がパスと理由を書くので、ここでは中身の誤りだけを書く
            const std::optional<std::vector<std::byte>> bytes = OS::FileSystem::ReadAllBytes(compiledPath);
            if (!bytes)
            {
                return nullptr;
            }
            std::optional<CompiledMesh> mesh = LoadMeshData(*bytes);
            if (!mesh)
            {
                NS_LOG_ERROR("変換済みメッシュの形が誤り: {}。GlbConverter で変換し直す", compiledPath);
                return nullptr;
            }
            if (auto* skinned = std::get_if<SkinnedMeshData>(&*mesh))
            {
                return CreateSkinnedMesh(key, std::move(*skinned));
            }
            return CreateStaticMesh(key, std::get<MeshGeometry>(*mesh));
        }
    }

    AssetManager::AssetManager(std::string baseDir) noexcept : m_baseDir(std::move(baseDir)) {}
    AssetManager::~AssetManager() = default;

    namespace
    {
        AssetManager* g_currentAssets = nullptr;
    }

    AssetManager& AssetManager::Get() noexcept
    {
        if (g_currentAssets != nullptr)
        {
            return *g_currentAssets;
        }
        static AssetManager s_unregistered{OS::FileSystem::ContentRoot()};
        return s_unregistered;
    }

    AssetManagerScope::AssetManagerScope(AssetManager& assets) noexcept : m_previous(g_currentAssets)
    {
        g_currentAssets = &assets;
    }

    AssetManagerScope::~AssetManagerScope() noexcept
    {
        g_currentAssets = m_previous;
    }

    Shader* AssetManager::LoadShader(std::string_view path)
    {
        // 区切り文字や . / .. の表記揺れで同一ファイルが別キー扱いにならないよう正規化してから重複をまとめる
        const std::string key = OS::FileSystem::Normalize(path);
        return &FindOrAdd(m_shaders, key, [&key] {
            std::unique_ptr<Shader> shader = std::make_unique<Shader>(key);
            return shader;
        });
    }

    Gfx::BuiltinShaders AssetManager::LoadBuiltinShaders()
    {
        const std::string directory = OS::FileSystem::Combine(m_baseDir, "Shaders");
        const auto load = [this, &directory](std::string_view fileName) {
            return LoadShader(OS::FileSystem::Combine(directory, fileName))->D3D();
        };
        Gfx::BuiltinShaders shaders{};
        shaders.fullscreenVs = load("fade.vs.hlsl");
        shaders.fadePs = load("fade.ps.hlsl");
        shaders.fadeWipePs = load("fade_wipe.ps.hlsl");
        shaders.screenRectVs = load("ui_rect.vs.hlsl");
        shaders.screenRectPs = load("ui_rect.ps.hlsl");
        shaders.screenLineVs = load("ui_line.vs.hlsl");
        shaders.screenLinePs = load("ui_line.ps.hlsl");
        shaders.screenImageVs = load("ui_image.vs.hlsl");
        shaders.screenImagePs = load("ui_image.ps.hlsl");
        shaders.skyboxVs = load("skybox.vs.hlsl");
        shaders.skyboxPs = load("skybox.ps.hlsl");
        shaders.debugLineVs = load("debug_line.vs.hlsl");
        shaders.debugLinePs = load("debug_line.ps.hlsl");
        shaders.bloomThresholdPs = load("bloom_threshold.ps.hlsl");
        shaders.bloomDownPs = load("bloom_down.ps.hlsl");
        shaders.bloomUpPs = load("bloom_up.ps.hlsl");
        shaders.bloomCompositePs = load("bloom_composite.ps.hlsl");
        shaders.screenDistortionPs = load("screen_distortion.ps.hlsl");
        shaders.screenFlashPs = load("screen_flash.ps.hlsl");
        shaders.bodyMaskPs = load("body_mask.ps.hlsl");
        return shaders;
    }

    Texture* AssetManager::LoadTexture(std::string_view path)
    {
        const std::string key = OS::FileSystem::Normalize(path);
        return &FindOrAdd(m_textures, key, [&key] { return std::make_unique<Texture>(key); });
    }

    std::unique_ptr<Mesh> AssetManager::CreateMesh(const std::string& key)
    {
        // 空の名前は「メッシュを選んでいない」で、誤りではない
        if (key.empty())
        {
            return std::make_unique<Mesh>(key, nullptr, nullptr);
        }

        if (const BuiltinShape* shape = FindBuiltinShape(key))
        {
            const MeshGeometry geom = shape->make(*shape);
            return std::make_unique<Mesh>(key, MakeDrawnMesh(key, geom), MakeCollision(geom));
        }
        // 読めない名前の ERROR は ReadMeshFile が出す
        std::unique_ptr<Mesh> file = ReadMeshFile(key);
        if (file == nullptr)
        {
            return std::make_unique<Mesh>(key, nullptr, nullptr);
        }
        return file;
    }

    Mesh* AssetManager::LoadMesh(std::string_view name)
    {
        const std::string key = NameKey(name);
        return &FindOrAdd(m_meshes, key, [this, &key] { return CreateMesh(key); });
    }

    const Phys::MeshShape* AssetManager::LoadMeshShape(std::string_view name)
    {
        return WithShape(LoadMesh(name)->Collision());
    }

    const AnimSource* AssetManager::GetOrLoadAnimationSource(std::string_view path)
    {
        const std::string key = OS::FileSystem::Normalize(path);
        if (const std::map<std::string, std::unique_ptr<AnimSource>>::iterator it = m_animationSources.find(key);
            it != m_animationSources.end())
        {
            return it->second.get();
        }

        const std::string compiledPath = key + std::string{COMPILED_ANIM_SUFFIX};
        // 読めない時は ReadAllBytes がパスと理由を書くので、ここでは中身の誤りだけを書く
        const std::optional<std::vector<std::byte>> bytes = OS::FileSystem::ReadAllBytes(compiledPath);
        std::optional<AnimSource> source;
        if (bytes)
        {
            source = LoadAnimData(*bytes);
            if (!source)
            {
                NS_LOG_ERROR("変換済みアニメーションの形が誤り: {}。GlbConverter で変換し直す", compiledPath);
            }
        }
        if (!source)
        {
            // 壊れた path を負キャッシュし、毎回ディスクを読むのを防ぐ
            m_animationSources.emplace(key, nullptr);
            return nullptr;
        }

        std::unique_ptr<AnimSource> owned = std::make_unique<AnimSource>(std::move(*source));
        const AnimSource* raw = owned.get();
        m_animationSources.emplace(key, std::move(owned));
        return raw;
    }

    AnimClip* AssetManager::LoadAnimClip(std::string_view name)
    {
        const std::string key = ClipKey(name);
        return &FindOrAdd(m_animClips, key, [this, &key] { return CreateAnimClip(key); });
    }

    std::unique_ptr<AnimClip> AssetManager::CreateAnimClip(const std::string& key)
    {
        const std::string_view name = key;
        if (name.empty())
        {
            return std::make_unique<AnimClip>(std::string{}, nullptr);
        }
        const std::size_t hash = name.find('#');
        const std::string_view file = name.substr(0, hash);
        const std::optional<std::string> path = ResolveContentPath(std::string{file});
        if (!path)
        {
            NS_LOG_ERROR("クリップ {} は ContentRoot の外を指すので読まない", name);
            return std::make_unique<AnimClip>(std::string{name}, nullptr);
        }
        const AnimSource* source = GetOrLoadAnimationSource(*path);
        if (source == nullptr)
        {
            // 読めなかった理由は GetOrLoadAnimationSource が報告している
            return std::make_unique<AnimClip>(std::string{name}, nullptr);
        }
        if (hash == std::string_view::npos)
        {
            return std::make_unique<AnimClip>(std::string{name},
                                              std::make_unique<Anim::AnimClip>(source->animations.front()));
        }
        const std::string_view clipName = name.substr(hash + 1);
        for (const Anim::AnimClip& clip : source->animations)
        {
            if (clip.name == clipName)
            {
                return std::make_unique<AnimClip>(std::string{name}, std::make_unique<Anim::AnimClip>(clip));
            }
        }
        NS_LOG_ERROR("クリップ {} の動き {} がファイルに無い", name, clipName);
        return std::make_unique<AnimClip>(std::string{name}, nullptr);
    }

    std::span<const std::string_view> AssetManager::BuiltinMeshNames() noexcept
    {
        static constexpr std::array<std::string_view, BUILTIN_SHAPES.size()> names = [] {
            std::array<std::string_view, BUILTIN_SHAPES.size()> result{};
            for (std::size_t i = 0; i < BUILTIN_SHAPES.size(); ++i)
            {
                result[i] = BUILTIN_SHAPES[i].name;
            }
            return result;
        }();
        return names;
    }

    std::string_view AssetManager::DefaultMaterialPath() noexcept
    {
        return "Assets/Materials/default.mat";
    }

    Material* AssetManager::LoadMaterial(std::string_view name)
    {
        const std::string key = NameKey(name);
        return &FindOrAdd(m_materials, key, [this, &key] { return ReadMaterial(key); });
    }

    std::unique_ptr<Material> AssetManager::ReadMaterial(const std::string& key)
    {
        // 空の名前は「マテリアルを選んでいない」で、誤りではない
        if (key.empty())
        {
            std::unique_ptr<Material> material = std::make_unique<Material>(key);
            material->SetStandIn(LoadMaterial(DefaultMaterialPath()));
            return material;
        }
        const std::optional<std::string> path = ResolveContentPath(key);
        if (!path)
        {
            NS_LOG_ERROR("マテリアル {} は ContentRoot の外を指すので読まず、ピンクで描く", key);
            return MakeUnreadableMaterial(key);
        }
        const std::optional<std::string> text = OS::FileSystem::ReadAllText(*path);
        if (!text)
        {
            return MakeUnreadableMaterial(key);
        }
        MaterialFileDesc fileDesc{};
        std::string parseError;
        if (!ParseMaterialJson(*text, fileDesc, parseError))
        {
            NS_LOG_ERROR("マテリアル {} の中身が壊れている ({}) ので、ピンクで描く", key, parseError);
            return MakeUnreadableMaterial(key);
        }
        return CreateMaterial(key, std::move(fileDesc));
    }

    std::unique_ptr<Material> AssetManager::MakeUnreadableMaterial(const std::string& key)
    {
        std::unique_ptr<Material> material = std::make_unique<Material>(key);
        if (key != MISSING_MATERIAL_PATH)
        {
            material->SetStandIn(LoadMaterial(MISSING_MATERIAL_PATH));
        }
        return material;
    }

    std::unique_ptr<Material> AssetManager::CreateMaterial(std::string_view name, MaterialFileDesc file)
    {
        const MaterialSources sources = LoadMaterialSources(file);
        return std::make_unique<Material>(
            std::string{name}, std::move(file), sources.vertexShader, sources.pixelShader, sources.textures);
    }

    AssetManager::MaterialSources AssetManager::LoadMaterialSources(const MaterialFileDesc& file)
    {
        // 相対 path は構築時の baseDir 基準で解決する
        MaterialSources sources{};
        sources.vertexShader = LoadShader(OS::FileSystem::Combine(m_baseDir, file.vertexShader));
        sources.pixelShader = LoadShader(OS::FileSystem::Combine(m_baseDir, file.pixelShader));
        sources.textures.reserve(file.textures.size());
        for (const std::string& texture : file.textures)
        {
            sources.textures.push_back(LoadTexture(OS::FileSystem::Combine(m_baseDir, texture)));
        }
        return sources;
    }

    const MeshMaterialSet* AssetManager::LoadMeshMaterials(const Material& base, const Mesh& mesh)
    {
        if (base.IsEmpty() || !base.File().meshMaterials || mesh.SubMeshes().empty() || mesh.Materials().empty())
        {
            return nullptr;
        }
        const std::string key = base.Path() + "|" + mesh.Path();
        return &FindOrAdd(m_meshMaterialSets, key, [this, &base, &mesh] {
            std::unique_ptr<MeshMaterialSet> set = std::make_unique<MeshMaterialSet>();
            set->base = &base;
            set->mesh = &mesh;
            FillMeshMaterials(*set);
            return set;
        });
    }

    void AssetManager::FillMeshMaterials(MeshMaterialSet& set)
    {
        NS_ASSERT(set.base != nullptr && set.mesh != nullptr, "組の元の .mat かメッシュが無い");
        set.owned.clear();
        set.lit.clear();
        set.plain.clear();
        const MaterialFileDesc& baseFile = set.base->File();
        const std::string meshFolder = OS::FileSystem::ParentDirectory(set.mesh->Path());
        for (const MeshMaterial& source : set.mesh->Materials())
        {
            const std::string name = set.base->Path() + "#" + source.name;
            set.owned.push_back(CreateMaterial(name, MakeMeshMaterialFile(baseFile, source, meshFolder, true)));
            const Material* lit = set.owned.back().get();
            const Material* plain = lit;
            if (HasEmissive(source))
            {
                set.owned.push_back(CreateMaterial(name, MakeMeshMaterialFile(baseFile, source, meshFolder, false)));
                plain = set.owned.back().get();
            }
            set.lit.push_back(lit);
            set.plain.push_back(plain);
        }
    }

    std::optional<std::string> AssetManager::MakeMaterialFileJson(const Material& material) const
    {
        if (material.IsEmpty())
        {
            return std::nullopt;
        }
        return MakeMaterialJson(material.File());
    }

    bool AssetManager::RebuildMaterial(Material& material)
    {
        if (material.IsEmpty())
        {
            return false;
        }
        const MaterialSources sources = LoadMaterialSources(material.File());
        // 元を作り直せない時 (シェーダーの誤りなど) は、元と同じく前の組で描き続ける
        if (!material.Rebuild(sources.vertexShader, sources.pixelShader, sources.textures))
        {
            return false;
        }
        // 素材ごとの組は作った時の .mat の値を写して持つので、元を書き換えたら写し直す
        for (std::pair<const std::string, std::unique_ptr<MeshMaterialSet>>& entry : m_meshMaterialSets)
        {
            if (entry.second->base == &material)
            {
                FillMeshMaterials(*entry.second);
            }
        }
        return true;
    }

    bool AssetManager::Reload(std::string_view path)
    {
        const std::string key = OS::FileSystem::Normalize(path);
        if (const std::map<std::string, std::unique_ptr<Shader>>::iterator it = m_shaders.find(key);
            it != m_shaders.end())
        {
            if (!it->second->Reload())
            {
                return false;
            }
            RebuildAllMaterials();
            return true;
        }
        NS_LOG_WARN("{} は読み込んでいないので読み直さない", key);
        return false;
    }

    std::size_t AssetManager::ReloadAllShaders()
    {
        std::size_t reloaded = 0;
        for (std::pair<const std::string, std::unique_ptr<Shader>>& entry : m_shaders)
        {
            if (entry.second->Reload())
            {
                ++reloaded;
            }
        }
        RebuildAllMaterials();
        return reloaded;
    }

    void AssetManager::RebuildAllMaterials()
    {
        // 作り直せないマテリアルは RebuildMaterial が WARN を出し、前の D3DMaterial で描き続ける。
        // 素材ごとの組は、元の .mat の RebuildMaterial が元の今の値で作り直す
        for (std::pair<const std::string, std::unique_ptr<Material>>& entry : m_materials)
        {
            (void)RebuildMaterial(*entry.second);
        }
    }

    void AssetManager::SetAudioDevice(Audio::AudioDevice* device) noexcept
    {
        // 前に読んだ音は前の装置で作ったか、音を作っていないので、読む前にだけ渡す
        NS_ASSERT(m_soundClips.empty(), "音を読んだ後に装置を替えた");
        m_audioDevice = device;
    }

    Sound* AssetManager::LoadSound(std::string_view path)
    {
        const std::string key = NameKey(path);
        return &FindOrAdd(m_soundClips, key, [this, &key]() -> std::unique_ptr<Sound> {
            if (m_audioDevice == nullptr || key.empty())
            {
                return std::make_unique<Sound>(key, nullptr);
            }
            const std::optional<std::string> file = ResolveContentPath(key);
            if (!file)
            {
                NS_LOG_ERROR("音 {} は ContentRoot の外を指すので読まない", key);
                return std::make_unique<Sound>(key, nullptr);
            }
            // 読めない理由は Audio::XA2Sound が ERROR で出す
            return std::make_unique<Sound>(key, std::make_unique<Audio::XA2Sound>(m_audioDevice, *file));
        });
    }

    Effect* AssetManager::LoadEffect(std::string_view path)
    {
        const std::string key = NameKey(path);
        return &FindOrAdd(m_effects, key, [this, &key]() -> std::unique_ptr<Effect> {
            if (key.empty())
            {
                return std::make_unique<Effect>(key, nullptr);
            }
            const std::optional<std::string> file = ResolveContentPath(key);
            if (!file)
            {
                NS_LOG_ERROR("エフェクト {} は ContentRoot の外を指すので読まない", key);
                return std::make_unique<Effect>(key, nullptr);
            }
            return std::make_unique<Effect>(key, Gfx::D3DEffect::LoadFromFile(*file));
        });
    }

    void AssetManager::Clear() noexcept
    {
        m_effects.clear();
        // 音は装置の声を持つので、装置を壊す Application より先にここで捨てる
        m_soundClips.clear();
        // material は shader / texture を参照するので先に解放する
        m_meshMaterialSets.clear();
        m_materials.clear();
        m_textures.clear();
        m_shaders.clear();
        m_meshes.clear();
        m_animClips.clear();
        m_animationSources.clear();
    }
}
