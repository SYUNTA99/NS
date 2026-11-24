#include "NSlib/CoreObject/Action/ActorActionInfo.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/MaterialFile.h"
#include "NSlib/CoreObject/Asset/Shader.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/detail/ActorFileItems.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/System/SceneRenderer.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <limits>
#include <utility>

namespace NS
{
    bool ActionCameraInfo::HasCurves() const noexcept
    {
        return fovOffset.count || positionRight.count || positionUp.count || positionForward.count ||
               rotationYaw.count || rotationPitch.count || rotationRoll.count || shakeAmplitude.count;
    }

    void ActionCameraInfo::WriteExtraFields(const ActionCameraInfo& info, nlohmann::json& fields)
    {
        const auto omit = [&fields](const char* name, auto value, auto defaultValue) {
            if (value == defaultValue)
            {
                fields.erase(name);
            }
        };
        omit("横の首振り", info.yawDegrees, 0.0f);
        omit("縦の首振り", info.pitchDegrees, 0.0f);
        omit("傾き", info.rollDegrees, 0.0f);
        omit("細かさ", info.frequency, 10.0f);
        omit("減る速さ", info.decayPerSecond, 1.0f);
        omit("指数", info.exponent, 2.0f);
        omit("一撃の大きさ", info.kickDegrees, 0.0f);
        omit("一撃の山のフレーム", info.kickPeakFrames, 1);
        omit("視野角のずれ（度）", info.fovOffset.count, 0u);
        omit("位置のずれ（右）", info.positionRight.count, 0u);
        omit("位置のずれ（上）", info.positionUp.count, 0u);
        omit("位置のずれ（前）", info.positionForward.count, 0u);
        omit("角度のずれ（ヨー・度）", info.rotationYaw.count, 0u);
        omit("角度のずれ（ピッチ・度）", info.rotationPitch.count, 0u);
        omit("角度のずれ（ロール・度）", info.rotationRoll.count, 0u);
        omit("揺れ幅（度）", info.shakeAmplitude.count, 0u);
    }

    void ActionAnimInfo::WriteExtraFields(const ActionAnimInfo& info, nlohmann::json& fields)
    {
        if (info.speed.count == 0)
        {
            fields.erase("再生速度の倍率");
        }
    }

    void ActionSoundInfo::WriteExtraFields(const ActionSoundInfo& info, nlohmann::json& fields)
    {
        if (info.volumeCurve.count == 0)
        {
            fields.erase("音量の倍率");
        }
        if (info.pitch == 0.0f)
        {
            fields.erase("音程のずれ（オクターブ）");
        }
    }

    void ActionEffectInfo::WriteExtraFields(const ActionEffectInfo& info, nlohmann::json& fields)
    {
        if (info.offset == Vector3{})
        {
            fields.erase("位置のずれ");
        }
        if (info.scaleCurve.count == 0)
        {
            fields.erase("大きさの倍率");
        }
        if (!info.writeDynamicInput)
        {
            fields.erase("動的入力を使う");
        }
        if (info.dynamicInput == 0.0f)
        {
            fields.erase("動的入力");
        }
        if (!info.follow)
        {
            fields.erase("発生元に追従");
        }
        if (!info.stopRootAtEnd)
        {
            fields.erase("終了時に親を止める");
        }
    }

    ActionItemRegistry::ActionItemRegistry()
        : m_kinds{{"Anim", []() -> ActionItem { return ActionAnimInfo{}; }},
                  {"Sound", []() -> ActionItem { return ActionSoundInfo{}; }},
                  {"Effect", []() -> ActionItem { return ActionEffectInfo{}; }},
                  {"Pad", []() -> ActionItem { return ActionPadInfo{}; }},
                  {"Camera", []() -> ActionItem { return ActionCameraInfo{}; }},
                  {"ScreenShader", []() -> ActionItem { return ActionScreenShaderInfo{}; }}}
    {
    }

    ActionItemRegistry& ActionItemRegistry::Get() noexcept
    {
        static ActionItemRegistry registry;
        return registry;
    }

