#include "Editor/ActionPreview.h"

#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/Reflection/SubObjEntry.h"

#include <magic_enum/magic_enum.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <limits>
#include <utility>

namespace NS
{
    namespace Ed
    {
        namespace
        {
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

            // 無い時は真を返して out を変えない。あって 0 以上の整数でない時は偽
            [[nodiscard]] bool ReadFrame(const nlohmann::json& json, std::string_view name, std::optional<int>& out)
            {
                const nlohmann::json* value = FindFieldValue(json, name);
                if (value == nullptr)
                {
                    return true;
                }
                if (!value->is_number_integer() || value->get<int64>() < 0 ||
                    value->get<int64>() > std::numeric_limits<int>::max())
                {
                    return false;
                }
                out = static_cast<int>(value->get<int64>());
                return true;
            }

            // 無い時は真を返して out を変えない。あって真偽値でない時は偽
            [[nodiscard]] bool ReadFlag(const nlohmann::json& json, std::string_view name, bool& out)
            {
                const nlohmann::json* value = FindFieldValue(json, name);
                if (value == nullptr)
                {
                    return true;
                }
                if (!value->is_boolean())
                {
                    return false;
                }
                out = value->get<bool>();
                return true;
            }

            [[nodiscard]] bool ReadStick(const nlohmann::json& json, OS::Stick& out)
            {
                if (!json.is_array() || json.size() != 2 || !json[0].is_number() || !json[1].is_number())
                {
                    return false;
                }
                const float x = json[0].get<float>();
                const float y = json[1].get<float>();
                // 範囲の比べは非数も外す
                if (!(x >= -1.0f && x <= 1.0f) || !(y >= -1.0f && y <= 1.0f))
                {
                    return false;
                }
                out = OS::Stick{x, y};
                return true;
            }

            std::optional<std::string> ReadStep(const nlohmann::json& json, PreviewInputStep& outStep)
            {
                if (!json.is_object())
                {
                    return "押し方の段がオブジェクトでない";
                }
                std::optional<int> from;
                if (!ReadFrame(json, "from", from) || !from.has_value() || !ReadFrame(json, "to", outStep.to))
                {
                    return "from・to が 0 以上の整数でない (from は要る)";
                }
                outStep.from = *from;
                if (outStep.to.has_value() && *outStep.to < outStep.from)
                {
                    return "to が from より前";
                }
                if (const nlohmann::json* button = FindFieldValue(json, "button"))
                {
                    std::optional<OS::GamepadButton> read;
                    if (button->is_string())
                    {
                        read = magic_enum::enum_cast<OS::GamepadButton>(button->get<std::string>());
                    }
                    if (!read.has_value() || *read == OS::GamepadButton::Count)
                    {
                        return "button がパッドのボタンの名前でない";
                    }
                    outStep.button = read;
                }
                if (const nlohmann::json* stick = FindFieldValue(json, "leftStick"))
                {
                    OS::Stick read;
                    if (!ReadStick(*stick, read))
                    {
                        return "leftStick が -1〜1 の数 2 つの配列でない";
                    }
                    outStep.leftStick = read;
                }
                if (!outStep.button.has_value() && !outStep.leftStick.has_value())
                {
                    return "button と leftStick のどちらも無い";
                }
                return std::nullopt;
            }

            std::optional<std::string> ReadInput(const nlohmann::json& json, PreviewInput& outInput)
            {
                if (!json.is_object())
                {
                    return "押し方がオブジェクトでない";
                }
                outInput.action = FieldString(json, "action", "");
                if (outInput.action.empty())
                {
                    return "押し方の action が空";
                }
                if (!ReadFlag(json, "waitForGround", outInput.waitForGround) ||
                    !ReadFlag(json, "startsAction", outInput.startsAction))
                {
                    return "waitForGround・startsAction が真偽値でない";
                }
                const nlohmann::json* steps = FindFieldValue(json, "steps");
                if (steps == nullptr || !steps->is_array() || steps->empty())
                {
                    return "steps の配列が無いか空";
                }
                for (std::size_t i = 0; i < steps->size(); ++i)
                {
                    PreviewInputStep step;
                    if (const std::optional<std::string> reason = ReadStep((*steps)[i], step))
                    {
                        return std::format("{} 段目: {}", i + 1, *reason);
                    }
                    outInput.steps.push_back(step);
                }
                return std::nullopt;
            }

