#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/Audio/SoundSystem.h"
#include "NSlib/Core/Types.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/SubObjEntry.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/Core/Windows/Filesystem.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace NS
{
    namespace
    {
        constexpr int WORLD_PARENT_POSE_VERSION = 10;
        constexpr int FORMAT_VERSION = 11;

        constexpr std::size_t MAX_SCENE_FILE_BYTES = 16u * 1024u * 1024u;
        constexpr std::size_t MAX_ACTOR_COUNT = 100'000u;

        // ファイルのアクター 1 体を、知っているフィールドだけの形へ整える
        nlohmann::json NormalizeActorJson(const nlohmann::json& json)
        {
            nlohmann::json object = MakeActorJson();
            if (!json.is_object())
            {
                return object;
            }
            WriteActorHeader(object, ReadActorHeader(json));
            nlohmann::json& parts = ActorJsonSubObjs(object);
            const nlohmann::json& source = ActorJsonSubObjs(json);
            for (nlohmann::json::const_iterator part = source.begin(); part != source.end(); ++part)
            {
                if (part.value().is_object())
                {
                    parts[part.key()] = part.value();
                }
            }
            return object;
        }

        void WriteRefsByName(nlohmann::json& scene)
        {
            nlohmann::json& objects = SceneJsonActors(scene);
            std::unordered_map<std::string, int> counts;
            std::unordered_map<uint32, std::string> names;
            for (const nlohmann::json& object : objects)
            {
                ++counts[std::string{ActorJsonName(object)}];
            }
            for (const nlohmann::json& object : objects)
            {
                const std::string name{ActorJsonName(object)};
                if (!name.empty() && counts[name] == 1)
                {
                    names.emplace(ActorJsonId(object), name);
                }
            }
            for (nlohmann::json& object : objects)
            {
                ForEachRefValue(object, [&names](nlohmann::json& ref) {
                    if (!ref.is_number_unsigned())
                    {
                        return;
                    }
                    const std::unordered_map<uint32, std::string>::const_iterator found =
                        names.find(ref.get<uint32>());
                    if (found != names.end())
                    {
                        ref = found->second;
                    }
                });
            }
        }

        [[nodiscard]] std::size_t ReadRefsByName(nlohmann::json& scene)
        {
            nlohmann::json& objects = SceneJsonActors(scene);
            std::unordered_map<std::string, uint32> ids;
            for (const nlohmann::json& object : objects)
            {
                ids.emplace(std::string{ActorJsonName(object)}, ActorJsonId(object));
            }
            std::size_t missing = 0;
            for (nlohmann::json& object : objects)
            {
                ForEachRefValue(object, [&ids, &missing](nlohmann::json& ref) {
                    if (!ref.is_string())
                    {
                        return;
                    }
                    const std::unordered_map<std::string, uint32>::const_iterator found =
                        ids.find(ref.get<std::string>());
                    if (found == ids.end())
                    {
                        ref = 0u;
                        ++missing;
                    }
                    else
                    {
                        ref = found->second;
                    }
                });
            }
            return missing;
        }

    }

    nlohmann::json MakeSceneJson()
    {
        nlohmann::json scene = nlohmann::json::object();
        scene["version"] = FORMAT_VERSION;
        WriteSceneEnvironment(scene, SceneEnvironment{});
        scene["objects"] = nlohmann::json::array();
        scene["nextObjectId"] = 1u;
        return scene;
    }

    bool SceneJsonUsesWorldParentPoses(const nlohmann::json& scene) noexcept
    {
        const nlohmann::json* version = FindFieldValue(scene, "version");
        return version != nullptr && *version == WORLD_PARENT_POSE_VERSION;
    }

    const nlohmann::json& SceneJsonActors(const nlohmann::json& scene) noexcept
    {
        static const nlohmann::json EMPTY = nlohmann::json::array();
        const nlohmann::json* objects = FindFieldValue(scene, "objects");
        if (objects == nullptr || !objects->is_array())
        {
            return EMPTY;
        }
        return *objects;
    }

    nlohmann::json& SceneJsonActors(nlohmann::json& scene)
    {
        if (!scene.is_object())
        {
            scene = MakeSceneJson();
        }
        nlohmann::json& objects = scene["objects"];
        if (!objects.is_array())
        {
            objects = nlohmann::json::array();
        }
        return objects;
    }

    uint32 SceneJsonNextActorId(const nlohmann::json& scene) noexcept
    {
        return FieldUnsigned(scene, "nextObjectId", 1);
    }

    void SetSceneJsonNextActorId(nlohmann::json& scene, uint32 nextObjectId)
    {
        if (!scene.is_object())
        {
            scene = MakeSceneJson();
        }
        scene["nextObjectId"] = nextObjectId;
    }

    float ClampMusicVolume(float volume) noexcept
    {
        // Clamp は非数を止めないので、先に弾く
        if (!std::isfinite(volume))
        {
            return SceneEnvironment{}.musicVolume;
        }
        return Clamp(volume, 0.0f, 1.0f);
    }

    float ValidSoundFullVolumeDistance(float meters) noexcept
    {
        if (!Audio::SoundSystem::IsUsableFullVolumeDistance(meters))
        {
            return SceneEnvironment{}.soundFullVolumeDistance;
        }
        return meters;
    }

    SceneEnvironment ReadSceneEnvironment(const nlohmann::json& scene)
    {
        SceneEnvironment environment{};
        const nlohmann::json* found = FindFieldValue(scene, "environment");
        if (found == nullptr || !found->is_object())
        {
            return environment;
        }
        (void)ApplyReflectedFields(&environment, *SceneEnvironment::StaticReflection(), *found);
        environment.musicVolume = ClampMusicVolume(environment.musicVolume);
        environment.soundFullVolumeDistance = ValidSoundFullVolumeDistance(environment.soundFullVolumeDistance);
        return environment;
    }

    void WriteSceneEnvironment(nlohmann::json& scene, const SceneEnvironment& environment)
    {
        if (!scene.is_object())
        {
            scene = MakeSceneJson();
        }
        nlohmann::json out = SerializeReflectedFields(&environment, *SceneEnvironment::StaticReflection());
        scene["environment"] = std::move(out);
    }

    std::string SceneJsonSkybox(const nlohmann::json& scene)
    {
        return ReadSceneEnvironment(scene).skybox;
    }

    uint32 NextFreeActorId(const nlohmann::json& scene) noexcept
    {
        uint32 next = std::max(SceneJsonNextActorId(scene), 1u);
        for (const nlohmann::json& object : SceneJsonActors(scene))
        {
            next = std::max(next, ActorJsonId(object) + 1);
        }
        return next;
    }

    std::size_t FindActorIndexById(const nlohmann::json& scene, uint32 id) noexcept
    {
        if (id == NO_ACTOR_ID)
        {
            return NO_ACTOR_INDEX;
        }
        const nlohmann::json& objects = SceneJsonActors(scene);
        for (std::size_t i = 0; i < objects.size(); ++i)
        {
            if (ActorJsonId(objects[i]) == id)
            {
                return i;
            }
        }
        return NO_ACTOR_INDEX;
    }

    namespace
    {
        // ファイルの参照は名前で書くので、名前が 1 つに決まることを保存と読込が当てにする
        void EnsureUniqueActorNames(nlohmann::json& scene)
        {
            nlohmann::json& objects = SceneJsonActors(scene);
            std::unordered_set<std::string> used;
            std::vector<nlohmann::json*> pending;
            for (nlohmann::json& object : objects)
            {
                const std::string name{ActorJsonName(object)};
                if (name.empty() || !used.insert(name).second)
                {
                    pending.push_back(&object);
                }
            }
            for (nlohmann::json* object : pending)
            {
                const std::string name = MakeUniqueActorName(ActorJsonName(*object), used);
                SetActorJsonName(*object, name);
                used.insert(name);
            }
        }

        std::size_t PruneDanglingActorRefs(nlohmann::json& scene)
        {
            nlohmann::json& objects = SceneJsonActors(scene);
            std::unordered_set<uint32> ids;
            for (const nlohmann::json& object : objects)
            {
                ids.insert(ActorJsonId(object));
            }
            std::size_t pruned = 0;
            for (nlohmann::json& object : objects)
            {
                ForEachRefValue(object, [&ids, &pruned](nlohmann::json& ref) {
                    if (!ref.is_number_unsigned())
                    {
                        return;
                    }
                    const uint32 id = ref.get<uint32>();
                    if (id == 0 || ids.contains(id))
                    {
                        return;
                    }
                    ref = 0u;
                    ++pruned;
                });
            }
            return pruned;
        }

    }

    void EnsureUniqueActorIds(nlohmann::json& scene)
    {
        nlohmann::json& objects = SceneJsonActors(scene);
        uint32 nextObjectId = NextFreeActorId(scene);
        std::unordered_set<uint32> seen;
        for (nlohmann::json& object : objects)
        {
            const uint32 id = ActorJsonId(object);
            if (id == 0 || !seen.insert(id).second)
            {
                const uint32 fresh = nextObjectId++;
                SetActorJsonId(object, fresh);
                seen.insert(fresh);
            }
        }
        SetSceneJsonNextActorId(scene, nextObjectId);
        EnsureUniqueActorNames(scene);
    }

    std::string MakeUniqueActorName(std::string_view base, const std::unordered_set<std::string>& used)
    {
        std::string name{"Actor"};
        if (!base.empty())
        {
            name = std::string{base};
        }
        if (!used.contains(name))
        {
            return name;
        }
        for (uint32 n = 1;; ++n)
        {
            std::string candidate = name + "_" + std::to_string(n);
            if (!used.contains(candidate))
            {
                return candidate;
            }
        }
    }

    std::string SerializeSceneToJson(const nlohmann::json& scene)
    {
        nlohmann::json out = MakeSceneJson();
        // シーンをインスタンス化していない文書は、読込時の座標系でそのまま書く。
        if (SceneJsonUsesWorldParentPoses(scene))
        {
            out["version"] = WORLD_PARENT_POSE_VERSION;
        }
        WriteSceneEnvironment(out, ReadSceneEnvironment(scene));
        SetSceneJsonNextActorId(out, SceneJsonNextActorId(scene));
        out["objects"] = SceneJsonActors(scene);
        std::unordered_set<uint32> ids;
        for (const nlohmann::json& object : SceneJsonActors(out))
        {
            ids.insert(ActorJsonId(object));
        }
        for (nlohmann::json& object : SceneJsonActors(out))
        {
            EraseRefsWithoutTarget(object, ids);
        }
        WriteRefsByName(out);

        // 不正 UTF-8 は replace で握り、dump が例外を投げないようにして noexcept 経路を保つ
        return out.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
    }

    bool DeserializeSceneFromJson(nlohmann::json& outScene, std::string_view jsonText)
    {
        outScene = MakeSceneJson();

        const nlohmann::json root = nlohmann::json::parse(jsonText, nullptr, false);
        if (root.is_discarded())
        {
            NS_LOG_ERROR(Scene, "DeserializeSceneFromJson: JSON parse に失敗");
            return false;
        }
        if (!root.is_object())
        {
            NS_LOG_ERROR(Scene, "DeserializeSceneFromJson: ルートが object でない");
            return false;
        }

        // 小数の version が切り捨てで一致に化けないよう、version の形式検査だけは整数のみ受ける
        const nlohmann::json::const_iterator versionIt = root.find("version");
        if (versionIt == root.end() || !versionIt->is_number_integer() ||
            (*versionIt != FORMAT_VERSION && *versionIt != WORLD_PARENT_POSE_VERSION))
        {
            NS_LOG_ERROR(Scene, "DeserializeSceneFromJson: version 欄は整数の {} または {}", WORLD_PARENT_POSE_VERSION,
                         FORMAT_VERSION);
            return false;
        }
        outScene["version"] = *versionIt;

        const nlohmann::json& objects = SceneJsonActors(root);
        if (objects.size() > MAX_ACTOR_COUNT)
        {
            NS_LOG_ERROR(
                Scene, "DeserializeSceneFromJson: object 数 {} が上限 {} を超過", objects.size(), MAX_ACTOR_COUNT);
            return false;
        }
        nlohmann::json& outObjects = SceneJsonActors(outScene);
        for (const nlohmann::json& objectJson : objects)
        {
            outObjects.push_back(NormalizeActorJson(objectJson));
        }

        WriteSceneEnvironment(outScene, ReadSceneEnvironment(root));
        SetSceneJsonNextActorId(outScene, SceneJsonNextActorId(root));

        EnsureUniqueActorIds(outScene);
        const std::size_t missingNames = ReadRefsByName(outScene);
        if (missingNames > 0)
        {
            NS_LOG_WARN(Scene, "居ない名前を指す参照を {} 件未設定に戻した", missingNames);
        }

        // 手編集や参照先削除で宙に浮いた参照は入口で未設定へ戻す
        const std::size_t prunedRefs = PruneDanglingActorRefs(outScene);
        if (prunedRefs > 0)
        {
            NS_LOG_WARN(Scene, "存在しない object を指す参照を {} 件未設定に戻した", prunedRefs);
        }

        return true;
    }

    bool SaveSceneToJsonFile(const nlohmann::json& scene, std::string_view path) noexcept
    {
        const std::size_t objectCount = SceneJsonActors(scene).size();
        if (objectCount > MAX_ACTOR_COUNT)
        {
            NS_LOG_ERROR(Scene, "SaveSceneToJsonFile: object 数が上限超過 ({} > {})", objectCount, MAX_ACTOR_COUNT);
            return false;
        }
        const std::string text = SerializeSceneToJson(scene);
        if (text.size() > MAX_SCENE_FILE_BYTES)
        {
            NS_LOG_ERROR(Scene,
                         "SaveSceneToJsonFile: 出力 file が上限 ({} byte) を超過: {} byte",
                         MAX_SCENE_FILE_BYTES,
                         text.size());
            return false;
        }

        const std::byte* raw = reinterpret_cast<const std::byte*>(text.data());
        return OS::FileSystem::ReplaceAllBytes(path, std::span<const std::byte>(raw, text.size()));
    }

    bool LoadSceneFromJsonFile(nlohmann::json& outScene, std::string_view path) noexcept
    {
        outScene = MakeSceneJson();

        std::optional<std::string> textOpt = OS::FileSystem::ReadAllText(path);
        if (!textOpt.has_value())
        {
            return false;
        }

        if (textOpt->size() > MAX_SCENE_FILE_BYTES)
        {
            NS_LOG_ERROR(Scene,
                         "LoadSceneFromJsonFile: file が上限 ({} byte) を超えるので reject: {}",
                         MAX_SCENE_FILE_BYTES,
                         path);
            return false;
        }

        return DeserializeSceneFromJson(outScene, *textOpt);
    }

    namespace
    {
        constexpr std::size_t MIN_LEVEL_NAME_LENGTH = 1;
        constexpr std::size_t MAX_LEVEL_NAME_LENGTH = 200;

        constexpr std::array<std::string_view, 22> RESERVED_LEVEL_NAMES = {
            "CON",  "PRN",  "AUX",  "NUL",  "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7",
            "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"};

        [[nodiscard]] std::string ToUpperAscii(std::string_view text) noexcept
        {
            std::string upper;
            upper.reserve(text.size());
            for (char c : text)
            {
                upper.push_back(static_cast<char>(std::toupper(static_cast<uint8>(c))));
            }
            return upper;
        }

        [[nodiscard]] bool IsReservedLevelName(std::string_view name) noexcept
        {
            const std::string upper = ToUpperAscii(name);
            return std::find(RESERVED_LEVEL_NAMES.begin(), RESERVED_LEVEL_NAMES.end(), upper) !=
                   RESERVED_LEVEL_NAMES.end();
        }

        [[nodiscard]] std::string SanitizeLevelName(std::string_view name) noexcept
        {
            if (name.size() < MIN_LEVEL_NAME_LENGTH || name.size() > MAX_LEVEL_NAME_LENGTH)
            {
                return "";
            }
            for (char c : name)
            {
                const bool isAlnum = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
                const bool isAllowedPunct = (c == '_' || c == '-' || c == ' ');
                if (!isAlnum && !isAllowedPunct)
                {
                    return "";
                }
            }
            if (name.find("..") != std::string_view::npos)
            {
                return "";
            }
            if (name.front() == ' ' || name.back() == ' ')
            {
                return "";
            }
            if (IsReservedLevelName(name))
            {
                return "";
            }
            return std::string{name};
        }
    }

    std::string SanitizeLevelPath(std::string_view relativePath) noexcept
    {
        if (relativePath.empty())
        {
            return "";
        }

        std::string result;
        std::size_t start = 0;
        for (;;)
        {
            const std::size_t slash = relativePath.find('/', start);
            // 末尾セグメントは区切りが無いので文字列末尾まで
            const std::size_t end = std::min(slash, relativePath.size());
            const std::string_view segment = relativePath.substr(start, end - start);
            if (SanitizeLevelName(segment).empty())
            {
                return "";
            }
            if (!result.empty())
            {
                result.push_back('/');
            }
            result.append(segment);
            if (slash == std::string_view::npos)
            {
                break;
            }
            start = slash + 1;
        }
        return result;
    }

    std::string QualifyLevelPath(std::string_view sanitizedPath) noexcept
    {
        if (sanitizedPath.empty() || sanitizedPath.find('/') != std::string_view::npos)
        {
            return std::string{sanitizedPath};
        }
        return "Scenes/" + std::string{sanitizedPath};
    }

    std::optional<std::string> BuildLevelPath(std::string_view name) noexcept
    {
        const std::string safe = SanitizeLevelPath(name);
        if (safe.empty())
        {
            return std::nullopt;
        }
        return OS::FileSystem::ResolveUnder(OS::FileSystem::Combine(OS::FileSystem::ContentRoot(), "Assets"),
                                            QualifyLevelPath(safe) + ".scene");
    }

    std::string LevelNameOfScenePath(std::string_view scenePath) noexcept
    {
        constexpr std::string_view ASSETS_PREFIX = "Assets/";
        if (!scenePath.starts_with(ASSETS_PREFIX))
        {
            return "";
        }
        const std::string extension = OS::FileSystem::Extension(scenePath);
        if (ToUpperAscii(extension) != ".SCENE")
        {
            return "";
        }
        const std::string_view name =
            scenePath.substr(ASSETS_PREFIX.size(), scenePath.size() - ASSETS_PREFIX.size() - extension.size());
        return SanitizeLevelPath(name);
    }
}