    void ActionItemRegistry::Register(ActionItemKind kind)
    {
        if (kind.typeName.empty() || kind.make == nullptr || Find(kind.typeName) != nullptr)
        {
            NS_LOG_ERROR(Scene, "動作の項目の種類 {} が空、無効、または重複している", kind.typeName);
            return;
        }
        m_kinds.push_back(kind);
    }

    const ActionItemKind* ActionItemRegistry::Find(std::string_view name) const noexcept
    {
        const auto found = std::ranges::find(m_kinds, name, &ActionItemKind::typeName);
        return found == m_kinds.end() ? nullptr : &*found;
    }

    std::optional<ActionItem> MakeItemOf(std::string_view name, std::type_identity<ActionItem>)
    {
        const ActionItemKind* kind = ActionItemRegistry::Get().Find(name);
        return kind == nullptr ? std::nullopt : std::optional{kind->make()};
    }

    namespace
    {
        struct ScreenParamCurve
        {
            Curve value;
            NS_REFLECT_BEGIN(ScreenParamCurve, void)
            NS_FIELD(value, "value")
            NS_REFLECT_END_VALUE()
        };

        std::vector<std::byte> EvaluateScreenParams(const ActionScreenShaderInfo& info,
                                                    const Gfx::ShaderParamLayout& layout,
                                                    int frame)
        {
            MaterialParamValues values = info.params;
            for (const Gfx::ShaderParam& param : layout.params)
            {
                if (param.type < Gfx::ShaderParamType::Float || param.type > Gfx::ShaderParamType::Float4)
                {
                    continue;
                }
                const auto found = info.curves.find(param.name);
                if (found == info.curves.end())
                {
                    continue;
                }
                MaterialParamValue& value = values[param.name];
                if (!FitsParam(param, value))
                {
                    value = InitialParamValue(param);
                }
                for (std::size_t i = 0; i < value.numbers.size(); ++i)
                {
                    const Curve& curve = found->second[i];
                    if (curve.count != 0)
                    {
                        value.numbers[i] = curve.Evaluate(static_cast<float>(frame));
                    }
                }
            }
            return PackMaterialParams(layout, values);
        }

        class ScreenItemRun final : public ActionItemRun
        {
        public:
            ScreenItemRun(SceneRenderer* renderer, const ActionScreenShaderInfo& info, SceneScreenItem item)
                : m_renderer(renderer), m_info(info), m_item(std::move(item))
            {
            }

            void Sample(int elapsedFrame) override
            {
                m_item.elapsedFrame = elapsedFrame;
                if (m_item.shader != nullptr)
                {
                    m_item.params = EvaluateScreenParams(m_info, m_item.shader->MaterialParams(), elapsedFrame);
                }
                m_renderer->SetScreenItem(this, m_item);
            }

            void Scale(float scale) override
            {
                const float next = m_item.scale * scale;
                if (IsFinite(next))
                {
                    m_item.scale = next;
                    m_renderer->SetScreenItem(this, m_item);
                }
            }

            void Stop() noexcept override { m_renderer->RemoveScreenItem(this); }

        private:
            SceneRenderer* m_renderer;
            ActionScreenShaderInfo m_info;
            SceneScreenItem m_item;
        };

        // 事象の行 1 つを読む。時計は状態に入ったフレームを 0 と数えるので、負の始まりは読まない
        [[nodiscard]] std::optional<ActorActionEvent> ParseEvent(const nlohmann::json& row,
                                                                 std::size_t index,
                                                                 std::string& error)
        {
            std::string reason;
            std::optional<ActionEventInfo> item =
                detail::ParseItemRow<ActionEventInfo>(row, {"start", "length"}, reason,
                    [](ActionItem& item, nlohmann::json& fields, std::string& error) {
                        return item.ReadExtraFields(fields, error);
                    });
            if (!item.has_value())
            {
                error = std::format("{} 番目の事象: {}", index, reason);
                return std::nullopt;
            }
            ActorActionEvent event{.item = std::move(*item)};
            if (!ReadActorFileFrames(row, "start", event.start))
            {
                error = std::format("{} 番目の事象の始まり start が 0 以上の整数でない", index);
                return std::nullopt;
            }
            if (!ReadActorFileFrames(row, "length", event.length))
            {
                error = std::format("{} 番目の事象の長さ length が 0 以上の整数でない", index);
                return std::nullopt;
            }
            return event;
        }

