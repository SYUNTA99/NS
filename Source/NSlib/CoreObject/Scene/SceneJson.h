#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"

#pragma warning(push, 0)
#include "ThirdParty/nlohmann/json.hpp"
#pragma warning(pop)

#include "NSlib/Core/Types.h"
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>


namespace NS
{
    [[nodiscard]] nlohmann::json MakeSceneJson();
    [[nodiscard]] bool SceneJsonUsesWorldParentPoses(const nlohmann::json& scene) noexcept;

    [[nodiscard]] const nlohmann::json& SceneJsonActors(const nlohmann::json& scene) noexcept;
    [[nodiscard]] nlohmann::json& SceneJsonActors(nlohmann::json& scene);

    [[nodiscard]] uint32 SceneJsonNextActorId(const nlohmann::json& scene) noexcept;
    void SetSceneJsonNextActorId(nlohmann::json& scene, uint32 nextObjectId);

    [[nodiscard]] uint32 NextFreeActorId(const nlohmann::json& scene) noexcept;

    struct SceneEnvironment
    {
        //! skybox cubemap のディレクトリまたは .dds の ContentRoot 配下相対パス
        NS_REFLECT_VALUE(SceneEnvironment)
        NS_SHARED("skybox", skybox, "スカイボックス");
        std::string skybox;
        NS_SHARED("music", music, "曲");
        Sound* music = nullptr;
        NS_SHARED("musicVolume", musicVolume, "曲の音量");
        float musicVolume = 0.5f;
        NS_SHARED("soundFullVolumeDistance", soundFullVolumeDistance, "音がそのままの大きさで届く距離");
        float soundFullVolumeDistance = 10.0f;

    };

    [[nodiscard]] float ClampMusicVolume(float volume) noexcept;

    [[nodiscard]] float ValidSoundFullVolumeDistance(float meters) noexcept;

    [[nodiscard]] SceneEnvironment ReadSceneEnvironment(const nlohmann::json& scene);
    void WriteSceneEnvironment(nlohmann::json& scene, const SceneEnvironment& environment);
    [[nodiscard]] std::string SceneJsonSkybox(const nlohmann::json& scene);

    inline constexpr std::size_t NO_ACTOR_INDEX = static_cast<std::size_t>(-1);

    [[nodiscard]] std::size_t FindActorIndexById(const nlohmann::json& scene, uint32 id) noexcept;

    void EnsureUniqueActorIds(nlohmann::json& scene);

    [[nodiscard]] std::string MakeUniqueActorName(std::string_view base, const std::unordered_set<std::string>& used);

    [[nodiscard]] std::string SerializeSceneToJson(const nlohmann::json& scene);

    [[nodiscard]] bool DeserializeSceneFromJson(nlohmann::json& outScene, std::string_view jsonText);

    [[nodiscard]] bool SaveSceneToJsonFile(const nlohmann::json& scene, std::string_view path) noexcept;

    [[nodiscard]] bool LoadSceneFromJsonFile(nlohmann::json& outScene, std::string_view path) noexcept;

    [[nodiscard]] std::string SanitizeLevelPath(std::string_view relativePath) noexcept;

    [[nodiscard]] std::string QualifyLevelPath(std::string_view sanitizedPath) noexcept;

    [[nodiscard]] std::optional<std::string> BuildLevelPath(std::string_view name) noexcept;

    [[nodiscard]] std::string LevelNameOfScenePath(std::string_view scenePath) noexcept;
}
