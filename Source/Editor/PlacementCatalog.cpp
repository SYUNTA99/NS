#include "Editor/PlacementCatalog.h"

#include "Editor/EditorActors.h"

#include "NSlib/CoreObject/ActorInitInfo.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/ActorBuilder.h"
#include "NSlib/CoreObject/Reflection/ReflectedSubObjs.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/SceneActor.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace NS
{
    namespace Ed
    {
        namespace
        {
            // 地形のサブオブジェクトのひな形は、.actor に任せるフィールドのほかにメッシュのフィールドだけを持つ
            [[nodiscard]] nlohmann::json PartsPrototypeOf(SceneActor& actor, std::string_view meshName)
            {
                nlohmann::json prototype = MakePrototypeJson(&actor);
                Model* model = actor.ModelSubObj();
                if (model == nullptr)
                {
                    return prototype;
                }
                model->SetMeshRef(meshName);
                const nlohmann::json fields = SerializeSubObjFields(model);
                const ReflectionInfo* info = model->GetReflection();
                ForEachReflectedSubObj(&actor, [&](const SubObjInfo& row, Object* subObj) {
                    if (subObj != model)
                    {
                        return;
                    }
                    nlohmann::json& part = ActorJsonSubObjs(prototype)[row.key];
                    for (std::size_t i = 0; i < info->fieldCount; ++i)
                    {
                        const FieldDesc& field = info->fields[i];
                        if (field.assetKind == AssetKind::Mesh)
                        {
                            part[field.name] = fields[field.name];
                        }
                    }
                });
                return prototype;
            }

            [[nodiscard]] PlacementItem MakePartsItem(std::string_view label,
                                                      std::string_view actorFileName,
                                                      std::string_view className,
                                                      std::string_view meshName)
            {
                const std::unique_ptr<SceneActor> actor =
                    CreateActorOfClass(className, ActorInitInfo{.actorFile = actorFileName});
                return PlacementItem{std::string(label), PartsPrototypeOf(*actor, meshName)};
            }
        }

        std::vector<PlacementItem> PlacementItems()
        {
            // .actor はテストが敷いた物や置き場の差し替えで変わるので、キャッシュを持たずに毎回組む
            ActorFileLibrary& library = ActorFileLibrary::Get();
            std::vector<PlacementItem> items;
            for (const std::string& name : library.Names())
            {
                // 置けるのは NS_PLACEABLE で登録したクラスの .actor だけ
                const std::string className = library.ClassNameOf(name);
                const TypeRegistry::Entry* entry = TypeRegistry::Get().Find(className);
                if (entry == nullptr || entry->label == nullptr)
                {
                    continue;
                }
                // 型から作る地形のサブオブジェクトと同じ .actor だけを、メッシュの形ごとに並べる
                if (name != "MapPartsActor")
                {
                    items.push_back(PlacementItem{name, MakePrototypeJson(name)});
                    continue;
                }

                items.push_back(MakePartsItem(PARTS_CUBE_LABEL, name, className, "cube"));
                items.push_back(MakePartsItem("地形の部品 (球)", name, className, "sphere"));
                items.push_back(MakePartsItem(PARTS_SLOPE_LABEL, name, className, "wedge45"));
            }
            return items;
        }

        std::optional<PlacementItem> FindPlacementItem(std::string_view label)
        {
            std::vector<PlacementItem> items = PlacementItems();
            const std::vector<PlacementItem>::iterator it = std::ranges::find(items, label, &PlacementItem::label);
            if (it == items.end())
            {
                return std::nullopt;
            }
            return std::move(*it);
        }

        nlohmann::json MakeMeshPartsPrototype(std::string_view meshRef)
        {
            const TypeRegistry::Entry* entry = TypeRegistry::Get().Find("MapPartsActor");
            if (entry == nullptr || entry->create == nullptr)
            {
                return MakeActorJson();
            }
            // 型から作るのでクラスと同じ名前の .actor を敷く
            const std::unique_ptr<SceneActor> actor = CreateActorOfClass(entry->className);
            return PartsPrototypeOf(*actor, meshRef);
        }
    }
}
