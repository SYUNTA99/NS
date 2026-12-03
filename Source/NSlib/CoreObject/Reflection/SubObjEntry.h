#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Reflection/ActorRef.h"

#pragma warning(push, 0)
#include "ThirdParty/nlohmann/json.hpp"
#pragma warning(pop)

#include "NSlib/Core/Types.h"
#include <string>
#include <string_view>

namespace NS
{
    [[nodiscard]] bool ReadVector3(const nlohmann::json& value, Vector3& out) noexcept;
    [[nodiscard]] bool ReadQuaternion(const nlohmann::json& value, Quaternion& out) noexcept;
    [[nodiscard]] nlohmann::json MakeVector3Json(const Vector3& value);
    [[nodiscard]] nlohmann::json MakeQuaternionJson(const Quaternion& value);

    [[nodiscard]] const nlohmann::json* FindFieldValue(const nlohmann::json& entry, std::string_view name) noexcept;

    [[nodiscard]] float FieldFloat(const nlohmann::json& entry, std::string_view name, float fallback) noexcept;
    [[nodiscard]] int FieldInt(const nlohmann::json& entry, std::string_view name, int fallback) noexcept;
    [[nodiscard]] uint32 FieldUnsigned(const nlohmann::json& entry,
                                           std::string_view name,
                                           uint32 fallback) noexcept;
    [[nodiscard]] Float3 FieldFloat3(const nlohmann::json& entry,
                                    std::string_view name,
                                    const Float3& fallback) noexcept;
    [[nodiscard]] Vector3 FieldVector3(const nlohmann::json& entry,
                                           std::string_view name,
                                           const Vector3& fallback) noexcept;
    [[nodiscard]] Quaternion FieldQuaternion(const nlohmann::json& entry,
                                                 std::string_view name,
                                                 const Quaternion& fallback) noexcept;
    [[nodiscard]] std::string FieldString(const nlohmann::json& entry,
                                          std::string_view name,
                                          std::string_view fallback);
    [[nodiscard]] ActorRef FieldActorRef(const nlohmann::json& entry, std::string_view name) noexcept;
    [[nodiscard]] bool HasField(const nlohmann::json& entry, std::string_view name) noexcept;

    void SetField(nlohmann::json& entry, std::string_view name, float value);
    void SetField(nlohmann::json& entry, std::string_view name, int value);
    void SetField(nlohmann::json& entry, std::string_view name, bool value);
    void SetField(nlohmann::json& entry, std::string_view name, const Vector3& value);
    void SetField(nlohmann::json& entry, std::string_view name, const Quaternion& value);
    void SetField(nlohmann::json& entry, std::string_view name, std::string_view value);
    void SetField(nlohmann::json& entry, std::string_view name, const char* value);
    void SetField(nlohmann::json& entry, std::string_view name, ActorRef value);

}