        // row の鍵 key の真偽を out へ読む。鍵が無ければ out は既定のまま true。真偽でなければ false
        [[nodiscard]] bool ReadOptionalBool(const nlohmann::json& row, std::string_view key, bool& out)
        {
            const nlohmann::json::const_iterator value = row.find(key);
            if (value == row.end())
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

        // 入り切りの行 1 つを読む
        [[nodiscard]] std::optional<ActionSensorEvent> ParseSensorSwitch(const nlohmann::json& row,
                                                                         std::size_t index,
                                                                         std::string& error)
        {
            if (!row.is_object())
            {
                error = std::format("{} 番目の入り切りが object でない", index);
                return std::nullopt;
            }
            ActionSensorEvent event;
            if (!ReadActorFileFrames(row, "start", event.start))
            {
                error = std::format("{} 番目の入り切りの始まり start が 0 以上の整数でない", index);
                return std::nullopt;
            }
            if (!ReadActorFileFrames(row, "length", event.length))
            {
                error = std::format("{} 番目の入り切りの長さ length が 0 以上の整数でない", index);
                return std::nullopt;
            }
            // 既定の名前は持たない。名前はアクターのクラスの宣言が決める物で、NSlib は知らない
            const nlohmann::json::const_iterator sensor = row.find("sensor");
            if (sensor == row.end() || !sensor->is_string() || sensor->get_ref<const std::string&>().empty())
            {
                error = std::format("{} 番目の入り切りのセンサーの名前 sensor が空でない文字列でない", index);
                return std::nullopt;
            }
            event.sensor = sensor->get<std::string>();
            if (!ReadOptionalBool(row, "valid", event.valid))
            {
                error = std::format("{} 番目の入り切りの valid が真偽でない", index);
                return std::nullopt;
            }
            for (nlohmann::json::const_iterator entry = row.begin(); entry != row.end(); ++entry)
            {
                const std::string& key = entry.key();
                if (key != "sensor" && key != "valid" && key != "start" && key != "length")
                {
                    NS_LOG_WARN(Scene, "{} 番目の入り切りに読み手のいない欄 {} があり、読まない", index, key);
                }
            }
            return event;
        }
    } // namespace

    Shader* ActionScreenShaderInfo::LoadShader() const
    {
        if (!std::string_view{shaderPath}.ends_with(".ps.hlsl"))
        {
            return nullptr;
        }
        const auto path = ResolveContentPath(shaderPath);
        return path ? AssetManager::Get().LoadShader(*path) : nullptr;
    }

    std::unique_ptr<ActionItemRun> ActionScreenShaderInfo::Start(const ActionItemStart& start) const
    {
        NS_ASSERT(Scene, start.actor->OwningScene() != nullptr, "ActionScreenShaderInfo::Start: アクターがシーンに居ない");
        SceneRenderer* renderer = start.actor->OwningScene()->GetSceneRenderer();
        Shader* shader = LoadShader();
        if (shader == nullptr || start.length <= 0)
        {
            return nullptr;
        }
        return std::make_unique<ScreenItemRun>(renderer, *this, SceneScreenItem{
            .shader = shader->D3D(),
            .shaderPath = shaderPath,
            .origin = start.params.origin.value_or(start.actor->TransformObj().Position()),
            .maskModel = maskSource ? start.actor->ModelClassObj() : nullptr,
            .totalFrames = start.length,
            .scale = start.params.scale,
            .beforeUI = beforeUI,
            .depth = depth,
        });
    }

