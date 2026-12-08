#pragma once

#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace NS
{
    class Effect;
    class AnimClip;
    class Material;
    class Mesh;
    class Sound;
    struct MeshMaterialSet;

    //! メッシュのマテリアルの名前 (スロット) と、その範囲を描く .mat
    struct MaterialSlot
    {
        std::string name;
        Material* material = nullptr;

        [[nodiscard]] bool operator==(const MaterialSlot& other) const = default;
    };

    template <class T> struct IsAssetPointer : std::false_type
    {};
    template <> struct IsAssetPointer<Mesh*> : std::true_type
    {};
    template <> struct IsAssetPointer<Material*> : std::true_type
    {};
    template <> struct IsAssetPointer<AnimClip*> : std::true_type
    {};
    template <> struct IsAssetPointer<Effect*> : std::true_type
    {};
    template <> struct IsAssetPointer<Sound*> : std::true_type
    {};

    void LoadAssetField(Mesh*& field, std::string_view name);
    void LoadAssetField(Material*& field, std::string_view name);
    void LoadAssetField(AnimClip*& field, std::string_view name);
    void LoadAssetField(Effect*& field, std::string_view name);
    void LoadAssetField(Sound*& field, std::string_view name);
    //! スロットごとの .mat を、読んだ時のパスで引き直す
    void LoadAssetField(std::vector<MaterialSlot>& field);
    //! base と mesh の組で、メッシュの素材ごとの Material の組を引く。当てはまらない時は nullptr にする
    void LoadMeshMaterials(const MeshMaterialSet*& field, const Material* base, const Mesh* mesh);

    [[nodiscard]] const std::string& AssetFieldName(const Mesh* field) noexcept;
    [[nodiscard]] const std::string& AssetFieldName(const Material* field) noexcept;
    [[nodiscard]] const std::string& AssetFieldName(const AnimClip* field) noexcept;
    [[nodiscard]] const std::string& AssetFieldName(const Effect* field) noexcept;
    [[nodiscard]] const std::string& AssetFieldName(const Sound* field) noexcept;

    class SceneActor;

    void LoadAssetFields(SceneActor* actor);
}
