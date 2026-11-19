#include "Editor/ActionPreview.h"

#include "Editor/EditorActors.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/Reflection/ClassObjEntry.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <utility>

namespace NS
{
    namespace Ed
    {
        namespace
        {
            // 1 つの仮の物を読む。読めなければ理由を返す
            std::optional<std::string> ReadProp(const nlohmann::json& json, PreviewProp& outProp)
            {
                if (!json.is_object())
                {
                    return "仮の物がオブジェクトでない";
                }
                outProp.actorFile = FieldString(json, "actor", "");
                if (outProp.actorFile.empty())
                {
                    return "仮の物の actor が空";
                }
                const nlohmann::json* offset = FindFieldValue(json, "offset");
                const nlohmann::json* rotation = FindFieldValue(json, "rotation");
                const nlohmann::json* scale = FindFieldValue(json, "scale");
                if ((offset != nullptr && !ReadVector3(*offset, outProp.offset)) ||
                    (rotation != nullptr && !ReadVector3(*rotation, outProp.rotationDegrees)) ||
                    (scale != nullptr && !ReadVector3(*scale, outProp.scale)))
                {
                    return "仮の物の offset・rotation・scale が数 3 つの配列でない";
                }
                return std::nullopt;
            }
        } // namespace

        bool AddPropsToScene(nlohmann::json& scene,
                             uint32 leadActorId,
                             std::span<const PreviewProp> props,
                             std::string& outError)
        {
            if (props.empty())
            {
                return true;
            }
            const std::size_t leadIndex = FindActorIndexById(scene, leadActorId);
            if (leadIndex == k_NoActorIndex)
            {
                outError = "仮の物を置く基準のアクターがシーンに居ない。直している .actor のアクターをシーンに置く";
                return false;
            }
            for (const PreviewProp& prop : props)
            {
                if (prop.actorFile.empty())
                {
                    outError = "仮の物の .actor の名前が空";
                    return false;
                }
            }
            const Vector3 leadPosition = ActorJsonPosition(SceneJsonActors(scene)[leadIndex]);
            uint32 nextId = NextFreeActorId(scene);
            for (const PreviewProp& prop : props)
            {
                nlohmann::json actor = MakeActorJson();
                SetActorJsonId(actor, nextId);
                SetActorJsonFile(actor, prop.actorFile);
                SetActorJsonPosition(actor, leadPosition + prop.offset);
                SetActorJsonRotation(actor, EulerDegreesToQuaternion(prop.rotationDegrees));
                SetActorJsonScale(actor, prop.scale);
                SceneJsonActors(scene).push_back(std::move(actor));
                ++nextId;
            }
            SetSceneJsonNextActorId(scene, nextId);
            return true;
        }

        nlohmann::json PropsToJson(std::span<const PreviewProp> props)
        {
            nlohmann::json list = nlohmann::json::array();
            for (const PreviewProp& prop : props)
            {
                nlohmann::json item = nlohmann::json::object();
                item["actor"] = prop.actorFile;
                item["offset"] = MakeVector3Json(prop.offset);
                item["rotation"] = MakeVector3Json(prop.rotationDegrees);
                item["scale"] = MakeVector3Json(prop.scale);
                list.push_back(std::move(item));
            }
            nlohmann::json json = nlohmann::json::object();
            json["props"] = std::move(list);
            return json;
        }

        std::optional<std::vector<PreviewProp>> PropsFromJson(const nlohmann::json& json, std::string& outError)
        {
            const nlohmann::json* list = FindFieldValue(json, "props");
            if (list == nullptr || !list->is_array())
            {
                outError = "props の配列が無い";
                return std::nullopt;
            }
            std::vector<PreviewProp> props;
            props.reserve(list->size());
            for (std::size_t i = 0; i < list->size(); ++i)
            {
                PreviewProp prop;
                if (const std::optional<std::string> reason = ReadProp((*list)[i], prop))
                {
                    outError = std::format("仮の物の {} 個目: {}", i + 1, *reason);
                    return std::nullopt;
                }
                props.push_back(std::move(prop));
            }
            return props;
        }

        bool PreviewItemFilter::Shows(const PreviewItemRef& item) const noexcept
        {
            if (only.has_value() && !(*only == item))
            {
                return false;
            }
            return std::find(off.begin(), off.end(), item) == off.end();
        }

        std::vector<ActorActionInfo> FilterActions(std::vector<ActorActionInfo> actions,
                                                   const PreviewItemFilter& filter)
        {
            for (ActorActionInfo& action : actions)
            {
                std::vector<ActorActionEvent> shown;
                for (std::size_t i = 0; i < action.events.size(); ++i)
                {
                    if (filter.Shows(PreviewItemRef{.isSet = false, .name = action.name, .index = i}))
                    {
                        shown.push_back(std::move(action.events[i]));
                    }
                }
                action.events = std::move(shown);
            }
            return actions;
        }

        std::vector<HitReactionSet> FilterSets(std::vector<HitReactionSet> sets, const PreviewItemFilter& filter)
        {
            for (HitReactionSet& set : sets)
            {
                std::vector<HitReactionEntry> shown;
                for (std::size_t i = 0; i < set.entries.size(); ++i)
                {
                    if (filter.Shows(PreviewItemRef{.isSet = true, .name = set.name, .index = i}))
                    {
                        shown.push_back(std::move(set.entries[i]));
                    }
                }
                set.entries = std::move(shown);
            }
            return sets;
        }

        std::string PreviewPropsPath(std::string_view directory, std::string_view actorFile)
        {
            return OS::FileSystem::Combine(directory, std::string{actorFile} + ".preview.json");
        }

        bool SavePreviewProps(std::string_view path, std::span<const PreviewProp> props)
        {
            const std::string text = PropsToJson(props).dump(2) + "\n";
            return OS::FileSystem::WriteAllBytes(path, std::as_bytes(std::span{text.data(), text.size()}));
        }

        std::optional<std::vector<PreviewProp>> LoadPreviewProps(std::string_view path, std::string& outError)
        {
            const std::optional<std::string> text = OS::FileSystem::ReadAllText(path);
            if (!text.has_value())
            {
                outError = std::format("{} を読めなかった", path);
                return std::nullopt;
            }
            const nlohmann::json json = nlohmann::json::parse(*text, nullptr, false);
            if (json.is_discarded())
            {
                outError = std::format("{} が JSON として読めない", path);
                return std::nullopt;
            }
            return PropsFromJson(json, outError);
        }
    } // namespace Ed
} // namespace NS