    bool ActionScreenShaderInfo::ReadExtraFields(ActionScreenShaderInfo& info,
                                                 nlohmann::json& fields,
                                                 std::string& error)
    {
        info.params = ReadMaterialParams(fields);
        fields.erase("params");
        auto found = fields.find("curves");
        if (found == fields.end())
        {
            return true;
        }
        if (!found->is_object())
        {
            error = "シェーダーの curves が object でない";
            return false;
        }
        for (auto entry = found->begin(); entry != found->end(); ++entry)
        {
            if (!entry->is_array() || entry->size() > 4)
            {
                error = std::format("シェーダーの曲線 {} が成分ごとの配列でない", entry.key());
                return false;
            }
            auto& curves = info.curves[entry.key()];
            for (std::size_t i = 0; i < entry->size(); ++i)
            {
                ScreenParamCurve component;
                (void)ApplyReflectedFields(&component, *ScreenParamCurve::StaticReflection(), {{"value", (*entry)[i]}});
                curves[i] = component.value;
            }
        }
        fields.erase(found);
        return true;
    }

    void ActionScreenShaderInfo::WriteExtraFields(const ActionScreenShaderInfo& info, nlohmann::json& fields)
    {
        for (const auto& [key, value] : info.params)
        {
            if (value.numbers.empty())
            {
                continue;
            }
            nlohmann::json& written = fields["params"][key];
            if (value.isBool)
            {
                written = value.numbers.front() != 0.0;
            }
            else if (value.numbers.size() == 1)
            {
                written = value.numbers.front();
            }
            else
            {
                written = value.numbers;
            }
        }
        for (const auto& [key, curves] : info.curves)
        {
            auto written = nlohmann::json::array();
            for (const Curve& curve : curves)
            {
                const ScreenParamCurve component{curve};
                written.push_back(SerializeReflectedFields(&component, *ScreenParamCurve::StaticReflection())["value"]);
            }
            fields["curves"][key] = std::move(written);
        }
    }

    std::optional<ActorActionInfo> ParseActorActionInfo(const nlohmann::json& doc, std::string& error)
    {
        if (!doc.is_object())
        {
            error = "動作が object でない";
            return std::nullopt;
        }
        ActorActionInfo action;
        const nlohmann::json::const_iterator name = doc.find("name");
        if (name == doc.end() || !name->is_string() || name->get_ref<const std::string&>().empty())
        {
            error = "名前 name が空でない文字列でない";
            return std::nullopt;
        }
        action.name = name->get<std::string>();
        if (const auto kind = doc.find("kind"); kind != doc.end())
        {
            if (*kind == "cue")
            {
                action.kind = ActionKind::Cue;
            }
            else if (*kind != "action")
            {
                error = std::format("{} の種別 kind は action か cue を指定する", action.name);
                return std::nullopt;
            }
        }
        const nlohmann::json::const_iterator events = doc.find("events");
        if (events == doc.end() || !events->is_array())
        {
            error = std::format("動作 {} の事象の並び events が配列でない", action.name);
            return std::nullopt;
        }
        const nlohmann::json::const_iterator sensors = doc.find("sensors");
        if (sensors != doc.end() && !sensors->is_array())
        {
            error = std::format("動作 {} の入り切りの並び sensors が配列でない", action.name);
            return std::nullopt;
        }
        for (nlohmann::json::const_iterator entry = doc.begin(); entry != doc.end(); ++entry)
        {
            if (entry.key() != "name" && entry.key() != "kind" && entry.key() != "length" && entry.key() != "hitStopFrames" &&
                entry.key() != "events" && entry.key() != "sensors")
            {
                NS_LOG_WARN(Scene, "動作 {} に読み手のいない欄 {} があり、読まない", action.name, entry.key());
            }
        }
        if (doc.contains("length") && !ReadActorFileFrames(doc, "length", action.length))
        {
            error = std::format("動作 {} の長さ length が 0 以上の整数でない", action.name);
            return std::nullopt;
        }
        if (doc.contains("hitStopFrames") && !ReadActorFileFrames(doc, "hitStopFrames", action.hitStopFrames))
        {
            error = std::format("動作 {} の止めの長さが 0 以上の整数でない", action.name);
            return std::nullopt;
        }
        if (sensors != doc.end())
        {
            action.sensors.reserve(sensors->size());
            for (std::size_t i = 0; i < sensors->size(); ++i)
            {
                std::string reason;
                std::optional<ActionSensorEvent> sensor = ParseSensorSwitch((*sensors)[i], i, reason);
                if (!sensor.has_value())
                {
                    error = std::format("動作 {} の {}", action.name, reason);
                    return std::nullopt;
                }
                action.sensors.push_back(*sensor);
            }
        }
        action.events.reserve(events->size());
        for (std::size_t i = 0; i < events->size(); ++i)
        {
            std::string reason;
            std::optional<ActorActionEvent> event = ParseEvent((*events)[i], i, reason);
            // 1 つでも読めなければ動作ごと読まない。一部だけの動作は、置いた並びと違う演出になる
            if (!event.has_value())
            {
                error = std::format("動作 {} の {}", action.name, reason);
                return std::nullopt;
            }
            action.events.push_back(std::move(*event));
        }
        return action;
    }

