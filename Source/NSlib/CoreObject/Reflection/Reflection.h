#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Reflection/ActorRef.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreObject/Reflection/Curve.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace NS
{
    class Object;

    // 保存形式を変えず、フィールドの参照先の種類に合う素材を選ぶための情報
    enum class AssetKind
    {
        None,
        Mesh,
        Material,
        Animation,
        Effect,
        Sound,
    };

    template <class T> constexpr AssetKind AssetKindOf() noexcept
    {
        if constexpr (std::is_same_v<T, Mesh*>)
        {
            return AssetKind::Mesh;
        }
        else if constexpr (std::is_same_v<T, Material*>)
        {
            return AssetKind::Material;
        }
        else if constexpr (std::is_same_v<T, AnimClip*>)
        {
            return AssetKind::Animation;
        }
        else if constexpr (std::is_same_v<T, Effect*>)
        {
            return AssetKind::Effect;
        }
        else if constexpr (std::is_same_v<T, Sound*>)
        {
            return AssetKind::Sound;
        }
        return AssetKind::None;
    }

    // TODO: 角度のフィールドは素の float / Vector3 で、単位は欄名だけが持つ。Core/Math.h の Radians を FieldType へ足す
    enum class FieldType
    {
        Float,
        Int,
        Bool,
        Vector3,
        Quaternion,
        Color,
        String,
        ActorRef,
        Curve,
        Asset,
        Vector2,
        OptionalColor,
        MaterialSlots
    };

    template <class T> constexpr FieldType FieldTypeOf() noexcept
    {
        if constexpr (std::is_same_v<T, float>)
        {
            return FieldType::Float;
        }
        else if constexpr (std::is_same_v<T, int>)
        {
            return FieldType::Int;
        }
        else if constexpr (std::is_same_v<T, bool>)
        {
            return FieldType::Bool;
        }
        else if constexpr (std::is_same_v<T, Vector2>)
        {
            return FieldType::Vector2;
        }
        else if constexpr (std::is_same_v<T, Quaternion>)
        {
            return FieldType::Quaternion;
        }
        else if constexpr (std::is_same_v<T, Color>)
        {
            return FieldType::Color;
        }
        else if constexpr (std::is_same_v<T, std::optional<Color>>)
        {
            return FieldType::OptionalColor;
        }
        else if constexpr (std::is_same_v<T, std::string>)
        {
            return FieldType::String;
        }
        else if constexpr (std::is_same_v<T, ActorRef>)
        {
            return FieldType::ActorRef;
        }
        else if constexpr (std::is_same_v<T, Curve>)
        {
            return FieldType::Curve;
        }
        else if constexpr (IsAssetPointer<T>::value)
        {
            return FieldType::Asset;
        }
        else if constexpr (std::is_same_v<T, std::vector<MaterialSlot>>)
        {
            return FieldType::MaterialSlots;
        }
        else
        {
            static_assert(
                std::is_same_v<T, Vector3>,
                "FieldTypeOf の T は float / int / bool / NS::Vector2 / NS::Vector3 / NS::Quaternion / NS::Color / "
                "std::optional<NS::Color> / std::string / ActorRef / Curve / IsAssetPointer に並ぶ素材の姿のポインタ / "
                "std::vector<NS::MaterialSlot> のいずれか");
            return FieldType::Vector3;
        }
    }

    template <class Value> [[nodiscard]] bool IsFiniteFieldValue(const Value& value) noexcept
    {
        if constexpr (std::is_same_v<Value, float>)
        {
            return std::isfinite(value);
        }
        else if constexpr (std::is_same_v<Value, Vector2>)
        {
            return std::isfinite(value.x) && std::isfinite(value.y);
        }
        else if constexpr (std::is_same_v<Value, Vector3>)
        {
            return IsFinite(value);
        }
        else if constexpr (std::is_same_v<Value, Quaternion>)
        {
            return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z) && std::isfinite(value.w);
        }
        else if constexpr (std::is_same_v<Value, Color>)
        {
            return std::isfinite(value.r) && std::isfinite(value.g) && std::isfinite(value.b) && std::isfinite(value.a);
        }
        else if constexpr (std::is_same_v<Value, std::optional<Color>>)
        {
            return !value.has_value() || IsFiniteFieldValue(*value);
        }
        else if constexpr (std::is_same_v<Value, Curve>)
        {
            for (uint32 i = 0; i < value.count && i < Curve::MAX_KEYS; ++i)
            {
                if (!value.keys[i].IsFinite())
                {
                    return false;
                }
            }
            return true;
        }
        else
        {
            return true;
        }
    }

    struct FieldRange
    {
        float min = -std::numeric_limits<float>::max();
        float max = std::numeric_limits<float>::max();

        [[nodiscard]] static constexpr FieldRange Positive() noexcept
        {
            return FieldRange{EPSILON, std::numeric_limits<float>::max()};
        }
        [[nodiscard]] static constexpr FieldRange NonNegative() noexcept
        {
            return FieldRange{0.0f, std::numeric_limits<float>::max()};
        }
        [[nodiscard]] static constexpr FieldRange Unit() noexcept { return FieldRange{0.0f, 1.0f}; }

        [[nodiscard]] constexpr bool Contains(float value) const noexcept { return value >= min && value <= max; }
    };

    struct NoFieldRange
    {
    };

    enum class [[nodiscard]] FieldWriteResult
    {
        Written,
        NonFinite,
        OutOfRange,
    };

    [[nodiscard]] constexpr const char* FieldWriteResultText(FieldWriteResult result) noexcept
    {
        switch (result)
        {
        case FieldWriteResult::Written:
            return "書いた";
        case FieldWriteResult::NonFinite:
            return "非数か無限大";
        case FieldWriteResult::OutOfRange:
            return "範囲の外";
        }
        return "不明な結果";
    }

    // 登録のマクロの付け足しの引数から、見せる名前と範囲を型で拾う
    [[nodiscard]] constexpr const char* FieldLabelOf() noexcept
    {
        return nullptr;
    }
    [[nodiscard]] constexpr const char* FieldLabelOf(const char* label) noexcept
    {
        return label;
    }
    [[nodiscard]] constexpr const char* FieldLabelOf(FieldRange) noexcept
    {
        return nullptr;
    }
    [[nodiscard]] constexpr const char* FieldLabelOf(const char* label, FieldRange) noexcept
    {
        return label;
    }
    [[nodiscard]] constexpr NoFieldRange FieldRangeOf() noexcept
    {
        return NoFieldRange{};
    }
    [[nodiscard]] constexpr NoFieldRange FieldRangeOf(const char*) noexcept
    {
        return NoFieldRange{};
    }
    [[nodiscard]] constexpr FieldRange FieldRangeOf(FieldRange range) noexcept
    {
        return range;
    }
    [[nodiscard]] constexpr FieldRange FieldRangeOf(const char*, FieldRange range) noexcept
    {
        return range;
    }

    // 捨てる枝の型検査を避けるため、マクロの外のテンプレートで分岐する
    template <class Field> void ReadFieldValue(const Field& source, void* out) noexcept
    {
        if constexpr (IsAssetPointer<Field>::value)
        {
            static_cast<std::string*>(out)->assign(AssetFieldName(source));
        }
        else
        {
            *static_cast<Field*>(out) = source;
        }
    }

    template <class Field> void LoadFieldAsset(Field& field)
    {
        if constexpr (IsAssetPointer<Field>::value)
        {
            LoadAssetField(field, AssetFieldName(field));
        }
        else if constexpr (std::is_same_v<Field, std::vector<MaterialSlot>>)
        {
            LoadAssetField(field);
        }
    }

    //! 非有限か範囲の外なら書かずに理由を返す
    template <class Field, class Range>
    FieldWriteResult AssignFieldValue(Field& target, const void* in, [[maybe_unused]] const Range& range) noexcept
    {
        if constexpr (std::is_same_v<Range, FieldRange>)
        {
            static_assert(std::is_same_v<Field, float>, "範囲を付けられるのは float の欄だけ");
        }

        if constexpr (IsAssetPointer<Field>::value)
        {
            LoadAssetField(target, *static_cast<const std::string*>(in));
            return FieldWriteResult::Written;
        }
        else
        {
            const Field& value = *static_cast<const Field*>(in);
            if (!IsFiniteFieldValue(value))
            {
                return FieldWriteResult::NonFinite;
            }
            if constexpr (std::is_same_v<Range, FieldRange>)
            {
                if (!range.Contains(value))
                {
                    return FieldWriteResult::OutOfRange;
                }
            }
            target = value;
            return FieldWriteResult::Written;
        }
    }

    enum class FieldScope
    {
        Shared,
        Protected,
        Global,
    };

    struct FieldDesc
    {
        const char* name;
        FieldType type;
        void (*get)(const void* obj, void* outValue) noexcept;
        FieldWriteResult (*set)(void* obj, const void* inValue) noexcept;
        void (*load)(void* obj) = nullptr;
        AssetKind assetKind = AssetKind::None;
        const char* label = nullptr;
        FieldScope scope = FieldScope::Shared;
        bool useCodeDefaultWhenMissing = false;
    };

    [[nodiscard]] inline const char* FieldLabel(const FieldDesc& field) noexcept
    {
        if (field.label != nullptr)
        {
            return field.label;
        }
        return field.name;
    }

    struct FieldGroup
    {
        const char* name;
        std::size_t firstField;
    };

    struct SubObjInfo
    {
        const char* key;
        Object* (*get)(const Object* owner) noexcept;
        const void* (*member)(const Object* owner) noexcept;
    };

    // オーバーロードで同じクラス内の直前の宣言を数える。基底の行は従来どおり別にたどる。
    inline constexpr std::size_t MAX_REFLECTION_ENTRIES = 128;

    template <std::size_t N> struct ReflectionIndex : ReflectionIndex<N - 1>
    {
        static constexpr std::size_t value = N;
    };

    template <> struct ReflectionIndex<0>
    {
        static constexpr std::size_t value = 0;
    };

    template <class Owner, auto Member> struct SubObjDeclaration
    {
        const char* key;

        [[nodiscard]] constexpr SubObjInfo MakeInfo() const noexcept
        {
            return {key,
                    +[](const Object* owner) noexcept -> Object* {
                        return (static_cast<const Owner*>(owner)->*Member).get();
                    },
                    +[](const Object* owner) noexcept -> const void* {
                        return &(static_cast<const Owner*>(owner)->*Member);
                    }};
        }
    };

    template <class T> [[nodiscard]] std::span<const SubObjInfo> ReflectedSubObjMembers() noexcept
    {
        constexpr auto count = decltype(T::CountSubObjMembers(ReflectionIndex<MAX_REFLECTION_ENTRIES>{}))::value;
        if constexpr (count > 0)
        {
            static constexpr auto members = []<std::size_t... I>(std::index_sequence<I...>) {
                return std::array<SubObjInfo, sizeof...(I)>{T::DescribeSubObj(ReflectionIndex<I>{}).MakeInfo()...};
            }(std::make_index_sequence<count>{});
            return members;
        }
        else
        {
            return {};
        }
    }

    struct ReflectionInfo
    {
        const char* typeName;
        const FieldDesc* fields; // フィールド記述子配列 (static 寿命)
        std::size_t fieldCount;
        const ReflectionInfo* base;
        const FieldGroup* groups = nullptr;
        std::size_t groupCount = 0;
        const SubObjInfo* subObjs = nullptr;
        std::size_t subObjCount = 0;
    };

    // マクロが宣言順に積む、値のフィールドまたは見出し
    struct ReflectEntry
    {
        FieldDesc field;
        const char* group;
    };

    class ReflectedFields
    {
    public:
        explicit ReflectedFields(std::span<const ReflectEntry> entries) noexcept
        {
            for (const ReflectEntry& entry : entries)
            {
                if (entry.group != nullptr)
                {
                    m_groups.push_back(FieldGroup{entry.group, m_fields.size()});
                }
                else
                {
                    m_fields.push_back(entry.field);
                }
            }
        }
        ReflectedFields(const ReflectedFields&) = delete;
        ReflectedFields& operator=(const ReflectedFields&) = delete;

        //! 戻り値の配列参照は、このオブジェクトが生存している間だけ有効
        [[nodiscard]] ReflectionInfo MakeInfo(const char* typeName,
                                              const ReflectionInfo* base,
                                              std::span<const SubObjInfo> subObjs) const noexcept
        {
            return ReflectionInfo{typeName,
                                  m_fields.data(),
                                  m_fields.size(),
                                  base,
                                  m_groups.data(),
                                  m_groups.size(),
                                  subObjs.data(),
                                  subObjs.size()};
        }

    private:
        std::vector<FieldDesc> m_fields;
        std::vector<FieldGroup> m_groups;
    };

    template <class TBase = void> [[nodiscard]] const ReflectionInfo* ReflectionBaseOf() noexcept
    {
        if constexpr (std::is_same_v<TBase, void>)
        {
            return nullptr;
        }
        else
        {
            return TBase::StaticReflection();
        }
    }

    template <class T> [[nodiscard]] const ReflectedFields* ReflectedFieldTable() noexcept
    {
        constexpr auto count = decltype(T::CountFieldEntries(ReflectionIndex<MAX_REFLECTION_ENTRIES>{}))::value;
        if constexpr (count > 0)
        {
            static constexpr auto entries = []<std::size_t... I>(std::index_sequence<I...>) {
                return std::array<ReflectEntry, sizeof...(I)>{T::DescribeField(ReflectionIndex<I>{})...};
            }(std::make_index_sequence<count>{});
            static const ReflectedFields fields{entries};
            return &fields;
        }
        else
        {
            return nullptr;
        }
    }

    template <class T, class TBase> ReflectionInfo MakeTypeReflection(const char* name) noexcept
    {
        const ReflectionInfo* base = ReflectionBaseOf<TBase>();
        const std::span<const SubObjInfo> subObjs = ReflectedSubObjMembers<T>();
        if (const ReflectedFields* fields = ReflectedFieldTable<T>())
        {
            return fields->MakeInfo(name, base, subObjs);
        }
        return {name, nullptr, 0, base, nullptr, 0, subObjs.data(), subObjs.size()};
    }

    [[nodiscard]] inline const FieldDesc* FindField(const ReflectionInfo* info, std::string_view name) noexcept
    {
        if (info == nullptr)
        {
            return nullptr;
        }
        for (std::size_t i = 0; i < info->fieldCount; ++i)
        {
            if (name == info->fields[i].name)
            {
                return &info->fields[i];
            }
        }
        return nullptr;
    }
}

