#include "NSlib/CoreObject/Reflection/SubObjEntry.h"
#include "NSlib/Core/Types.h"

#include "NSlib/CoreObject/ActorJson.h"

namespace NS
{
    namespace
    {
        nlohmann::json& EnsureObject(nlohmann::json& entry)
        {
            if (!entry.is_object())
            {
                entry = nlohmann::json::object();
            }
            return entry;
        }

        bool ReadFloat3(const nlohmann::json& value, Float3& out) noexcept
        {
            if (!value.is_array() || value.size() != 3u)
            {
                return false;
            }
            if (!value[0].is_number() || !value[1].is_number() || !value[2].is_number())
            {
                return false;
            }
            out = {value[0].get<float>(), value[1].get<float>(), value[2].get<float>()};
            return true;
        }
    }

    const nlohmann::json* FindFieldValue(const nlohmann::json& entry, std::string_view name) noexcept
    {
        if (!entry.is_object())
        {
            return nullptr;
        }
        const nlohmann::json::const_iterator it = entry.find(name);
        if (it == entry.end())
        {
            return nullptr;
        }
        return &*it;
    }

    float FieldFloat(const nlohmann::json& entry, std::string_view name, float fallback) noexcept
    {
        const nlohmann::json* value = FindFieldValue(entry, name);
        if (value == nullptr || !value->is_number())
        {
            return fallback;
        }
        return value->get<float>();
    }

    int FieldInt(const nlohmann::json& entry, std::string_view name, int fallback) noexcept
    {
        const nlohmann::json* value = FindFieldValue(entry, name);
        if (value == nullptr || !value->is_number())
        {
            return fallback;
        }
        return value->get<int>();
    }

    uint32 FieldUnsigned(const nlohmann::json& entry, std::string_view name, uint32 fallback) noexcept
    {
        const nlohmann::json* value = FindFieldValue(entry, name);
        if (value == nullptr || !value->is_number_unsigned())
        {
            return fallback;
        }
        return value->get<uint32>();
    }

    bool ReadVector3(const nlohmann::json& value, Vector3& out) noexcept
    {
        Float3 components{};
        if (!ReadFloat3(value, components))
        {
            return false;
        }
        out = Vector3{components};
        return true;
    }

    bool ReadQuaternion(const nlohmann::json& value, Quaternion& out) noexcept
    {
        if (!value.is_array() || value.size() != 4u)
        {
            return false;
        }
        if (!value[0].is_number() || !value[1].is_number() || !value[2].is_number() || !value[3].is_number())
        {
            return false;
        }
        out =
            Quaternion{value[0].get<float>(), value[1].get<float>(), value[2].get<float>(), value[3].get<float>()};
        return true;
    }

    Float3 FieldFloat3(const nlohmann::json& entry, std::string_view name, const Float3& fallback) noexcept
    {
        const nlohmann::json* value = FindFieldValue(entry, name);
        Float3 out = fallback;
        if (value != nullptr)
        {
            (void)ReadFloat3(*value, out);
        }
        return out;
    }

    Vector3 FieldVector3(const nlohmann::json& entry, std::string_view name, const Vector3& fallback) noexcept
    {
        return Vector3{FieldFloat3(entry, name, fallback.ToFloat3())};
    }

    Quaternion FieldQuaternion(const nlohmann::json& entry,
                                   std::string_view name,
                                   const Quaternion& fallback) noexcept
    {
        const nlohmann::json* value = FindFieldValue(entry, name);
        Quaternion out = fallback;
        if (value != nullptr)
        {
            (void)ReadQuaternion(*value, out);
        }
        return out;
    }

    std::string FieldString(const nlohmann::json& entry, std::string_view name, std::string_view fallback)
    {
        const nlohmann::json* value = FindFieldValue(entry, name);
        if (value == nullptr || !value->is_string())
        {
            return std::string(fallback);
        }
        return value->get<std::string>();
    }

    ActorRef FieldActorRef(const nlohmann::json& entry, std::string_view name) noexcept
    {
        const nlohmann::json* value = FindFieldValue(entry, name);
        ActorRef out{};
        if (value != nullptr)
        {
            (void)ReadRefValue(*value, out);
        }
        return out;
    }

    nlohmann::json MakeVector3Json(const Vector3& value)
    {
        return nlohmann::json{value.x, value.y, value.z};
    }

    nlohmann::json MakeQuaternionJson(const Quaternion& value)
    {
        return nlohmann::json{value.x, value.y, value.z, value.w};
    }

    bool HasField(const nlohmann::json& entry, std::string_view name) noexcept
    {
        return FindFieldValue(entry, name) != nullptr;
    }

    void SetField(nlohmann::json& entry, std::string_view name, float value)
    {
        EnsureObject(entry)[std::string(name)] = value;
    }

    void SetField(nlohmann::json& entry, std::string_view name, int value)
    {
        EnsureObject(entry)[std::string(name)] = value;
    }

    void SetField(nlohmann::json& entry, std::string_view name, bool value)
    {
        EnsureObject(entry)[std::string(name)] = value;
    }

    void SetField(nlohmann::json& entry, std::string_view name, const Vector3& value)
    {
        EnsureObject(entry)[std::string(name)] = MakeVector3Json(value);
    }

    void SetField(nlohmann::json& entry, std::string_view name, const Quaternion& value)
    {
        EnsureObject(entry)[std::string(name)] = MakeQuaternionJson(value);
    }

    void SetField(nlohmann::json& entry, std::string_view name, std::string_view value)
    {
        EnsureObject(entry)[std::string(name)] = std::string(value);
    }

    void SetField(nlohmann::json& entry, std::string_view name, const char* value)
    {
        SetField(entry, name, std::string_view{value});
    }

    void SetField(nlohmann::json& entry, std::string_view name, ActorRef value)
    {
        EnsureObject(entry)[std::string(name)] = MakeRefValue(value);
    }

}
