#pragma once

//! アクターの持ち物のリフレクション情報から、ImGui編集用UIを自動生成するインスペクタヘルパー

#include "NSlib/CoreObject/Reflection/Reflection.h"

#include "NSlib/Core/Types.h"
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    class Object;
    class SceneActor;
    struct Curve;
}

namespace NS
{
    namespace Ed
    {
        struct EditorAppearance;

        //! ActorRef のフィールドで参照可能なオブジェクトの選択肢
        struct ActorRefOption
        {
            uint32 id = 0;
            std::string label;
        };

        //! 1フレームのアクターの持ち物の編集で起きた相互作用の集約
        struct SubObjEditResult
        {
            std::optional<uint32> requestedParentId;
            bool changed = false;
            bool activated = false;
            bool committed = false;

            Object* revertTarget = nullptr;
            const FieldDesc* revertField = nullptr;

            Object* changedTarget = nullptr;
            const FieldDesc* changedField = nullptr;
        };

        [[nodiscard]] bool ShowsOverride(const Object* comp,
                                         const char* partKey,
                                         const FieldDesc& field,
                                         const SceneActor* actor);

        [[nodiscard]] SubObjEditResult DrawReflectedSubObj(Object* comp,
                                                               std::span<const ActorRefOption> refOptions = {},
                                                               const char* partKey = nullptr,
                                                               const SceneActor* actor = nullptr,
                                                               const EditorAppearance* appearance = nullptr) noexcept;

        struct ValueEditResult
        {
            bool changed = false;
            bool activated = false;
            bool committed = false;
            const FieldDesc* changedField = nullptr;
        };

        [[nodiscard]] ValueEditResult DrawReflectedValue(void* value,
                                                         const ReflectionInfo& info,
                                                         std::span<const ActorRefOption> refOptions = {}) noexcept;

        void CurveGraphXRange(const Curve& curve, float& outMin, float& outMax) noexcept;

        //! T は NS_REFLECT_END_VALUE でフィールドを宣言した型
        template <class T> [[nodiscard]] ValueEditResult DrawReflectedValue(T& value) noexcept
        {
            return DrawReflectedValue(&value, *T::StaticReflection());
        }
    }
}