#define NS_REFLECT_CONCAT_INNER(a, b) a##b
#define NS_REFLECT_CONCAT(a, b) NS_REFLECT_CONCAT_INNER(a, b)

#define NS_REFLECT_ENTRY(...)                                                                                         \
    NS_REFLECT_ENTRY_AT(NS_REFLECT_CONCAT(reflectedFieldIndex_, __LINE__), __VA_ARGS__)

#define NS_REFLECT_ENTRY_AT(index, ...)                                                                               \
    enum : std::size_t { index = decltype(CountFieldEntries(NS::ReflectionIndex<NS::MAX_REFLECTION_ENTRIES>{}))::value };\
    static NS::ReflectionIndex<index + 1> CountFieldEntries(NS::ReflectionIndex<index + 1>);                          \
    static constexpr NS::ReflectEntry DescribeField(NS::ReflectionIndex<index>) noexcept                              \
    {                                                                                                                 \
        return __VA_ARGS__;                                                                                           \
    }                                                                                                                 \
    static_assert(index < NS::MAX_REFLECTION_ENTRIES, "Too many reflected fields");

#define NS_FIELD(Type, member, name, ...)                                                                             \
    NS_BIND_SCOPED_FIELD(member, NS::FieldScope::Shared, name, __VA_ARGS__)                                           \
    Type member