            [[nodiscard]] nlohmann::json StepToJson(const PreviewInputStep& step)
            {
                nlohmann::json json = nlohmann::json::object();
                json["from"] = step.from;
                if (step.to.has_value())
                {
                    json["to"] = *step.to;
                }
                if (step.button.has_value())
                {
                    json["button"] = std::string{magic_enum::enum_name(*step.button)};
                }
                if (step.leftStick.has_value())
                {
                    json["leftStick"] = nlohmann::json::array({step.leftStick->x, step.leftStick->y});
                }
                return json;
            }
        }

        nlohmann::json PreviewFileToJson(const PreviewFile& file)
        {
            nlohmann::json props = nlohmann::json::array();
            for (const PreviewProp& prop : file.props)
            {
                nlohmann::json item = nlohmann::json::object();
                item["actor"] = prop.actorFile;
                item["offset"] = MakeVector3Json(prop.offset);
                item["rotation"] = MakeVector3Json(prop.rotationDegrees);
                item["scale"] = MakeVector3Json(prop.scale);
                props.push_back(std::move(item));
            }
            nlohmann::json inputs = nlohmann::json::array();
            for (const PreviewInput& input : file.inputs)
            {
                nlohmann::json steps = nlohmann::json::array();
                for (const PreviewInputStep& step : input.steps)
                {
                    steps.push_back(StepToJson(step));
                }
                nlohmann::json item = nlohmann::json::object();
                item["action"] = input.action;
                item["waitForGround"] = input.waitForGround;
                item["startsAction"] = input.startsAction;
                item["steps"] = std::move(steps);
                inputs.push_back(std::move(item));
            }
            nlohmann::json json = nlohmann::json::object();
            json["props"] = std::move(props);
            json["inputs"] = std::move(inputs);
            return json;
        }

        std::optional<PreviewFile> PreviewFileFromJson(const nlohmann::json& json, std::string& outError)
        {
            const nlohmann::json* props = FindFieldValue(json, "props");
            if (props == nullptr || !props->is_array())
            {
                outError = "props の配列が無い";
                return std::nullopt;
            }
            PreviewFile file;
            file.props.reserve(props->size());
            for (std::size_t i = 0; i < props->size(); ++i)
            {
                PreviewProp prop;
                if (const std::optional<std::string> reason = ReadProp((*props)[i], prop))
                {
                    outError = std::format("仮の物の {} 個目: {}", i + 1, *reason);
                    return std::nullopt;
                }
                file.props.push_back(std::move(prop));
            }
            // 入力の無い前の形のファイルは、押し方が空として読む
            const nlohmann::json* inputs = FindFieldValue(json, "inputs");
            if (inputs == nullptr)
            {
                return file;
            }
            if (!inputs->is_array())
            {
                outError = "inputs が配列でない";
                return std::nullopt;
            }
            for (std::size_t i = 0; i < inputs->size(); ++i)
            {
                PreviewInput input;
                if (const std::optional<std::string> reason = ReadInput((*inputs)[i], input))
                {
                    outError = std::format("押し方の {} 個目: {}", i + 1, *reason);
                    return std::nullopt;
                }
                // 同じアクションが 2 つあると、どちらで押すかが決まらない
                if (std::ranges::any_of(file.inputs,
                                        [&input](const PreviewInput& other) { return other.action == input.action; }))
                {
                    outError = std::format("押し方の {} 個目: {} の押し方が 2 つある", i + 1, input.action);
                    return std::nullopt;
                }
                file.inputs.push_back(std::move(input));
            }
            return file;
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
                    if (filter.Shows(PreviewItemRef{.name = action.name, .index = i}))
                    {
                        shown.push_back(std::move(action.events[i]));
                    }
                }
                action.events = std::move(shown);
            }
            return actions;
        }

        std::string PreviewFilePath(std::string_view directory, std::string_view actorFile)
        {
            return OS::FileSystem::Combine(directory, std::string{actorFile} + ".preview.json");
        }

        bool SavePreviewFile(std::string_view path, const PreviewFile& file)
        {
            const std::string text = PreviewFileToJson(file).dump(2) + "\n";
            // 手で書いた押し方も持つので、書き込みが途中で失敗しても元のファイルを残す置き換えで書く
            return OS::FileSystem::ReplaceAllBytes(path, std::as_bytes(std::span{text.data(), text.size()}));
        }

        std::optional<PreviewFile> LoadPreviewFile(std::string_view path, std::string& outError)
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
            return PreviewFileFromJson(json, outError);
        }
    }
}
