#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Reflection/ActorRef.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreObject/Reflection/Curve.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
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
        OptionalColor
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
        else
        {
            static_assert(
                std::is_same_v<T, Vector3>,
                "FieldTypeOf の T は float / int / bool / NS::Vector2 / NS::Vector3 / NS::Quaternion / NS::Color / "
                "std::optional<NS::Color> / std::string / ActorRef / Curve / IsAssetPointer に並ぶ素材の姿のポインタ のいずれか");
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

    // マクロが宣言順に積む、値のフィールド・見出し・サブオブジェクトメンバーのいずれか
    struct ReflectEntry
    {
        FieldDesc field;
        const char* group;
        SubObjInfo subObj{};
    };

    class ReflectedFields
    {
    public:
        explicit ReflectedFields(std::span<const ReflectEntry> entries) noexcept
        {
            for (const ReflectEntry& entry : entries)
            {
                if (entry.subObj.key != nullptr)
                {
                    m_subObjs.push_back(entry.subObj);
                }
                else if (entry.group != nullptr)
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
        [[nodiscard]] ReflectionInfo MakeInfo(const char* typeName, const ReflectionInfo* base) const noexcept
        {
            return ReflectionInfo{typeName,
                                  m_fields.data(),
                                  m_fields.size(),
                                  base,
                                  m_groups.data(),
                                  m_groups.size(),
                                  m_subObjs.data(),
                                  m_subObjs.size()};
        }

    private:
        std::vector<SubObjInfo> m_subObjs;
        std::vector<FieldDesc> m_fields;
        std::vector<FieldGroup> m_groups;
    };

    template <class TBase> [[nodiscard]] const ReflectionInfo* ReflectionBaseOf() noexcept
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

#define NS_REFLECT_BEGIN(ThisType, BaseType)                                                                           \
    [[nodiscard]] static const NS::ReflectionInfo* StaticReflection() noexcept                                         \
    {                                                                                                                  \
        using Self = ThisType;                                                                                         \
        using ReflectBase = BaseType;                                                                                  \
        static constexpr const char* TYPE_NAME = #ThisType;                                                           \
        static const NS::ReflectEntry ENTRIES[] = {

#define NS_FIELD(member, name, ...) NS_FIELD_ENTRY(member, name, NS::FieldScope::Shared, __VA_ARGS__)

//! NS_FIELD に、派生の .actor でも値を変えてよい項目として登録する
#define NS_PROTECTED_FIELD(member, name, ...) NS_FIELD_ENTRY(member, name, NS::FieldScope::Protected, __VA_ARGS__)

//! NS_FIELD に、シーンに置いたアクターでも値を変えてよい項目として登録する
#define NS_GLOBAL_FIELD(member, name, ...) NS_FIELD_ENTRY(member, name, NS::FieldScope::Global, __VA_ARGS__)

// NS_FIELD・NS_PROTECTED_FIELD・NS_GLOBAL_FIELD の中身
#define NS_FIELD_ENTRY(member, name, fieldScope, ...)                                                                  \
    NS::ReflectEntry{                                                                                                  \
        NS::FieldDesc{                                                                                                 \
            name,                                                                                                      \
            NS::FieldTypeOf<decltype(Self::member)>(),                                                                 \
            +[](const void* c, void* out) noexcept { NS::ReadFieldValue(static_cast<const Self*>(c)->member, out); },  \
            +[](void* c, const void* in) noexcept {                                                                    \
                return NS::AssignFieldValue(static_cast<Self*>(c)->member, in, NS::FieldRangeOf(__VA_ARGS__));         \
            },                                                                                                         \
            +[](void* c) { NS::LoadFieldAsset(static_cast<Self*>(c)->member); },                                       \
            NS::AssetKindOf<decltype(Self::member)>(),                                                                 \
            NS::FieldLabelOf(__VA_ARGS__),                                                                             \
            fieldScope},                                                                                               \
        nullptr},

#define NS_GROUP(groupName) NS::ReflectEntry{NS::FieldDesc{}, groupName},

//! 基底の private や検証付きフィールドを getter/setter 経由で登録する
#define NS_ACCESSOR(ValueType, name, getterCall, setterCall, ...)                                                      \
    NS_ACCESSOR_ENTRY(ValueType, name, getterCall, setterCall, NS::FieldScope::Shared, __VA_ARGS__)

//! NS_ACCESSOR に、派生の .actor でも値を変えてよい項目として登録する
#define NS_PROTECTED_ACCESSOR(ValueType, name, getterCall, setterCall, ...)                                            \
    NS_ACCESSOR_ENTRY(ValueType, name, getterCall, setterCall, NS::FieldScope::Protected, __VA_ARGS__)

//! NS_ACCESSOR に、シーンに置いたアクターでも値を変えてよい項目として登録する
#define NS_GLOBAL_ACCESSOR(ValueType, name, getterCall, setterCall, ...)                                               \
    NS_ACCESSOR_ENTRY(ValueType, name, getterCall, setterCall, NS::FieldScope::Global, __VA_ARGS__)

//! 旧い .actor で欄が省略されている時は、C++ の初期値を読む。
#define NS_GLOBAL_DEFAULT_ACCESSOR(ValueType, name, getterCall, setterCall, ...)                                       \
    NS_ACCESSOR_ENTRY_WITH_DEFAULT(ValueType, name, getterCall, setterCall, NS::FieldScope::Global, true, __VA_ARGS__)

// NS_ACCESSOR・NS_PROTECTED_ACCESSOR・NS_GLOBAL_ACCESSOR の中身
#define NS_ACCESSOR_ENTRY(ValueType, name, getterCall, setterCall, fieldScope, ...)                                    \
    NS_ACCESSOR_ENTRY_WITH_DEFAULT(ValueType, name, getterCall, setterCall, fieldScope, false, __VA_ARGS__)

#define NS_ACCESSOR_ENTRY_WITH_DEFAULT(ValueType, name, getterCall, setterCall, fieldScope, useCodeDefault, ...)        \
    NS::ReflectEntry{NS::FieldDesc{name,                                                                               \
                                   NS::FieldTypeOf<ValueType>(),                                                       \
                                   +[](const void* c, void* out) noexcept {                                            \
                                       *static_cast<ValueType*>(out) = static_cast<const Self*>(c)->getterCall;        \
                                   },                                                                                  \
                                   +[](void* c, const void* in) noexcept {                                             \
                                       const ValueType& value = *static_cast<const ValueType*>(in);                    \
                                       if (!NS::IsFiniteFieldValue(value))                                             \
                                       {                                                                               \
                                           return NS::FieldWriteResult::NonFinite;                                     \
                                       }                                                                               \
                                       static_cast<Self*>(c)->setterCall(value);                                       \
                                       return NS::FieldWriteResult::Written;                                           \
                                   },                                                                                  \
                                   nullptr,                                                                            \
                                   NS::AssetKind::None,                                                                \
                                   {__VA_ARGS__},                                                                      \
                                   fieldScope,                                                                        \
                                   useCodeDefault},                                                                    \
                     nullptr},

#define NS_REFLECT_END()                                                                                               \
    NS_REFLECT_END_VALUE()                                                                                             \
    [[nodiscard]] const NS::ReflectionInfo* GetReflection() const noexcept override                                    \
    {                                                                                                                  \
        return StaticReflection();                                                                                     \
    }

#define NS_SUBOBJ(memberName, savedKey)                                                                              \
    NS::ReflectEntry{NS::FieldDesc{},                                                                                  \
                     nullptr,                                                                                          \
                     NS::SubObjInfo{savedKey,                                                                        \
                                      +[](const NS::Object* owner) noexcept -> NS::Object* {                           \
                                          return static_cast<const Self*>(owner)->memberName.get();                    \
                                      },                                                                               \
                                      +[](const NS::Object* owner) noexcept -> const void* {                           \
                                          return &static_cast<const Self*>(owner)->memberName;                         \
                                      }}},

// サブオブジェクトの型を前方宣言するクラスでは、情報の定義を実装ファイルへ置く
#define NS_REFLECT_DECLARE()                                                                                           \
    [[nodiscard]] static const NS::ReflectionInfo* StaticReflection() noexcept;                                        \
    [[nodiscard]] const NS::ReflectionInfo* GetReflection() const noexcept override                                    \
    {                                                                                                                  \
        return StaticReflection();                                                                                     \
    }

#define NS_REFLECT_BEGIN_IMPL(ThisType, BaseType)                                                                      \
    const NS::ReflectionInfo* ThisType::StaticReflection() noexcept                                                    \
    {                                                                                                                  \
        using Self = ThisType;                                                                                         \
        using ReflectBase = BaseType;                                                                                  \
        static constexpr const char* TYPE_NAME = #ThisType;                                                           \
        static const NS::ReflectEntry ENTRIES[] = {

// NS_REFLECT_BEGIN_IMPL の終了
#define NS_REFLECT_END_IMPL() NS_REFLECT_END_VALUE()

#define NS_REFLECT_END_VALUE()                                                                                         \
    }                                                                                                                  \
    ;                                                                                                                  \
    static const NS::ReflectedFields FIELDS{ENTRIES};                                                              \
    static const NS::ReflectionInfo INFO = FIELDS.MakeInfo(TYPE_NAME, NS::ReflectionBaseOf<ReflectBase>());       \
    return &INFO;                                                                                                    \
    }

#define NS_REFLECT_NONE(ThisType, BaseType)                                                                            \
    [[nodiscard]] static const NS::ReflectionInfo* StaticReflection() noexcept                                         \
    {                                                                                                                  \
        static const NS::ReflectionInfo INFO{#ThisType, nullptr, 0, NS::ReflectionBaseOf<BaseType>()};               \
        return &INFO;                                                                                                \
    }                                                                                                                  \
    [[nodiscard]] const NS::ReflectionInfo* GetReflection() const noexcept override                                    \
    {                                                                                                                  \
        return StaticReflection();                                                                                     \
    }