#define NS_PROTECTED_FIELD(Type, member, name, ...)                                                                   \
    NS_BIND_SCOPED_FIELD(member, NS::FieldScope::Protected, name, __VA_ARGS__)                                        \
    Type member

#define NS_GLOBAL_FIELD(Type, member, name, ...)                                                                      \
    NS_BIND_SCOPED_FIELD(member, NS::FieldScope::Global, name, __VA_ARGS__)                                           \
    Type member

#define NS_BIND_FIELD(member, name, ...)                                                                              \
    NS_BIND_SCOPED_FIELD(member, NS::FieldScope::Shared, name, __VA_ARGS__)

#define NS_BIND_SCOPED_FIELD(member, fieldScope, name, ...)                                                           \
    NS_REFLECT_ENTRY(NS::ReflectEntry{                                                                                \
        NS::FieldDesc{                                                                                                \
            name,                                                                                                     \
            NS::FieldTypeOf<decltype(ReflectedOwner::member)>(),                                                      \
            +[](const void* owner, void* out) noexcept {                                                              \
                NS::ReadFieldValue(static_cast<const ReflectedOwner*>(owner)->member, out);                           \
            },                                                                                                        \
            +[](void* owner, const void* in) noexcept {                                                               \
                return NS::AssignFieldValue(static_cast<ReflectedOwner*>(owner)->member, in,                          \
                                            NS::FieldRangeOf(__VA_ARGS__));                                           \
            },                                                                                                        \
            +[](void* owner) { NS::LoadFieldAsset(static_cast<ReflectedOwner*>(owner)->member); },                    \
            NS::AssetKindOf<decltype(ReflectedOwner::member)>(),                                                      \
            NS::FieldLabelOf(__VA_ARGS__),                                                                            \
            fieldScope},                                                                                              \
        nullptr})

