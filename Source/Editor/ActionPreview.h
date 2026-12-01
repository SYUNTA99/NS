#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Action/ActorActionInfo.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    namespace Ed
    {
        struct PreviewProp
        {
            std::string actorFile;
            Vector3 offset;
            Vector3 rotationDegrees;
            Vector3 scale{1.0f, 1.0f, 1.0f};
        };

        [[nodiscard]] bool AddPropsToScene(nlohmann::json& scene,
                                           uint32 leadActorId,
                                           std::span<const PreviewProp> props,
                                           std::string& outError);

        [[nodiscard]] nlohmann::json PropsToJson(std::span<const PreviewProp> props);
        [[nodiscard]] std::optional<std::vector<PreviewProp>> PropsFromJson(const nlohmann::json& json,
                                                                            std::string& outError);

        //! アクションの項目 1 つを、名前と並びの番号で指す
        struct PreviewItemRef
        {
            std::string name;
            std::size_t index = 0;

            [[nodiscard]] bool operator==(const PreviewItemRef&) const = default;
        };

        struct PreviewItemFilter
        {
            std::optional<PreviewItemRef> only;
            std::vector<PreviewItemRef> off;

            [[nodiscard]] bool IsEmpty() const noexcept { return !only.has_value() && off.empty(); }
            [[nodiscard]] bool Shows(const PreviewItemRef& item) const noexcept;
        };

        [[nodiscard]] std::vector<ActorActionInfo> FilterActions(std::vector<ActorActionInfo> actions,
                                                                 const PreviewItemFilter& filter);

        [[nodiscard]] std::string PreviewPropsPath(std::string_view directory, std::string_view actorFile);
        [[nodiscard]] bool SavePreviewProps(std::string_view path, std::span<const PreviewProp> props);
        [[nodiscard]] std::optional<std::vector<PreviewProp>> LoadPreviewProps(std::string_view path,
                                                                               std::string& outError);
    }
}
