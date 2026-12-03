#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Core/Windows/Gamepad.h"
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

        //! from から to まで (to が無ければ最後まで) の各フレームに、パッドへ書く値
        struct PreviewInputStep
        {
            int from = 0;
            std::optional<int> to;
            std::optional<OS::GamepadButton> button;
            std::optional<OS::Stick> leftStick;
        };

        //! 主役のアクターに 1 つのアクションを始めさせるための、パッドの押し方
        struct PreviewInput
        {
            std::string action;
            bool waitForGround = false; // 接地するまで押し始めない
            bool startsAction = true;   // 押すとゲームの処理がアクションを始める
            std::vector<PreviewInputStep> steps;
        };

        //! .preview.json の中身。仮の物と、アクションごとの押し方を持つ
        struct PreviewFile
        {
            std::vector<PreviewProp> props;
            std::vector<PreviewInput> inputs;
        };

        [[nodiscard]] nlohmann::json PreviewFileToJson(const PreviewFile& file);
        [[nodiscard]] std::optional<PreviewFile> PreviewFileFromJson(const nlohmann::json& json, std::string& outError);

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

        [[nodiscard]] std::string PreviewFilePath(std::string_view directory, std::string_view actorFile);
        [[nodiscard]] bool SavePreviewFile(std::string_view path, const PreviewFile& file);
        [[nodiscard]] std::optional<PreviewFile> LoadPreviewFile(std::string_view path, std::string& outError);
    }
}