#define NS_GROUP(groupName) NS_REFLECT_ENTRY(NS::ReflectEntry{NS::FieldDesc{}, groupName})

#define NS_ACCESSOR(ValueType, name, getterCall, setterCall, ...)                                                     \
    NS_ACCESSOR_ENTRY(ValueType, name, getterCall, setterCall, NS::FieldScope::Shared, false, __VA_ARGS__)

#define NS_PROTECTED_ACCESSOR(ValueType, name, getterCall, setterCall, ...)                                           \
    NS_ACCESSOR_ENTRY(ValueType, name, getterCall, setterCall, NS::FieldScope::Protected, false, __VA_ARGS__)

#define NS_GLOBAL_ACCESSOR(ValueType, name, getterCall, setterCall, ...)                                              \
    NS_ACCESSOR_ENTRY(ValueType, name, getterCall, setterCall, NS::FieldScope::Global, false, __VA_ARGS__)

#define NS_GLOBAL_DEFAULT_ACCESSOR(ValueType, name, getterCall, setterCall, ...)                                      \
    NS_ACCESSOR_ENTRY(ValueType, name, getterCall, setterCall, NS::FieldScope::Global, true, __VA_ARGS__)

#define NS_ACCESSOR_ENTRY(ValueType, name, getterCall, setterCall, fieldScope, useCodeDefault, ...)                   \
    NS_REFLECT_ENTRY(NS::ReflectEntry{                                                                                \
        NS::FieldDesc{                                                                                                \
            name,                                                                                                     \
            NS::FieldTypeOf<ValueType>(),                                                                             \
            +[](const void* owner, void* out) noexcept {                                                              \
                *static_cast<ValueType*>(out) = static_cast<const ReflectedOwner*>(owner)->getterCall;                \
            },                                                                                                        \
            +[](void* owner, const void* in) noexcept {                                                               \
                const ValueType& value = *static_cast<const ValueType*>(in);                                          \
                if (!NS::IsFiniteFieldValue(value))                                                                   \
                {                                                                                                     \
                    return NS::FieldWriteResult::NonFinite;                                                           \
                }                                                                                                     \
                static_cast<ReflectedOwner*>(owner)->setterCall(value);                                               \
                return NS::FieldWriteResult::Written;                                                                 \
            },                                                                                                        \
            nullptr,                                                                                                  \
            NS::AssetKind::None,                                                                                      \
            {__VA_ARGS__},                                                                                            \
            fieldScope,                                                                                               \
            useCodeDefault},                                                                                          \
        nullptr})

