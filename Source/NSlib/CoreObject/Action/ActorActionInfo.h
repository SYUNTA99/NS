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
        NS_SHARED("クリップ", clip);
        AnimClip* clip = nullptr;
        NS_SHARED("切り替えの秒", blendSeconds);
        float blendSeconds = 0.0f;
        NS_SHARED("繰り返す", looping);
        bool looping = true;
        NS_SHARED("再生速度の倍率", speed);
        Curve speed;

        static void WriteExtraFields(const ActionAnimInfo& info, nlohmann::json& fields);

    };

    struct ActionSoundInfo
    {
        std::string_view typeName = "Sound";
        std::string_view label = "効果音";

        NS_REFLECT_VALUE(ActionSoundInfo)
        NS_SHARED("音", sound);
        Sound* sound = nullptr;
        NS_SHARED("音量", volume);
        float volume = 1.0f;
        NS_SHARED("位置から鳴らす", positional);
        bool positional = false;
        NS_SHARED("音量の倍率", volumeCurve);
        Curve volumeCurve;
        NS_SHARED("音程のずれ（オクターブ）", pitch);
        float pitch = 0.0f; // オクターブ単位

        static void WriteExtraFields(const ActionSoundInfo& info, nlohmann::json& fields);

    };

    //! 所有者の EffectObj で、所有者の位置にエフェクトを出す
    struct ActionEffectInfo
    {
        std::string_view typeName = "Effect";
        std::string_view label = "エフェクト";

        NS_REFLECT_VALUE(ActionEffectInfo)
        NS_SHARED("エフェクト", effect);
        Effect* effect = nullptr;
        NS_SHARED("位置のずれ", offset);
        Vector3 offset{};
        NS_SHARED("大きさの倍率", scaleCurve);
        Curve scaleCurve;
        NS_SHARED("動的入力を使う", writeDynamicInput);
        bool writeDynamicInput = false;
        NS_SHARED("動的入力", dynamicInput);
        float dynamicInput = 0.0f;
        NS_SHARED("発生元に追従", follow);
        bool follow = false;
        NS_SHARED("終了時に親を止める", stopRootAtEnd);
        bool stopRootAtEnd = false;

        static void WriteExtraFields(const ActionEffectInfo& info, nlohmann::json& fields);

    };

    struct ActionPadInfo
    {
        std::string_view typeName = "Pad";
        std::string_view label = "パッドの振動";

        NS_REFLECT_VALUE(ActionPadInfo)
        NS_SHARED("前の振動に重ねる", layered);
        bool layered = true;
        NS_SHARED("左の速さ", left);
        Curve left{};
        NS_SHARED("右の速さ", right);
        Curve right{};

    };

    struct ActionCameraInfo
    {
        std::string_view typeName = "Camera";
        std::string_view label = "カメラ";

        NS_REFLECT_VALUE(ActionCameraInfo)
        NS_SHARED("トラウマ", trauma);
        float trauma = 0.5f;
        NS_SHARED("横の首振り", yawDegrees);
        float yawDegrees = 0.0f;
        NS_SHARED("縦の首振り", pitchDegrees);
        float pitchDegrees = 0.0f;
        NS_SHARED("傾き", rollDegrees);
        float rollDegrees = 0.0f;
        NS_SHARED("細かさ", frequency);
        float frequency = 10.0f;
        NS_SHARED("減る速さ", decayPerSecond);
        float decayPerSecond = 1.0f;
        NS_SHARED("指数", exponent);
        float exponent = 2.0f;
        NS_SHARED("一撃の大きさ", kickDegrees);
        float kickDegrees = 0.0f;
        NS_SHARED("一撃の山のフレーム", kickPeakFrames);
        int kickPeakFrames = 1;
        NS_SHARED("視野角のずれ（度）", fovOffset);
        Curve fovOffset;
        NS_SHARED("位置のずれ（右）", positionRight);
        Curve positionRight;
        NS_SHARED("位置のずれ（上）", positionUp);
        Curve positionUp;
        NS_SHARED("位置のずれ（前）", positionForward);
        Curve positionForward;
        NS_SHARED("角度のずれ（ヨー・度）", rotationYaw);
        Curve rotationYaw;
        NS_SHARED("角度のずれ（ピッチ・度）", rotationPitch);
        Curve rotationPitch;
        NS_SHARED("角度のずれ（ロール・度）", rotationRoll);
        Curve rotationRoll;
        NS_SHARED("揺れ幅（度）", shakeAmplitude);
        Curve shakeAmplitude;

        [[nodiscard]] bool HasCurves() const noexcept;

        static void WriteExtraFields(const ActionCameraInfo& info, nlohmann::json& fields);

    };

    struct ActionScreenShaderInfo
    {
        std::string_view typeName = "ScreenShader";
        std::string_view label = "画面シェーダー";
        NS_REFLECT_VALUE(ActionScreenShaderInfo)
        NS_SHARED("ピクセルシェーダー", shaderPath);
        std::string shaderPath;
        NS_SHARED("発生元のモデルをマスクに使う", maskSource);
        bool maskSource = false;
        NS_SHARED("UI の直前に描く", beforeUI);
        bool beforeUI = false;
        NS_SHARED("深度を読む", depth);
        bool depth = false;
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
