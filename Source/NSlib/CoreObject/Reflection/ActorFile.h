#pragma once

// 値はコードの既定値、.actor の値、シーンで上書きできるフィールドの順に重ねる

#include "NSlib/CoreObject/ActorJson.h"

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace NS
{
    class SceneActor;
    class Object;
    struct SubObjInfo;
    struct FieldDesc;

    [[nodiscard]] std::string_view ActorFileClass(const nlohmann::json& actorFile) noexcept;
    void SetActorFileClass(nlohmann::json& actorFile, std::string_view className);

    [[nodiscard]] std::string_view ActorFileBase(const nlohmann::json& actorFile) noexcept;
    void SetActorFileBase(nlohmann::json& actorFile, std::string_view baseName);


    [[nodiscard]] const nlohmann::json* ActorFileActions(const nlohmann::json& actorFile) noexcept;
    void SetActorFileActions(nlohmann::json& actorFile, nlohmann::json list);

    [[nodiscard]] bool ReadActorFileFrames(const nlohmann::json& row, std::string_view key, int& out);

    [[nodiscard]] std::optional<nlohmann::json> ReadActorFileAt(const std::string& path);
    [[nodiscard]] bool WriteActorFileAt(const std::string& path, const nlohmann::json& actorFile);

    //! 名前ごとの既定値を Directory/<名前>.actor から読む
    class ActorFileLibrary
    {
    public:
        [[nodiscard]] static ActorFileLibrary& Get();

        ~ActorFileLibrary();

        [[nodiscard]] const std::string& Directory();

        void SetDirectory(std::string directory);

        void Reload();

        [[nodiscard]] std::vector<std::string> Names();

        [[nodiscard]] const nlohmann::json* Find(std::string_view name);

        [[nodiscard]] const nlohmann::json* Values(std::string_view name);

        [[nodiscard]] std::string ClassNameOf(std::string_view name);

        bool Set(std::string_view name, nlohmann::json actorFile);

        void Erase(std::string_view name);

        [[nodiscard]] bool Delete(std::string_view name);

        [[nodiscard]] bool Save(std::string_view name);

        [[nodiscard]] bool SaveExceptActions(std::string_view name);

        [[nodiscard]] bool HasFileChangedOutside(std::string_view name);

    private:
        ActorFileLibrary();
        void EnsureLoaded();
        void RebuildValues();
        [[nodiscard]] std::optional<nlohmann::json> BuildValues(std::string_view name, const nlohmann::json& actorFile);
        [[nodiscard]] bool WriteIfNotChangedOutside(std::string_view name, const nlohmann::json& document);

        std::string m_directory;
        std::map<std::string, nlohmann::json, std::less<>> m_actorFiles;
        std::map<std::string, nlohmann::json, std::less<>> m_mergedValues;
        std::map<std::string, std::string, std::less<>> m_fileTexts;
        bool m_loaded = false;
    };

    void ApplyActorFile(SceneActor* actor);

    void ReadSceneOverrides(SceneActor* actor, const nlohmann::json& actorJson);

    [[nodiscard]] bool RevertSceneOverride(SceneActor* actor, const SubObjInfo& row, std::string_view fieldName);

    enum class FieldDestination
    {
        ActorFile,
        DerivedActorFile,
        Scene,
    };

    [[nodiscard]] FieldDestination FieldDestinationOf(const SceneActor* actor, const FieldDesc& field) noexcept;

    [[nodiscard]] std::string ActorFileToWrite(const SceneActor* actor, FieldDestination destination);

    [[nodiscard]] bool CanWriteField(FieldDestination layer, const FieldDesc& field) noexcept;

    //! 全部の値 base に、上書き written の "subObjs" に書いた項目を重ねる
    [[nodiscard]] std::optional<nlohmann::json> MergeLayer(const nlohmann::json& base,
                                                           const nlohmann::json& written,
                                                           FieldDestination layer,
                                                           const SceneActor* actor);
}
