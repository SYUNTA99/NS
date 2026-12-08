#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/Core/Types.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/Reflection/SubObjEntry.h"
#include "NSlib/CoreObject/Reflection/Curve.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"

namespace NS
{
    namespace
    {
        // field.type が T を指している時だけ呼ぶ
        template <class T> T ReadField(const void* owner, const FieldDesc& field)
        {
            T value{};
            field.get(owner, &value);
            return value;
        }

        bool ReadColor(const nlohmann::json& value, Color& out) noexcept
        {
            if (!value.is_array() || value.size() != 4u)
            {
                return false;
            }
            if (!value[0].is_number() || !value[1].is_number() || !value[2].is_number() || !value[3].is_number())
            {
                return false;
            }
            out = Color{value[0].get<float>(), value[1].get<float>(), value[2].get<float>(), value[3].get<float>()};
            return true;
        }

        bool ReadOptionalColor(const nlohmann::json& value, std::optional<Color>& out) noexcept
        {
            if (value.is_null())
            {
                out.reset();
                return true;
            }
            Color color;
            if (!ReadColor(value, color))
            {
                return false;
            }
            out = color;
            return true;
        }

        nlohmann::json MakeColorJson(const Color& value)
        {
            return nlohmann::json{value.r, value.g, value.b, value.a};
        }

        // object のキーは名前の順に並ぶので、書く順はスロットの並びによらない
        nlohmann::json MakeMaterialSlotsJson(const std::vector<MaterialSlot>& slots)
        {
            nlohmann::json out = nlohmann::json::object();
            for (const MaterialSlot& slot : slots)
            {
                const std::string& path = AssetFieldName(slot.material);
                if (!slot.name.empty() && !path.empty())
                {
                    out[slot.name] = path;
                }
            }
            return out;
        }

        // value は object であること。文字列でない値と空のパスのスロットは読まない
        std::vector<MaterialSlot> ReadMaterialSlots(const nlohmann::json& value)
        {
            std::vector<MaterialSlot> slots;
            for (nlohmann::json::const_iterator slot = value.begin(); slot != value.end(); ++slot)
            {
                // 名前が空のスロットはメッシュのどの範囲にも当たらず、保存でも書かない
                if (slot.key().empty())
                {
                    NS_LOG_WARN("マテリアルスロットの名前が空なので飛ばす");
                    continue;
                }
                if (!slot->is_string())
                {
                    NS_LOG_WARN("マテリアルスロット {} の値が文字列でないので飛ばす", slot.key());
                    continue;
                }
                // 空のパスは .mat を差していないスロットで、glb の既定で描く
                const std::string& path = slot->get_ref<const std::string&>();
                if (path.empty())
                {
                    continue;
                }
                MaterialSlot read{.name = slot.key()};
                LoadAssetField(read.material, path);
                slots.push_back(std::move(read));
            }
            return slots;
        }

        // ベクトルは成分数の配列、回転と色は4成分の配列で保存する
        nlohmann::json FieldToJson(const void* owner, const FieldDesc& field)
        {
            switch (field.type)
            {
            case FieldType::Float:
                return ReadField<float>(owner, field);
            case FieldType::Int:
                return ReadField<int>(owner, field);
            case FieldType::Bool:
                return ReadField<bool>(owner, field);
            case FieldType::Vector2:
            {
                const Vector2 value = ReadField<Vector2>(owner, field);
                return nlohmann::json{value.x, value.y};
            }
            case FieldType::Vector3:
                return MakeVector3Json(ReadField<Vector3>(owner, field));
            case FieldType::Quaternion:
                // 配列の長さで Vector3 と区別できるため単キー object で包まない
                return MakeQuaternionJson(ReadField<Quaternion>(owner, field));
            case FieldType::Color:
                return MakeColorJson(ReadField<Color>(owner, field));
            case FieldType::OptionalColor:
            {
                const std::optional<Color> value = ReadField<std::optional<Color>>(owner, field);
                if (!value.has_value())
                {
                    return nlohmann::json(nullptr);
                }
                return MakeColorJson(*value);
            }
            case FieldType::String:
            case FieldType::Asset:
                return ReadField<std::string>(owner, field);
            case FieldType::ActorRef:
                return MakeRefValue(ReadField<ActorRef>(owner, field));
            case FieldType::Curve:
            {
                // 素の配列だと読み込み時に Vector3 と区別できないため {"curve": [[x,y], ...]} の単キー object で書く
                const Curve value = ReadField<Curve>(owner, field);
                nlohmann::json points = nlohmann::json::array();
                for (uint32 i = 0; i < value.count; ++i)
                {
                    const Curve::Key& key = value.keys[i];
                    if (key.mode == Curve::InterpMode::Linear)
                    {
                        points.push_back(nlohmann::json{key.x, key.y});
                        continue;
                    }
                    if (key.mode == Curve::InterpMode::AutoSmooth)
                    {
                        points.push_back(nlohmann::json{key.x, key.y, static_cast<int>(Curve::InterpMode::AutoSmooth)});
                        continue;
                    }
                    points.push_back(nlohmann::json{
                        key.x, key.y, static_cast<int>(Curve::InterpMode::Manual), key.inTangent, key.outTangent});
                }
                nlohmann::json out;
                out["curve"] = std::move(points);
                return out;
            }
            case FieldType::MaterialSlots:
                return MakeMaterialSlotsJson(ReadField<std::vector<MaterialSlot>>(owner, field));
            }
            return nlohmann::json{};
        }

