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

    //! 始めた項目を、指定された経過フレームで更新する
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

    // 動作の事象の項目の型。始まった項目は持ち主のアクターが読み、自分の部品へ頼む。動作の部品はほかの部品を知らない

    //! 持ち主の Animation でクリップを流す
    struct ActionAnimInfo
    {
        std::string_view typeName = "Anim";
        std::string_view label = "アニメーション";

        AnimClip* clip = nullptr;  // 流すクリップ
        float blendSeconds = 0.0f; // 前のクリップから移る秒。0 以上
        bool looping = true;       // 終わりまで流したら頭へ戻る場合 true
        Curve speed;

        static void WriteExtraFields(const ActionAnimInfo& info, nlohmann::json& fields);

        NS_REFLECT_BEGIN(ActionAnimInfo, void)
        NS_FIELD(clip, "クリップ")
        NS_FIELD(blendSeconds, "切り替えの秒")
        NS_FIELD(looping, "繰り返す")
        NS_FIELD(speed, "再生速度の倍率")
        NS_REFLECT_END_VALUE()
    };

    //! 持ち主のアクターで効果音を鳴らす
    struct ActionSoundInfo
    {
        std::string_view typeName = "Sound";
        std::string_view label = "効果音";

        Sound* sound = nullptr; // 鳴らす音
        float volume = 1.0f;        // 音量 0〜1
        bool positional = false;    // 位置から鳴らす場合 true
        Curve volumeCurve;
        float pitch = 0.0f; // オクターブ単位

        static void WriteExtraFields(const ActionSoundInfo& info, nlohmann::json& fields);

        NS_REFLECT_BEGIN(ActionSoundInfo, void)
        NS_FIELD(sound, "音")
        NS_FIELD(volume, "音量")
        NS_FIELD(positional, "位置から鳴らす")
        NS_FIELD(volumeCurve, "音量の倍率")
        NS_FIELD(pitch, "音程のずれ（オクターブ）")
        NS_REFLECT_END_VALUE()
    };

    //! 持ち主の EffectObj で、持ち主の位置にエフェクトを出す
    struct ActionEffectInfo
    {
        std::string_view typeName = "Effect";
        std::string_view label = "エフェクト";

        Effect* effect = nullptr; // 出すエフェクト
        Vector3 offset{};
        Curve scaleCurve;
        float dynamicInput = 0.0f;
        bool writeDynamicInput = false;
        bool follow = false;
        bool stopRootAtEnd = false;

        static void WriteExtraFields(const ActionEffectInfo& info, nlohmann::json& fields);

        NS_REFLECT_BEGIN(ActionEffectInfo, void)
        NS_FIELD(effect, "エフェクト")
        NS_FIELD(offset, "位置のずれ")
        NS_FIELD(scaleCurve, "大きさの倍率")
        NS_FIELD(writeDynamicInput, "動的入力を使う")
        NS_FIELD(dynamicInput, "動的入力")
        NS_FIELD(follow, "発生元に追従")
        NS_FIELD(stopRootAtEnd, "終了時に親を止める")
        NS_REFLECT_END_VALUE()
    };

    //! パッドの振動。左右のモーターの速さの曲線で、長さの間だけ書く
    struct ActionPadInfo
    {
        std::string_view typeName = "Pad";
        std::string_view label = "パッドの振動";

        bool layered = true;  // 走っている振動を始め直さずに重ねる場合 true
        Curve left{};         // 左のモーターの速さ 0〜1
        Curve right{};        // 右のモーターの速さ 0〜1

        NS_REFLECT_BEGIN(ActionPadInfo, void)
        NS_FIELD(layered, "前の振動に重ねる")
        NS_FIELD(left, "左の速さ")
        NS_FIELD(right, "右の速さ")
        NS_REFLECT_END_VALUE()
    };

    //! カメラ座標でのずれと、角度の揺れ
    struct ActionCameraInfo
    {
        std::string_view typeName = "Camera";
        std::string_view label = "カメラ";

        float trauma = 0.5f; // 足すトラウマ 0〜1
        float yawDegrees = 0.0f;
        float pitchDegrees = 0.0f;
        float rollDegrees = 0.0f;
        float frequency = 10.0f;
        float decayPerSecond = 1.0f;
        float exponent = 2.0f;
        float kickDegrees = 0.0f;
        int kickPeakFrames = 1;
        Curve fovOffset;
        Curve positionRight;
        Curve positionUp;
        Curve positionForward;
        Curve rotationYaw;
        Curve rotationPitch;
        Curve rotationRoll;
        Curve shakeAmplitude;

        [[nodiscard]] bool HasCurves() const noexcept;

        static void WriteExtraFields(const ActionCameraInfo& info, nlohmann::json& fields);

        NS_REFLECT_BEGIN(ActionCameraInfo, void)
        NS_FIELD(trauma, "トラウマ")
        NS_FIELD(yawDegrees, "横の首振り")
        NS_FIELD(pitchDegrees, "縦の首振り")
        NS_FIELD(rollDegrees, "傾き")
        NS_FIELD(frequency, "細かさ")
        NS_FIELD(decayPerSecond, "減る速さ")
        NS_FIELD(exponent, "指数")
        NS_FIELD(kickDegrees, "一撃の大きさ")
        NS_FIELD(kickPeakFrames, "一撃の山のフレーム")
        NS_FIELD(fovOffset, "視野角のずれ（度）")
        NS_FIELD(positionRight, "位置のずれ（右）")
        NS_FIELD(positionUp, "位置のずれ（上）")
        NS_FIELD(positionForward, "位置のずれ（前）")
        NS_FIELD(rotationYaw, "角度のずれ（ヨー・度）")
        NS_FIELD(rotationPitch, "角度のずれ（ピッチ・度）")
        NS_FIELD(rotationRoll, "角度のずれ（ロール・度）")
        NS_FIELD(shakeAmplitude, "揺れ幅（度）")
        NS_REFLECT_END_VALUE()
    };

    struct ActionScreenShaderInfo
    {
        std::string_view typeName = "ScreenShader";
        std::string_view label = "画面シェーダー";
        std::string shaderPath;
        bool maskSource = false;
        bool beforeUI = false;
        bool depth = false;
        MaterialParamValues params;
        std::map<std::string, std::array<Curve, 4>> curves;

        [[nodiscard]] Shader* LoadShader() const;
        [[nodiscard]] std::unique_ptr<ActionItemRun> Start(const ActionItemStart& start) const;
        static bool ReadExtraFields(ActionScreenShaderInfo& info, nlohmann::json& fields, std::string& error);
        static void WriteExtraFields(const ActionScreenShaderInfo& info, nlohmann::json& fields);

        NS_REFLECT_BEGIN(ActionScreenShaderInfo, void)
        NS_FIELD(shaderPath, "ピクセルシェーダー")
        NS_FIELD(maskSource, "発生元のモデルをマスクに使う")
        NS_FIELD(beforeUI, "UI の直前に描く")
        NS_FIELD(depth, "深度を読む")
        NS_REFLECT_END_VALUE()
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

    //! 動作の事象 1 つ。状態に入ったフレームを 0 にしたフレーム数で始まりと長さを持つ
    struct ActorActionEvent
    {
        ActionEventInfo item{};
        int start = 0;  // 始まりのフレーム。0 以上
        int length = 1; // 長さ (フレーム数)。0 以上
    };

    //! 動作の中でセンサーを入り切りする事象
    //! 始まりのフレームに valid の側へ切り替え、始まり + 長さのフレームに逆へ戻す。
    //! 長さの途中で動作が止まった時も戻す
    struct ActionSensorEvent
    {
        std::string sensor; // 切り替えるセンサーの名前 (HitSensor::Name)。空でない
        bool valid = true;  // 長さの間、調べる対象にする場合 true。偽なら長さの間外す
        int start = 0;      // 始まりのフレーム。0 以上
        int length = 1;     // 長さ (フレーム数)。0 以上
    };

    enum class ActionKind { Action, Cue };

    //! 動作または演出。同じフレームに始まる事象は並びの順に起きる
    struct ActorActionInfo
    {
        std::string name;
        //! 動作の長さ。結んだ状態の中で進める Step の回数で、この回数だけ OnStep が進んだ次の OnStep で
        //! IsStateEnd が真になる。0 は長さを決めていない。
        //! 事象の終わり (ActionLength) と別に持つので、見た目の事象を直しても状態の長さは変わらない
        int length = 0;
        int hitStopFrames = 0;
        std::vector<ActorActionEvent> events;
        std::vector<ActionSensorEvent> sensors;
        ActionKind kind = ActionKind::Action;
    };

    //! 動作か演出を JSON の形 {"name", "kind", "length", "events": [{"type", "start", "length", "fields"}],
    //! "sensors": [{"sensor", "valid", "start", "length"}]} から読む
    //! kind は "action" または "cue"。省略時は "action"。知らない欄は WARN を出して飛ばす
    //! @return 名前が空・動作の長さが負か整数でない・始まりか長さが負・知らない種類・
    //! 入り切りの sensor が空でない文字列でない・入り切りの valid が真偽でない場合は
    //! std::nullopt で、error に理由を書く
    [[nodiscard]] std::optional<ActorActionInfo> ParseActorActionInfo(const nlohmann::json& doc, std::string& error);

    [[nodiscard]] nlohmann::json ActorActionInfoToJson(const ActorActionInfo& action);

    //! .actor の文書の動作の並びを読む
    //! 壊れた動作と、前の動作と名前の重なる動作は、理由を ERROR に出して読まない
    //! @param[in] actorFileName ERROR に出す .actor の名前
    [[nodiscard]] std::vector<ActorActionInfo> ReadActorActions(std::string_view actorFileName,
                                                                const nlohmann::json& actorFile);

    //! .actor の文書へ動作の並びを書く。書く物が無ければ鍵ごと消す
    //! 今の並びのうち ReadActorActions が読まない動作は、字面のまま同じ位置に残す。読む動作の位置へ
    //! actions を並びの順に書き、余った actions は末尾へ足し、足りない位置は消す。今の並びが配列でなければ
    //! actions だけを書く
    void WriteActorActions(nlohmann::json& actorFile, const std::vector<ActorActionInfo>& actions);

    //! 事象の並びの長さ (フレーム数)。一番遅く終わる事象と入り切りの、始まり + 長さ。どちらも無ければ 0。
    //! int を越える長さは int の最大。状態の長さは ActorActionInfo::length が持ち、これはエディタが並びを見せる長さ
    [[nodiscard]] int ActionLength(const ActorActionInfo& action) noexcept;
} // namespace NS

#define NS_ACTION_ITEM(Type)                                                                                         \
    [[maybe_unused]] const bool k_actionItemRegistered_##Type = [] {                                                  \
        ::NS::RegisterActionItem<Type>();                                                                             \
        return true;                                                                                                  \
    }();