#define NS_REFLECT_MEMBER_DECLARATIONS(ThisType)                                                                      \
    using ReflectedOwner = ThisType;                                                                                  \
    static NS::ReflectionIndex<0> CountFieldEntries(NS::ReflectionIndex<0>);                                          \
    static NS::ReflectionIndex<0> CountSubObjMembers(NS::ReflectionIndex<0>);                                         \
    friend const NS::ReflectedFields* NS::ReflectedFieldTable<ThisType>() noexcept;                                   \
    friend std::span<const NS::SubObjInfo> NS::ReflectedSubObjMembers<ThisType>() noexcept;

#define NS_SUBOBJ(Type, memberName, savedKey)                                                                         \
    std::unique_ptr<Type> memberName;                                                                                 \
    static constexpr auto memberName##_reflectionIndex =                                                              \
        decltype(CountSubObjMembers(NS::ReflectionIndex<NS::MAX_REFLECTION_ENTRIES>{}))::value;                       \
    static NS::ReflectionIndex<memberName##_reflectionIndex + 1>                                                      \
    CountSubObjMembers(NS::ReflectionIndex<memberName##_reflectionIndex + 1>);                                        \
    static constexpr auto DescribeSubObj(NS::ReflectionIndex<memberName##_reflectionIndex>) noexcept                  \
    {                                                                                                                 \
        return NS::SubObjDeclaration<ReflectedOwner, &ReflectedOwner::memberName>{savedKey};                          \
    }                                                                                                                 \
    static_assert(memberName##_reflectionIndex < NS::MAX_REFLECTION_ENTRIES, "Too many reflected subobjects")

#define NS_REFLECT_DECLARE(ThisType)                                                                                  \
    NS_REFLECT_MEMBER_DECLARATIONS(ThisType)                                                                          \
    [[nodiscard]] static const NS::ReflectionInfo* StaticReflection() noexcept;                                       \
    [[nodiscard]] const NS::ReflectionInfo* GetReflection() const noexcept override                                   \
    {                                                                                                                 \
        return StaticReflection();                                                                                    \
    }

#define NS_REFLECT_IMPL(ThisType, BaseType)                                                                           \
    const NS::ReflectionInfo* ThisType::StaticReflection() noexcept                                                   \
    {                                                                                                                 \
        static const NS::ReflectionInfo info = NS::MakeTypeReflection<ThisType, BaseType>(#ThisType);                 \
        return &info;                                                                                                 \
    }

#define NS_REFLECT_TYPE(ThisType, BaseType)                                                                           \
    NS_REFLECT_MEMBER_DECLARATIONS(ThisType)                                                                          \
    [[nodiscard]] static const NS::ReflectionInfo* StaticReflection() noexcept                                        \
    {                                                                                                                 \
        static const NS::ReflectionInfo info = NS::MakeTypeReflection<ThisType, BaseType>(#ThisType);                 \
        return &info;                                                                                                 \
    }

#define NS_REFLECT_CLASS(ThisType, BaseType)                                                                          \
    NS_REFLECT_TYPE(ThisType, BaseType)                                                                               \
    [[nodiscard]] const NS::ReflectionInfo* GetReflection() const noexcept override                                   \
    {                                                                                                                 \
        return StaticReflection();                                                                                    \
    }

#define NS_REFLECT_VALUE(ThisType) NS_REFLECT_TYPE(ThisType, void)