        void WriteReadValue(void* owner, const FieldDesc& field, const void* in, const nlohmann::json& value)
        {
            const FieldWriteResult result = field.set(owner, in);
            if (result == FieldWriteResult::Written)
            {
                return;
            }
            NS_LOG_WARN(
                        "欄 {} に読んだ値 {} を書かず、今の値を残す: {}",
                        field.name,
                        value.dump(),
                        FieldWriteResultText(result));
        }

        // 型が合わなければ前方互換のため何もしない
        void JsonToField(void* owner, const FieldDesc& field, const nlohmann::json& value)
        {
            switch (field.type)
            {
            case FieldType::Float:
            {
                if (!value.is_number())
                {
                    return;
                }
                float v = value.get<float>();
                WriteReadValue(owner, field, &v, value);
                return;
            }
            case FieldType::Int:
            {
                // 手編集 JSON が 1.0 形式で書いても拾えるよう数値全般を受け、int へ切り捨てる
                if (!value.is_number())
                {
                    return;
                }
                int v = value.get<int>();
                WriteReadValue(owner, field, &v, value);
                return;
            }
            case FieldType::Bool:
            {
                if (!value.is_boolean())
                {
                    return;
                }
                bool v = value.get<bool>();
                WriteReadValue(owner, field, &v, value);
                return;
            }
            case FieldType::Vector2:
            {
                if (!value.is_array() || value.size() != 2u || !value[0].is_number() || !value[1].is_number())
                {
                    return;
                }
                const Vector2 v{value[0].get<float>(), value[1].get<float>()};
                WriteReadValue(owner, field, &v, value);
                return;
            }
            case FieldType::Vector3:
            {
                Vector3 v;
                if (ReadVector3(value, v))
                {
                    WriteReadValue(owner, field, &v, value);
                }
                return;
            }
            case FieldType::Quaternion:
            {
                Quaternion v;
                if (ReadQuaternion(value, v))
                {
                    WriteReadValue(owner, field, &v, value);
                }
                return;
            }
            case FieldType::Color:
            {
                Color v;
                if (!ReadColor(value, v))
                {
                    NS_LOG_WARN("色の欄 {} が [r,g,b,a] でないので読まない", field.name);
                    return;
                }
                WriteReadValue(owner, field, &v, value);
                return;
            }
            case FieldType::OptionalColor:
            {
                std::optional<Color> v;
                if (!ReadOptionalColor(value, v))
                {
                    NS_LOG_WARN("色の欄 {} が null か [r,g,b,a] でないので読まない", field.name);
                    return;
                }
                WriteReadValue(owner, field, &v, value);
                return;
            }
            case FieldType::String:
            case FieldType::Asset:
            {
                if (!value.is_string())
                {
                    return;
                }
                std::string v = value.get<std::string>();
                WriteReadValue(owner, field, &v, value);
                return;
            }
            case FieldType::ActorRef:
            {
                ActorRef v{};
                if (ReadRefValue(value, v))
                {
                    WriteReadValue(owner, field, &v, value);
                }
                return;
            }
            case FieldType::Curve:
            {
                if (!value.is_object())
                {
                    return;
                }
                const nlohmann::json::const_iterator it = value.find("curve");
                if (it == value.end() || !it->is_array())
                {
                    return;
                }
                Curve v{};
                for (const nlohmann::json& point : *it)
                {
                    if (v.count >= Curve::MAX_KEYS)
                    {
                        NS_LOG_WARN("Curve の点が上限を超えているため捨てる");
                        break;
                    }
                    // 点が 1 個壊れただけで全部を捨てると手編集の損害が広がるので、形の違う点だけ飛ばして残りを読む
                    if (!point.is_array())
                    {
                        continue;
                    }
                    const std::size_t pointSize = point.size();
                    if (pointSize != 2u && pointSize != 3u && pointSize != 5u)
                    {
                        NS_LOG_WARN("Curve の点の要素数が不正なため捨てる");
                        continue;
                    }
                    if (!point[0].is_number() || !point[1].is_number())
                    {
                        NS_LOG_WARN("Curve の点の座標が不正なため捨てる");
                        continue;
                    }

                    Curve::Key key{point[0].get<float>(), point[1].get<float>()};
                    if (pointSize >= 3u)
                    {
                        if (!point[2].is_number())
                        {
                            NS_LOG_WARN("Curve の点のモード番号が不正なため捨てる");
                            continue;
                        }

                        // 要素数とモード番号が食い違う点は手編集で壊れた点なので飛ばす
                        const int mode = point[2].get<int>();
                        if (pointSize == 3u)
                        {
                            if (mode != static_cast<int>(Curve::InterpMode::AutoSmooth))
                            {
                                continue;
                            }
                            key.mode = Curve::InterpMode::AutoSmooth;
                        }
                        else
                        {
                            if (mode != static_cast<int>(Curve::InterpMode::Manual))
                            {
                                NS_LOG_WARN("Curve の点のモード番号が不正なため捨てる");
                                continue;
                            }
                            if (!point[3].is_number() || !point[4].is_number())
                            {
                                NS_LOG_WARN("Curve の点の接線が不正なため捨てる");
                                continue;
                            }
                            key.mode = Curve::InterpMode::Manual;
                            key.inTangent = point[3].get<float>();
                            key.outTangent = point[4].get<float>();
                        }
                    }
                    // 曲線ごと捨てずに、float に収まらない値の点だけを飛ばす
                    if (!key.IsFinite())
                    {
                        NS_LOG_WARN("欄 {} の Curve の点 {} が非数か無限大のため捨てる", field.name, point.dump());
                        continue;
                    }
                    v.keys[v.count] = key;
                    ++v.count;
                }
                // 降順に書かれた記述だと Evaluate の昇順前提が崩れるため、読み込み直後に並べ直す
                v.SortKeys();
                WriteReadValue(owner, field, &v, value);
                return;
            }
            case FieldType::MaterialSlots:
            {
                if (!value.is_object())
                {
                    NS_LOG_WARN("マテリアルスロットの欄 {} が {{名前: .mat のパス}} でないので読まない", field.name);
                    return;
                }
                const std::vector<MaterialSlot> v = ReadMaterialSlots(value);
                WriteReadValue(owner, field, &v, value);
                return;
            }
            }
        }
    }

