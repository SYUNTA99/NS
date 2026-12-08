#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/Reflection/AssetField.h"
#include "NSlib/CoreObject/Reflection/Curve.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"

#pragma warning(push, 0)
#include "ThirdParty/nlohmann/json.hpp"
#pragma warning(pop)

#include <array>
#include <concepts>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace NS
{
    class SceneActor;

    struct ActionPlayParams
    {
        std::optional<Vector3> origin;
        std::optional<Vector3> direction;
        std::optional<Vector3> normal;
        float scale = 1.0f;
        float bodyLength = 0.0f;
        uint32 seed = 0;
    };

    struct ActionItemStart
    {
        SceneActor* actor = nullptr;
        ActionPlayParams params;
        int length = 0;
    };

    class ActionItemRun
    {
    public:
        virtual ~ActionItemRun() = default;
        virtual void Sample(int elapsedFrame) = 0;
        virtual void SampleAfterBody() {}
        [[nodiscard]] virtual const void* Channel() const noexcept { return nullptr; }
        virtual void Scale(float) {}
        virtual void Stop() noexcept = 0;
        virtual void Finish() noexcept { Stop(); }
    };


    struct ActionAnimInfo
    {
        std::string_view typeName = "Anim";
        std::string_view label = "アニメーション";

        NS_REFLECT_VALUE(ActionAnimInfo)
        NS_FIELD(AnimClip*, clip, "クリップ") = nullptr;
        NS_FIELD(float, blendSeconds, "切り替えの秒") = 0.0f;
        NS_FIELD(bool, looping, "繰り返す") = true;
        NS_FIELD(Curve, speed, "再生速度の倍率");

        static void WriteExtraFields(const ActionAnimInfo& info, nlohmann::json& fields);

    };

    struct ActionSoundInfo
    {
        std::string_view typeName = "Sound";
        std::string_view label = "効果音";

        NS_REFLECT_VALUE(ActionSoundInfo)
        NS_FIELD(Sound*, sound, "音") = nullptr;
        NS_FIELD(float, volume, "音量") = 1.0f;
        NS_FIELD(bool, positional, "位置から鳴らす") = false;
        NS_FIELD(Curve, volumeCurve, "音量の倍率");
        NS_FIELD(float, pitch, "音程のずれ（オクターブ）") = 0.0f; // オクターブ単位

        static void WriteExtraFields(const ActionSoundInfo& info, nlohmann::json& fields);

    };

    //! 所有者の EffectObj で、所有者の位置にエフェクトを出す
    struct ActionEffectInfo
    {
        std::string_view typeName = "Effect";
        std::string_view label = "エフェクト";

        NS_REFLECT_VALUE(ActionEffectInfo)
        NS_FIELD(Effect*, effect, "エフェクト") = nullptr;
        NS_FIELD(Vector3, offset, "位置のずれ"){};
        NS_FIELD(Curve, scaleCurve, "大きさの倍率");
        float dynamicInput = 0.0f;
        NS_FIELD(bool, writeDynamicInput, "動的入力を使う") = false;
        NS_BIND_FIELD(dynamicInput, "動的入力");
        NS_FIELD(bool, follow, "発生元に追従") = false;
        NS_FIELD(bool, stopRootAtEnd, "終了時に親を止める") = false;

        static void WriteExtraFields(const ActionEffectInfo& info, nlohmann::json& fields);

    };

    struct ActionPadInfo
    {
        std::string_view typeName = "Pad";
        std::string_view label = "パッドの振動";

        NS_REFLECT_VALUE(ActionPadInfo)
        NS_FIELD(bool, layered, "前の振動に重ねる") = true;
        NS_FIELD(Curve, left, "左の速さ"){};
        NS_FIELD(Curve, right, "右の速さ"){};

    };

    struct ActionCameraInfo
    {
        std::string_view typeName = "Camera";
        std::string_view label = "カメラ";

        NS_REFLECT_VALUE(ActionCameraInfo)
        NS_FIELD(float, trauma, "トラウマ") = 0.5f;
        NS_FIELD(float, yawDegrees, "横の首振り") = 0.0f;
        NS_FIELD(float, pitchDegrees, "縦の首振り") = 0.0f;
        NS_FIELD(float, rollDegrees, "傾き") = 0.0f;
        NS_FIELD(float, frequency, "細かさ") = 10.0f;
        NS_FIELD(float, decayPerSecond, "減る速さ") = 1.0f;
        NS_FIELD(float, exponent, "指数") = 2.0f;
        NS_FIELD(float, kickDegrees, "一撃の大きさ") = 0.0f;
        NS_FIELD(int, kickPeakFrames, "一撃の山のフレーム") = 1;
        NS_FIELD(Curve, fovOffset, "視野角のずれ（度）");
        NS_FIELD(Curve, positionRight, "位置のずれ（右）");
        NS_FIELD(Curve, positionUp, "位置のずれ（上）");
        NS_FIELD(Curve, positionForward, "位置のずれ（前）");
        NS_FIELD(Curve, rotationYaw, "角度のずれ（ヨー・度）");
        NS_FIELD(Curve, rotationPitch, "角度のずれ（ピッチ・度）");
        NS_FIELD(Curve, rotationRoll, "角度のずれ（ロール・度）");
        NS_FIELD(Curve, shakeAmplitude, "揺れ幅（度）");

        [[nodiscard]] bool HasCurves() const noexcept;

        static void WriteExtraFields(const ActionCameraInfo& info, nlohmann::json& fields);

    };

    struct ActionScreenShaderInfo
    {
        std::string_view typeName = "ScreenShader";
        std::string_view label = "画面シェーダー";
        NS_REFLECT_VALUE(ActionScreenShaderInfo)
        NS_FIELD(std::string, shaderPath, "ピクセルシェーダー");
        NS_FIELD(bool, maskSource, "発生元のモデルをマスクに使う") = false;
        NS_FIELD(bool, beforeUI, "UI の直前に描く") = false;
        NS_FIELD(bool, depth, "深度を読む") = false;
        MaterialParamValues params;
        std::map<std::string, std::array<Curve, 4>> curves;

        [[nodiscard]] Shader* LoadShader() const;
        [[nodiscard]] std::unique_ptr<ActionItemRun> Start(const ActionItemStart& start) const;
        static bool ReadExtraFields(ActionScreenShaderInfo& info, nlohmann::json& fields, std::string& error);
        static void WriteExtraFields(const ActionScreenShaderInfo& info, nlohmann::json& fields);

    };

    template <class Info>
    concept ActionItemDefinition = std::copy_constructible<Info> && std::default_initializable<Info> &&
                                    requires(const Info& info) {
                                        { info.typeName } -> std::convertible_to<std::string_view>;
                                        { info.label } -> std::convertible_to<std::string_view>;
                                    };

    //! 項目の設定を値として持ち、コピーでは編集対象の設定も複製する
    class ActionItem
    {
    public:
        ActionItem() : ActionItem(ActionAnimInfo{}) {}
        template <class Info>
            requires(!std::same_as<Info, ActionItem> && ActionItemDefinition<Info>)
        ActionItem(Info info) : m_value(std::make_unique<Holder<Info>>(std::move(info))) {}

        ActionItem(const ActionItem& other) : m_value(other.m_value ? other.m_value->Copy() : nullptr) {}
        ActionItem& operator=(const ActionItem& other)
        {
            if (this != &other)
            {
                m_value = other.m_value ? other.m_value->Copy() : nullptr;
            }
            return *this;
        }
        ActionItem(ActionItem&&) noexcept = default;
        ActionItem& operator=(ActionItem&&) noexcept = default;

        [[nodiscard]] std::string_view TypeName() const noexcept { return m_value ? m_value->TypeName() : std::string_view{}; }
        [[nodiscard]] std::string_view Label() const noexcept { return m_value ? m_value->Label() : std::string_view{}; }
        [[nodiscard]] const ReflectionInfo* Reflection() const noexcept { return m_value ? m_value->Reflection() : nullptr; }
        [[nodiscard]] void* Fields() noexcept { return m_value ? m_value->Fields() : nullptr; }
        [[nodiscard]] const void* Fields() const noexcept { return m_value ? m_value->Fields() : nullptr; }

        template <ActionItemDefinition Info> [[nodiscard]] const Info* As() const noexcept
        {
            return m_value && m_value->TypeTag() == &s_tag<Info> ? &static_cast<const Holder<Info>*>(m_value.get())->info
                                                                : nullptr;
        }

        template <ActionItemDefinition Info> [[nodiscard]] Info* As() noexcept
        {
            return const_cast<Info*>(std::as_const(*this).As<Info>());
        }

        [[nodiscard]] std::unique_ptr<ActionItemRun> Start(const ActionItemStart& start) const
        {
            return m_value ? m_value->Start(start) : nullptr;
        }

        bool ReadExtraFields(nlohmann::json& fields, std::string& error)
        {
            return !m_value || m_value->ReadExtraFields(fields, error);
        }
        void WriteExtraFields(nlohmann::json& fields) const
        {
            if (m_value)
            {
                m_value->WriteExtraFields(fields);
            }
        }

    private:
        template <class Info> static inline char s_tag = 0;

        struct Value
        {
            virtual ~Value() = default;
            [[nodiscard]] virtual std::unique_ptr<Value> Copy() const = 0;
            [[nodiscard]] virtual const void* TypeTag() const noexcept = 0;
            [[nodiscard]] virtual std::string_view TypeName() const noexcept = 0;
            [[nodiscard]] virtual std::string_view Label() const noexcept = 0;
            [[nodiscard]] virtual const ReflectionInfo* Reflection() const noexcept = 0;
            [[nodiscard]] virtual void* Fields() noexcept = 0;
            [[nodiscard]] virtual std::unique_ptr<ActionItemRun> Start(const ActionItemStart& start) const = 0;
            virtual bool ReadExtraFields(nlohmann::json& fields, std::string& error) = 0;
            virtual void WriteExtraFields(nlohmann::json& fields) const = 0;
        };

        template <class Info> struct Holder final : Value
        {
            explicit Holder(Info value) : info(std::move(value)) {}
            [[nodiscard]] std::unique_ptr<Value> Copy() const override { return std::make_unique<Holder>(info); }
            [[nodiscard]] const void* TypeTag() const noexcept override { return &s_tag<Info>; }
            [[nodiscard]] std::string_view TypeName() const noexcept override { return info.typeName; }
            [[nodiscard]] std::string_view Label() const noexcept override { return info.label; }
            [[nodiscard]] const ReflectionInfo* Reflection() const noexcept override
            {
                if constexpr (requires { Info::StaticReflection(); })
                {
                    return Info::StaticReflection();
                }
                else
                {
                    return nullptr;
                }
            }
            [[nodiscard]] void* Fields() noexcept override { return &info; }
            [[nodiscard]] std::unique_ptr<ActionItemRun> Start(const ActionItemStart& start) const override
            {
                if constexpr (requires { { info.Start(start) } -> std::convertible_to<std::unique_ptr<ActionItemRun>>; })
                {
                    return info.Start(start);
                }
                else
                {
                    if constexpr (requires { info.Start(start); })
                    {
                        info.Start(start);
                    }
                    return nullptr;
                }
            }
            bool ReadExtraFields(nlohmann::json& fields, std::string& error) override
            {
                if constexpr (requires { Info::ReadExtraFields(info, fields, error); })
                {
                    return Info::ReadExtraFields(info, fields, error);
                }
                else
                {
                    return true;
                }
            }
            void WriteExtraFields(nlohmann::json& fields) const override
            {
                if constexpr (requires { Info::WriteExtraFields(info, fields); })
                {
                    Info::WriteExtraFields(info, fields);
                }
            }

            Info info;
        };

        std::unique_ptr<Value> m_value;
    };

    using ActionEventInfo = ActionItem;

    struct ActionItemKind
    {
        std::string_view typeName;
        ActionItem (*make)();
    };

    class ActionItemRegistry
    {
    public:
        [[nodiscard]] static ActionItemRegistry& Get() noexcept;
        void Register(ActionItemKind kind);
        [[nodiscard]] const ActionItemKind* Find(std::string_view name) const noexcept;
        [[nodiscard]] const std::vector<ActionItemKind>& Kinds() const noexcept { return m_kinds; }

    private:
        ActionItemRegistry();
        std::vector<ActionItemKind> m_kinds;
    };

    template <ActionItemDefinition Info> void RegisterActionItem()
    {
        ActionItemRegistry::Get().Register({Info{}.typeName, []() -> ActionItem { return Info{}; }});
    }

    [[nodiscard]] inline std::string_view ItemTypeName(const ActionItem& item) noexcept { return item.TypeName(); }
    [[nodiscard]] inline std::string_view ItemLabel(const ActionItem& item) noexcept { return item.Label(); }
    [[nodiscard]] inline const ReflectionInfo* ItemReflection(const ActionItem& item) noexcept { return item.Reflection(); }
    [[nodiscard]] inline void* ItemFields(ActionItem& item) noexcept { return item.Fields(); }
    [[nodiscard]] inline const void* ItemFields(const ActionItem& item) noexcept { return item.Fields(); }
    [[nodiscard]] std::optional<ActionItem> MakeItemOf(std::string_view name, std::type_identity<ActionItem>);

    struct ActorActionEvent
    {
        ActionEventInfo item{};
        int start = 0;
        int length = 1;
    };

    enum class ActionKind { Action, Cue };

    struct ActorActionInfo
    {
        std::string name;
        int length = 0;
        int hitStopFrames = 0;
        std::vector<ActorActionEvent> events;
        ActionKind kind = ActionKind::Action;
    };

    [[nodiscard]] std::optional<ActorActionInfo> ParseActorActionInfo(const nlohmann::json& doc, std::string& error);

    [[nodiscard]] nlohmann::json ActorActionInfoToJson(const ActorActionInfo& action);

    [[nodiscard]] std::vector<ActorActionInfo> ReadActorActions(std::string_view actorFileName,
                                                                const nlohmann::json& actorFile);

    void WriteActorActions(nlohmann::json& actorFile, const std::vector<ActorActionInfo>& actions);

    [[nodiscard]] int ActionLength(const ActorActionInfo& action) noexcept;
}

#define NS_ACTION_ITEM(Type)                                                                                         \
    [[maybe_unused]] const bool k_actionItemRegistered_##Type = [] {                                                  \
        ::NS::RegisterActionItem<Type>();                                                                             \
        return true;                                                                                                  \
    }();
