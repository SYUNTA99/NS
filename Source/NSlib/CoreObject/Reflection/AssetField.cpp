#include "NSlib/CoreObject/Reflection/AssetField.h"

#include "NSlib/CoreObject/Asset/AnimClip.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Effect.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/Asset/Mesh.h"
#include "NSlib/CoreObject/Asset/Sound.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Reflection/ReflectedSubObjs.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/SceneActor.h"

#include <string>

namespace NS
{
    namespace
    {
        const std::string NO_NAME;

        template <class T> const std::string& PathOrEmpty(const T* field) noexcept
        {
            if (field == nullptr)
            {
                return NO_NAME;
            }
            return field->Path();
        }
    }

    void LoadAssetField(Mesh*& field, std::string_view name)
    {
        field = AssetManager::Get().LoadMesh(name);
    }

    void LoadAssetField(Material*& field, std::string_view name)
    {
        field = AssetManager::Get().LoadMaterial(name);
    }

    void LoadAssetField(AnimClip*& field, std::string_view name)
    {
        field = AssetManager::Get().LoadAnimClip(name);
    }

    void LoadAssetField(Effect*& field, std::string_view name)
    {
        field = AssetManager::Get().LoadEffect(name);
    }

    void LoadAssetField(Sound*& field, std::string_view name)
    {
        field = AssetManager::Get().LoadSound(name);
    }

    void LoadAssetField(std::vector<MaterialSlot>& field)
    {
        for (MaterialSlot& slot : field)
        {
            LoadAssetField(slot.material, AssetFieldName(slot.material));
        }
    }

    void LoadMeshMaterials(const MeshMaterialSet*& field, const Material* base, const Mesh* mesh)
    {
        field = nullptr;
        if (base == nullptr || mesh == nullptr)
        {
            return;
        }
        field = AssetManager::Get().LoadMeshMaterials(*base, *mesh);
    }

    const std::string& AssetFieldName(const Mesh* field) noexcept
    {
        return PathOrEmpty(field);
    }

    const std::string& AssetFieldName(const Material* field) noexcept
    {
        return PathOrEmpty(field);
    }

    const std::string& AssetFieldName(const AnimClip* field) noexcept
    {
        return PathOrEmpty(field);
    }

    const std::string& AssetFieldName(const Effect* field) noexcept
    {
        return PathOrEmpty(field);
    }

    const std::string& AssetFieldName(const Sound* field) noexcept
    {
        return PathOrEmpty(field);
    }

    void LoadAssetFields(SceneActor* actor)
    {
        NS_ASSERT(actor != nullptr, "アクターが null");
        ForEachReflectedSubObj(actor, [](const SubObjInfo&, Object* subObj) {
            const ReflectionInfo* info = subObj->GetReflection();
            if (info == nullptr)
            {
                return;
            }
            for (std::size_t i = 0; i < info->fieldCount; ++i)
            {
                const FieldDesc& field = info->fields[i];
                if ((field.type == FieldType::Asset || field.type == FieldType::MaterialSlots) && field.load != nullptr)
                {
                    field.load(subObj);
                }
            }
        });
    }
}
