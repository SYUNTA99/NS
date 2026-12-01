#pragma once

#include "NSlib/CoreObject/Reflection/Reflection.h"

#include <optional>
#include <string_view>
#include <type_traits>
#include <variant>

namespace NS
{
    // .actor の項目の並びを std::variant で持つ型に共通の関数

    template <class Kind>
    concept HasReflectedItemFields = requires { Kind::StaticReflection(); };

    template <class Variant> [[nodiscard]] std::string_view ItemTypeName(const Variant& item) noexcept
    {
        return std::visit([]<class Kind>(const Kind& value) -> std::string_view { return value.typeName; }, item);
    }

    template <class Variant> [[nodiscard]] std::string_view ItemLabel(const Variant& item) noexcept
    {
        return std::visit([]<class Kind>(const Kind& value) -> std::string_view { return value.label; }, item);
    }

    namespace detail
    {
        template <class Variant, class Kind> void TryMakeItem(std::string_view name, std::optional<Variant>& result)
        {
            if (!result.has_value() && name == Kind{}.typeName)
            {
                result.emplace(std::in_place_type<Kind>);
            }
        }
    }

    template <class... Kinds>
    [[nodiscard]] std::optional<std::variant<Kinds...>> MakeItemOf(std::string_view name,
                                                                   std::type_identity<std::variant<Kinds...>>)
    {
        std::optional<std::variant<Kinds...>> result;
        (detail::TryMakeItem<std::variant<Kinds...>, Kinds>(name, result), ...);
        return result;
    }

    template <class Variant> [[nodiscard]] std::optional<Variant> MakeItem(std::string_view typeName)
    {
        return MakeItemOf(typeName, std::type_identity<Variant>{});
    }

    template <class Variant> [[nodiscard]] const ReflectionInfo* ItemReflection(const Variant& item) noexcept
    {
        return std::visit(
            []<class Kind>(const Kind&) -> const ReflectionInfo* {
                if constexpr (HasReflectedItemFields<Kind>)
                {
                    return Kind::StaticReflection();
                }
                else
                {
                    return nullptr;
                }
            },
            item);
    }

    template <class Variant> [[nodiscard]] void* ItemFields(Variant& item) noexcept
    {
        return std::visit([]<class Kind>(Kind& value) -> void* { return &value; }, item);
    }

    template <class Variant> [[nodiscard]] const void* ItemFields(const Variant& item) noexcept
    {
        return std::visit([]<class Kind>(const Kind& value) -> const void* { return &value; }, item);
    }
}