    nlohmann::json SerializeSubObjFields(const Object* comp)
    {
        NS_ASSERT(comp != nullptr, "部品が null");
        const ReflectionInfo* info = comp->GetReflection();
        if (info == nullptr)
        {
            NS_LOG_WARN("リフレクションの無い部品を直列化しようとした");
            return nlohmann::json::object();
        }
        return SerializeReflectedFields(comp, *info);
    }

    nlohmann::json SerializeReflectedFields(const void* owner, const ReflectionInfo& info)
    {
        nlohmann::json fields = nlohmann::json::object();
        for (std::size_t i = 0; i < info.fieldCount; ++i)
        {
            const FieldDesc& field = info.fields[i];
            fields[field.name] = FieldToJson(owner, field);
        }
        return fields;
    }

    std::size_t ApplyJsonFields(Object* comp, const nlohmann::json& fields)
    {
        NS_ASSERT(comp != nullptr, "部品が null");
        const ReflectionInfo* info = comp->GetReflection();
        if (info == nullptr)
        {
            return 0;
        }
        return ApplyReflectedFields(comp, *info, fields);
    }

    std::size_t ApplyReflectedFields(void* owner, const ReflectionInfo& info, const nlohmann::json& fields)
    {
        if (!fields.is_object())
        {
            return 0;
        }

        for (std::size_t i = 0; i < info.fieldCount; ++i)
        {
            const FieldDesc& field = info.fields[i];
            const nlohmann::json::const_iterator it = fields.find(field.name);
            if (it == fields.end())
            {
                continue;
            }
            JsonToField(owner, field, *it);
        }

        std::size_t unreadCount = 0;
        for (nlohmann::json::const_iterator entry = fields.begin(); entry != fields.end(); ++entry)
        {
            if (FindField(&info, entry.key()) != nullptr)
            {
                continue;
            }
            ++unreadCount;
            NS_LOG_WARN("{} の欄 {} を読む先が無い。値は既定のまま", info.typeName, entry.key());
        }
        return unreadCount;
    }
}
