#include "Game/Screen/SceneBackdropActor.h"

#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace
{
    // kinds は .actor の名前をカンマで区切った一覧。前後の空白は無視する
    [[nodiscard]] bool IsListedKind(std::string_view kinds, std::string_view actorFile) noexcept
    {
        std::string_view rest = kinds;
        while (!rest.empty())
        {
            const std::size_t comma = rest.find(',');
            std::string_view kind = rest.substr(0, comma);
            if (comma == std::string_view::npos)
            {
                rest = std::string_view{};
            }
            else
            {
                rest.remove_prefix(comma + 1);
            }
            const std::size_t first = kind.find_first_not_of(' ');
            if (first == std::string_view::npos)
            {
                continue;
            }
            kind = kind.substr(first, kind.find_last_not_of(' ') - first + 1);
            if (kind == actorFile)
            {
                return true;
            }
        }
        return false;
    }
}

void SceneBackdropActor::OnInit()
{
    CreateSubObj(m_params);
}

void SceneBackdropActor::OnStart()
{
    NS::SceneActor::OnStart();
    m_spawned = false;
}

void SceneBackdropActor::OnFixedUpdate()
{
    NS::SceneActor::OnFixedUpdate();
    // 開始の段では一覧を回している最中で、入れると回している並びが動くので、
    // 一覧を別に積んで回す固定フレームの更新で出す。エディタの編集中は固定フレームが回らないので、
    // 出した物が編集のシーンに残って保存される事も無い
    if (m_spawned)
    {
        return;
    }
    m_spawned = true;
    SpawnBackdrop();
}

void SceneBackdropActor::SpawnBackdrop()
{
    NS::Scene* scene = OwningScene();
    NS_ASSERT(scene != nullptr, "背景を出すシーンが無い");
    const std::string& name = m_params->SceneName();
    const std::optional<std::string> path = NS::BuildLevelPath(name);
    nlohmann::json source;
    if (!path.has_value() || !NS::LoadSceneFromJsonFile(source, *path))
    {
        NS_LOG_ERROR("背景のシーン {} を読めない", name);
        return;
    }
    // 元のシーンの id はこのシーンのアクターの id とぶつかるので、このシーンの空いている id に替える。
    // 中の参照も新しい id へ付け替え、コピーしなかったアクターを指す参照は外す (このシーンの別のアクターを指さないため)
    std::vector<nlohmann::json> placed;
    std::unordered_map<NS::uint32, NS::uint32> idMap;
    std::unordered_set<NS::uint32> sourceIds;
    for (const nlohmann::json& object : NS::SceneJsonActors(source))
    {
        if (!IsListedKind(m_params->ActorKinds(), NS::ActorJsonFile(object)))
        {
            continue;
        }
        nlohmann::json& copy = placed.emplace_back(object);
        const NS::uint32 sourceId = NS::ActorJsonId(copy);
        const NS::uint32 id = scene->Actors().AllocateActorId();
        if (sourceId != NS::NO_ACTOR_ID)
        {
            idMap.emplace(sourceId, id);
            sourceIds.insert(sourceId);
        }
        NS::SetActorJsonId(copy, id);
    }
    for (nlohmann::json& copy : placed)
    {
        // 付け替えた後に新しい id で選ぶと、元の id のまま残った参照が新しい id と同じ数の時に消えないので、付け替える前に元の id で選ぶ
        NS::EraseRefsWithoutTarget(copy, sourceIds);
        NS::RemapActorRefs(copy, idMap);
        (void)scene->SpawnFromJson(copy);
    }
}

NS_PLACEABLE(SceneBackdropActor, "シーンの背景")
