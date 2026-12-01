#pragma once

#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Action/ActorActionInfo.h"
#include "NSlib/CoreObject/IStateMachine.h"
#include "NSlib/CoreObject/Object.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    class EntityActor;

    struct ActionClock
    {
        const IStateMachine* machine = nullptr;
        // 所有者の Animation の今のクリップと時刻とループの回数
        const Anim::AnimClip* clip = nullptr;
        float clipTime = 0.0f;
        uint32 clipLoops = 0;
    };

    struct StartedCueItem
    {
        std::string name;
        ActorActionEvent event;
        ActionPlayParams params;
    };

    //! 所有者の .actor の動作と演出を進め、そのフレームに始まる事象を記録するサブオブジェクト
    class ActorAction : public Object
    {
    public:
        void ReloadActions(std::string_view actorFileName);

        void SetActions(std::vector<ActorActionInfo> actions);

        bool Start(std::string_view name);

        void BindClip(const ActionClock& clock) noexcept;

        bool StartWithState(std::string_view name, const IStateMachine& machine);

        bool StartCue(std::string_view name, ActionPlayParams params);
        void StopCue(std::string_view name);
        void Stop(std::string_view name);
        void ScaleCue(std::string_view name, float scale);
        void StopChannel(const void* channel);
        void StopAll();
        void AdvanceCues();
        [[nodiscard]] std::vector<StartedCueItem> TakeStartedCueItems();
        void AddRun(std::string_view name, int length, std::unique_ptr<ActionItemRun> run, bool sampleAfterBody = false);
        void AdvanceRuns();
        void SampleAfterBody();

        [[nodiscard]] const std::vector<ActorActionInfo>& Actions() const noexcept { return m_actions; }

        [[nodiscard]] const ActorActionInfo* FindAction(std::string_view name) const noexcept;
        [[nodiscard]] const ActorActionInfo* FindCue(std::string_view name) const noexcept;
        [[nodiscard]] const ActorActionInfo* FindEntry(std::string_view name) const noexcept;

        void Stop();

        void Update(const ActionClock& clock, bool advanceFixedTime = true);

        [[nodiscard]] bool IsRunning() const noexcept { return m_current != k_NoAction; }
        [[nodiscard]] bool IsCuePlaying(std::string_view name) const noexcept;
        [[nodiscard]] std::string_view CurrentName() const noexcept;
        [[nodiscard]] const ActorActionInfo* CurrentAction() const noexcept;
        //! 最後に進めた動作のフレーム
        [[nodiscard]] int Frame() const noexcept { return m_frame; }
        [[nodiscard]] const std::vector<std::size_t>& StartedEvents() const noexcept { return m_started; }

        NS_REFLECT_NONE(ActorAction, Object)

    private:
        friend bool IsStateEnd(const EntityActor* actor) noexcept;

        static constexpr std::size_t k_NoAction = static_cast<std::size_t>(-1);

        [[nodiscard]] std::size_t IndexOf(std::string_view name) const noexcept;
        [[nodiscard]] bool Begin(std::string_view name);
        [[nodiscard]] std::optional<int> ClockFrame(const ActionClock& clock) const noexcept;
        void RunFrames(int from, int to);
        [[nodiscard]] int LastClipFrame() const noexcept;
        void StopEntry(std::size_t index);

        struct PlayingCue
        {
            std::size_t index = 0;
            int frame = 0;
            int lastFrame = 0;
            ActionPlayParams params;
        };
        void StartCueItems(const PlayingCue& playing);

        std::vector<ActorActionInfo> m_actions;
        std::vector<PlayingCue> m_cues;
        std::vector<StartedCueItem> m_pendingItems;
        struct RunningItem
        {
            std::string name;
            int frame = 0;
            int length = 0;
            std::unique_ptr<ActionItemRun> run;
        };
        std::vector<RunningItem> m_runs;
        std::size_t m_current = k_NoAction;
        StateId m_state = nullptr;
        // 結ばない動作を結んだクリップと、結んだ後に読んだループの回数
        const Anim::AnimClip* m_clip = nullptr;
        uint32 m_clipLoops = 0;
        bool m_clipBound = false;
        // IsStateEnd が読む、最後に状態に結んで始めた動作の状態に入った回数と length の保存値
        uint32 m_endEntry = 0;
        int m_endLength = 0;
        int m_frame = -1;                                // 最後に進めたフレーム
        std::vector<std::size_t> m_started;
    };

    [[nodiscard]] bool IsStateEnd(const EntityActor* actor) noexcept;
}
