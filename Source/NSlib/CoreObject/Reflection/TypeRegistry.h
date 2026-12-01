#pragma once

#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/SceneActor.h"

#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace NS
{
    using ActorCreateFn = std::unique_ptr<SceneActor> (*)();

    //! NS_CLASS で登録した SceneActor をクラス名から生成する
    class TypeRegistry
    {
    public:
        [[nodiscard]] static TypeRegistry& Get() noexcept;

        struct Entry
        {
            const char* className;
            ActorCreateFn create;
            const char* label;
        };

        void Register(const char* className, ActorCreateFn create, const char* label = nullptr);

        [[nodiscard]] const std::vector<Entry>& Entries() const noexcept;

        [[nodiscard]] const Entry* Find(std::string_view className) const noexcept;

    private:
        TypeRegistry() = default;
        std::vector<Entry> m_entries;
    };

    [[nodiscard]] std::unique_ptr<SceneActor> CreateActorOfClass(std::string_view className);

    [[nodiscard]] std::unique_ptr<SceneActor> CreateActorOfClass(std::string_view className, const ActorInitInfo& info);

    [[nodiscard]] std::unique_ptr<SceneActor> CreateActorWithCodeValues(std::string_view className,
                                                                        std::string_view actorFile = {});

    [[nodiscard]] const std::vector<const TypeRegistry::Entry*>& PlaceableEntries();

    //! NS_CLASS / NS_PLACEABLE の実体
    template <class T> void RegisterClass(const char* className, const char* label = nullptr)
    {
        static_assert(std::is_base_of_v<SceneActor, T>, "NS_CLASS は SceneActor の派生に書く");
        TypeRegistry::Get().Register(
            className, +[]() -> std::unique_ptr<SceneActor> { return std::make_unique<T>(); }, label);
    }
}

//! SceneActor の型をクラス名で自己登録する
#define NS_CLASS(Type)                                                                                                 \
    namespace                                                                                                          \
    {                                                                                                                  \
        const bool k_classRegistered_##Type = [] {                                                                     \
            ::NS::RegisterClass<Type>(#Type);                                                                          \
            return true;                                                                                               \
        }();                                                                                                           \
    }

//! エディタで置ける SceneActor をクラス名と表示名で自己登録する
#define NS_PLACEABLE(Type, Label)                                                                                      \
    namespace                                                                                                          \
    {                                                                                                                  \
        const bool k_classRegistered_##Type = [] {                                                                     \
            ::NS::RegisterClass<Type>(#Type, Label);                                                                   \
            return true;                                                                                               \
        }();                                                                                                           \
    }