    nlohmann::json ActorActionInfoToJson(const ActorActionInfo& action)
    {
        nlohmann::json events = nlohmann::json::array();
        for (const ActorActionEvent& event : action.events)
        {
            nlohmann::json row;
            detail::WriteItemRow(event.item, row);
            event.item.WriteExtraFields(row["fields"]);
            row["start"] = event.start;
            row["length"] = event.length;
            events.push_back(std::move(row));
        }
        nlohmann::json doc;
        doc["name"] = action.name;
        if (action.kind == ActionKind::Cue)
        {
            doc["kind"] = "cue";
        }
        // 長さを決めていない動作は鍵を書かない。状態の長さを持たない動作の形を変えない
        if (action.length > 0)
        {
            doc["length"] = action.length;
        }
        if (action.hitStopFrames > 0)
        {
            doc["hitStopFrames"] = action.hitStopFrames;
        }
        doc["events"] = std::move(events);
        // 入り切りの無い動作は鍵を書かない。入り切りを使わない .actor の形を変えない
        if (!action.sensors.empty())
        {
            nlohmann::json sensors = nlohmann::json::array();
            for (const ActionSensorEvent& sensor : action.sensors)
            {
                nlohmann::json row;
                row["sensor"] = sensor.sensor;
                row["valid"] = sensor.valid;
                row["start"] = sensor.start;
                row["length"] = sensor.length;
                sensors.push_back(std::move(row));
            }
            doc["sensors"] = std::move(sensors);
        }
        return doc;
    }

    namespace
    {
        // 始まりと長さを足した終わりのフレーム。int を越える終わりは int の最大にする
        int EndFrame(int start, int length) noexcept
        {
            const int64 end = static_cast<int64>(start) + static_cast<int64>(length);
            return static_cast<int>(std::min<int64>(end, std::numeric_limits<int>::max()));
        }
    } // namespace

    std::vector<ActorActionInfo> ReadActorActions(std::string_view actorFileName, const nlohmann::json& actorFile)
    {
        return detail::ReadNamedActorFileItems(
            actorFileName, ActorFileActions(actorFile), &ParseActorActionInfo, "actions", "動作");
    }

    void WriteActorActions(nlohmann::json& actorFile, const std::vector<ActorActionInfo>& actions)
    {
        // 読まなかった動作は字面のまま同じ位置に残す。捨てると、直していない本人の値が .actor から消える
        SetActorFileActions(actorFile,
                            detail::BuildNamedActorFileItemsJson(
                                ActorFileActions(actorFile), actions, &ParseActorActionInfo, &ActorActionInfoToJson, "動作"));
    }

    int ActionLength(const ActorActionInfo& action) noexcept
    {
        int length = 0;
        for (const ActorActionEvent& event : action.events)
        {
            length = std::max(length, EndFrame(event.start, event.length));
        }
        for (const ActionSensorEvent& event : action.sensors)
        {
            length = std::max(length, EndFrame(event.start, event.length));
        }
        return length;
    }
} // namespace NS
