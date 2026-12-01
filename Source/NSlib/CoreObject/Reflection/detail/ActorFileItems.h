#pragma once

// .actor の名前付き項目の並びを読み書きする関数のテンプレート

#include "NSlib/Core/Logger.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/Reflection/ItemVariant.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <functional>
#include <initializer_list>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace NS
{
    namespace detail
    {
        //! .actor の名前付き項目の並びの要素 1 つを読んだ結果
        template <typename T> struct ListedActorFileItem
        {
            std::optional<T> entry;
            std::string reason;
        };

        template <typename T>
        [[nodiscard]] std::vector<ListedActorFileItem<T>> ListNamedActorFileItems(
            const nlohmann::json& list,
            std::optional<T> (*parse)(const nlohmann::json&, std::string&),
            std::string_view itemLabel)
        {
            std::vector<ListedActorFileItem<T>> listed(list.size());
            std::set<std::string, std::less<>> names;
            for (std::size_t i = 0; i < list.size(); ++i)
            {
                std::optional<T> entry = parse(list[i], listed[i].reason);
                if (!entry.has_value())
                {
                    continue;
                }
                // 同じ名前を 2 つ持つと、始める物が並びの順で黙って決まる
                if (!names.insert(entry->name).second)
                {
                    listed[i].reason = std::format("名前 {} が前の{}と重なる", entry->name, itemLabel);
                    continue;
                }
                listed[i].entry = std::move(entry);
            }
            return listed;
        }

        template <typename T>
        [[nodiscard]] std::vector<T> ReadNamedActorFileItems(std::string_view actorFileName,
                                                             const nlohmann::json* list,
                                                             std::optional<T> (*parse)(const nlohmann::json&,
                                                                                       std::string&),
                                                             std::string_view keyName,
                                                             std::string_view itemLabel)
        {
            std::vector<T> items;
            if (list == nullptr)
            {
                return items;
            }
            if (!list->is_array())
            {
                NS_LOG_ERROR(Scene,
                             ".actor {} の{}の並び {} が配列でないので、{}を読まない",
                             actorFileName,
                             itemLabel,
                             keyName,
                             itemLabel);
                return items;
            }
            std::vector<ListedActorFileItem<T>> listed = ListNamedActorFileItems(*list, parse, itemLabel);
            for (std::size_t i = 0; i < listed.size(); ++i)
            {
                if (!listed[i].entry.has_value())
                {
                    NS_LOG_ERROR(
                        Scene, ".actor {} の {} 番目の{}を読まない。{}", actorFileName, i, itemLabel, listed[i].reason);
                    continue;
                }
                items.push_back(std::move(*listed[i].entry));
            }
            return items;
        }

        template <typename T>
        [[nodiscard]] nlohmann::json BuildNamedActorFileItemsJson(const nlohmann::json* current,
                                                                  const std::vector<T>& items,
                                                                  std::optional<T> (*parse)(const nlohmann::json&,
                                                                                            std::string&),
                                                                  nlohmann::json (*toJson)(const T&),
                                                                  std::string_view itemLabel)
        {
            nlohmann::json list = nlohmann::json::array();
            std::size_t next = 0;
            if (current != nullptr && current->is_array())
            {
                const std::vector<ListedActorFileItem<T>> listed = ListNamedActorFileItems(*current, parse, itemLabel);
                for (std::size_t i = 0; i < listed.size(); ++i)
                {
                    if (!listed[i].entry.has_value())
                    {
                        list.push_back((*current)[i]);
                        continue;
                    }
                    if (next < items.size())
                    {
                        list.push_back(toJson(items[next]));
                        ++next;
                    }
                }
            }
            for (; next < items.size(); ++next)
            {
                list.push_back(toJson(items[next]));
            }
            return list;
        }

        //! 種類がフィールドの表の外に持つ値を、フィールド fields から item へ読む関数
        template <class Variant>
        using ReadExtraItemFields = bool (*)(Variant& item, nlohmann::json& fields, std::string& error);

        //! 1 行の JSON から項目の種類 type とフィールド fields を読む
        template <class Variant>
        [[nodiscard]] std::optional<Variant> ParseItemRow(const nlohmann::json& row,
                                                          std::initializer_list<std::string_view> rowKeys,
                                                          std::string& error,
                                                          ReadExtraItemFields<Variant> readExtra = nullptr)
        {
            if (!row.is_object())
            {
                error = "行が object でない";
                return std::nullopt;
            }
            const nlohmann::json::const_iterator type = row.find("type");
            if (type == row.end() || !type->is_string())
            {
                error = "種類 type が無い";
                return std::nullopt;
            }
            const std::string& typeName = type->get_ref<const std::string&>();
            std::optional<Variant> item = MakeItem<Variant>(typeName);
            if (!item.has_value())
            {
                error = std::format("種類 {} を知らない", typeName);
                return std::nullopt;
            }
            for (nlohmann::json::const_iterator entry = row.begin(); entry != row.end(); ++entry)
            {
                const bool known = entry.key() == "type" || entry.key() == "fields" ||
                                   std::find(rowKeys.begin(), rowKeys.end(), entry.key()) != rowKeys.end();
                if (!known)
                {
                    NS_LOG_WARN(Scene, "種類 {} の行に読み手のいない欄 {} があり、読まない", typeName, entry.key());
                }
            }
            const nlohmann::json::const_iterator fields = row.find("fields");
            if (fields == row.end())
            {
                return item;
            }
            if (!fields->is_object())
            {
                error = "欄 fields が object でない";
                return std::nullopt;
            }
            nlohmann::json reflected = *fields;
            if (readExtra != nullptr && !readExtra(*item, reflected, error))
            {
                return std::nullopt;
            }
            const ReflectionInfo* info = ItemReflection(*item);
            if (info != nullptr)
            {
                (void)ApplyReflectedFields(ItemFields(*item), *info, reflected);
            }
            else if (!reflected.empty())
            {
                NS_LOG_WARN(Scene, "種類 {} は欄を持たないので、欄を読まない", typeName);
            }
            return item;
        }

        //! item の種類 type とフィールド fields を row へ書く
        template <class Variant> void WriteItemRow(const Variant& item, nlohmann::json& row)
        {
            row["type"] = ItemTypeName(item);
            nlohmann::json fields = nlohmann::json::object();
            const ReflectionInfo* info = ItemReflection(item);
            if (info != nullptr)
            {
                fields = SerializeReflectedFields(ItemFields(item), *info);
            }
            row["fields"] = std::move(fields);
        }
    }
}
