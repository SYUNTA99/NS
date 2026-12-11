#include "NSlib/CoreObject/Asset/MaterialFile.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/Reflection/SubObjEntry.h"

#include <cmath>
#include <cstddef>
#include <format>
#include <utility>

namespace NS
{
    namespace
    {
        [[nodiscard]] bool IsValidParamValue(const MaterialParamValue& value) noexcept
        {
            if (value.numbers.empty() || value.numbers.size() > 4u)
            {
                return false;
            }
            if (value.isBool && value.numbers.size() != 1u)
            {
                return false;
            }
            for (const double number : value.numbers)
            {
                if (!std::isfinite(number))
                {
                    return false;
                }
            }
            return true;
        }

        [[nodiscard]] std::optional<MaterialParamValue> ParseParamValue(const nlohmann::json& j)
        {
            if (j.is_boolean())
            {
                MaterialParamValue value{.isBool = true};
                if (j.get<bool>())
                {
                    value.numbers.push_back(1.0);
                }
                else
                {
                    value.numbers.push_back(0.0);
                }
                return value;
            }
            MaterialParamValue value;
            if (j.is_number())
            {
                value.numbers.push_back(j.get<double>());
            }
            else if (j.is_array())
            {
                for (const nlohmann::json& element : j)
                {
                    if (!element.is_number())
                    {
                        return std::nullopt;
                    }
                    value.numbers.push_back(element.get<double>());
                }
            }
            else
            {
                return std::nullopt;
            }
            if (!IsValidParamValue(value))
            {
                return std::nullopt;
            }
            return value;
        }

    }

        MaterialParamValues ReadMaterialParams(const nlohmann::json& root)
        {
            MaterialParamValues params;
            if (!root.contains("params"))
            {
                return params;
            }
            const nlohmann::json& j = root["params"];
            if (!j.is_object())
            {
                NS_LOG_WARN("マテリアルの params が object でないので、材質の値を読まない");
                return params;
            }
            for (nlohmann::json::const_iterator it = j.begin(); it != j.end(); ++it)
            {
                std::optional<MaterialParamValue> value = ParseParamValue(it.value());
                if (!value)
                {
                    NS_LOG_WARN("マテリアルの値 {} が bool か有限の数 1〜4 個でない", it.key());
                    continue;
                }
                params.emplace(it.key(), std::move(*value));
            }
            return params;
        }
    bool ParseMaterialJson(std::string_view jsonText, MaterialFileDesc& out, std::string& outError)
    {
        const nlohmann::json j = nlohmann::json::parse(jsonText, nullptr, false);
        if (j.is_discarded())
        {
            outError = "JSON parse に失敗";
            return false;
        }
        if (!j.is_object())
        {
            outError = "ルートが object でない";
            return false;
        }

        if (!j.contains("vs") || !j["vs"].is_string() || !j.contains("ps") || !j["ps"].is_string())
        {
            outError = "vs / ps (string) が必要";
            return false;
        }
        out.vertexShader = j["vs"].get<std::string>();
        out.pixelShader = j["ps"].get<std::string>();

        out.textures.clear();
        if (j.contains("textures") && j["textures"].is_array())
        {
            for (const nlohmann::json& tex : j["textures"])
            {
                if (tex.is_string())
                {
                    out.textures.emplace_back(tex.get<std::string>());
                }
            }
        }

        out.baseColor = FieldFloat3(j, "baseColor", {1.0f, 1.0f, 1.0f});

        out.blend = BlendMode::Opaque;
        if (j.contains("blend") && j["blend"].is_string())
        {
            out.blend = ParseBlend(j["blend"].get<std::string>()).value_or(BlendMode::Opaque);
        }

        out.params = ReadMaterialParams(j);

        out.meshMaterials = false;
        if (j.contains("meshMaterials") && j["meshMaterials"].is_boolean())
        {
            out.meshMaterials = j["meshMaterials"].get<bool>();
        }

        out.castShadow = true;
        if (j.contains("castShadow") && j["castShadow"].is_boolean())
        {
            out.castShadow = j["castShadow"].get<bool>();
        }

        outError.clear();
        return true;
    }

    namespace
    {
        template <typename T> [[nodiscard]] std::string NumberJson(T value)
        {
            std::string text = std::format("{}", value);
            if (text.find_first_of(".e") == std::string::npos)
            {
                text += ".0";
            }
            return text;
        }

        [[nodiscard]] std::string ParamJson(const MaterialParamValue& value)
        {
            if (value.isBool)
            {
                if (value.numbers[0] != 0.0)
                {
                    return "true";
                }
                return "false";
            }
            if (value.numbers.size() == 1u)
            {
                return NumberJson(value.numbers[0]);
            }
            std::string text = "[";
            for (std::size_t i = 0; i < value.numbers.size(); ++i)
            {
                if (i > 0)
                {
                    text += ", ";
                }
                text += NumberJson(value.numbers[i]);
            }
            return text + "]";
        }

        // nlohmann は UTF-8 でない文字列で例外を投げるので、置き換え文字で書く
        [[nodiscard]] std::string StringJson(std::string_view value)
        {
            return nlohmann::json(value).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
        }
    }

    std::optional<std::string> MakeMaterialJson(const MaterialFileDesc& file)
    {
        if (file.textures.size() > MATERIAL_TEXTURE_SLOTS)
        {
            return std::nullopt;
        }
        const Float3& color = file.baseColor;
        if (!std::isfinite(color.x) || !std::isfinite(color.y) || !std::isfinite(color.z))
        {
            return std::nullopt;
        }
        for (const std::pair<const std::string, MaterialParamValue>& param : file.params)
        {
            if (!IsValidParamValue(param.second))
            {
                return std::nullopt;
            }
        }

        std::string text = "{\n";
        text += "  \"vs\": " + StringJson(file.vertexShader) + ",\n";
        text += "  \"ps\": " + StringJson(file.pixelShader) + ",\n";
        if (!file.textures.empty())
        {
            text += "  \"textures\": [";
            for (std::size_t i = 0; i < file.textures.size(); ++i)
            {
                if (i > 0)
                {
                    text += ", ";
                }
                text += StringJson(file.textures[i]);
            }
            text += "],\n";
        }
        text += std::format(
            "  \"baseColor\": [{}, {}, {}],\n", NumberJson(color.x), NumberJson(color.y), NumberJson(color.z));
        text += "  \"blend\": " + StringJson(BlendName(file.blend));
        // 偽の時は書かず、前からある .mat の字面を変えない
        if (file.meshMaterials)
        {
            text += ",\n  \"meshMaterials\": true";
        }
        // 真の時は書かず、前からある .mat の字面を変えない
        if (!file.castShadow)
        {
            text += ",\n  \"castShadow\": false";
        }
        // params の無い .mat は、params を持つ前と同じ字面に書く
        if (!file.params.empty())
        {
            text += ",\n  \"params\": {\n";
            std::size_t written = 0;
            for (const std::pair<const std::string, MaterialParamValue>& param : file.params)
            {
                if (written > 0)
                {
                    text += ",\n";
                }
                text += "    " + StringJson(param.first) + ": " + ParamJson(param.second);
                ++written;
            }
            text += "\n  }";
        }
        text += "\n}\n";
        return text;
    }
}
