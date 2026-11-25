#include "NSlib/CoreObject/Action/ActorAction.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/EntityActor.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>

namespace NS
{
    namespace
    {
        // クリップの時刻をフレームの数へ直す時に、float の足し算の誤差で 1 フレーム前へ切り捨てないための余白
        // (フレームの割合)
        constexpr float k_FrameRoundingSlack = 1.0e-3f;
    } // namespace

    void ActorAction::ReloadActions(std::string_view actorFileName)
    {
        std::vector<ActorActionInfo> actions;
        const nlohmann::json* actorFile = ActorFileLibrary::Get().Values(actorFileName);
        if (actorFile != nullptr)
        {
            actions = ReadActorActions(actorFileName, *actorFile);
        }
        SetActions(std::move(actions));
    }

    void ActorAction::SetActions(std::vector<ActorActionInfo> actions)
    {
        StopAll();
        m_actions = std::move(actions);
    }

    bool ActorAction::StartCue(std::string_view name, ActionPlayParams params)
    {
        const std::size_t index = IndexOf(name);
        if (index == k_NoAction || m_actions[index].kind != ActionKind::Cue)
        {
            return false;
        }
        StopEntry(index);
        m_cues.push_back({.index = index, .lastFrame = ActionLength(m_actions[index]), .params = std::move(params)});
        StartSensorSwitches(SensorClock::Cue, index, 0);
        StartCueItems(m_cues.back());
        return true;
    }

    void ActorAction::StopCue(std::string_view name)
    {
        const std::size_t index = IndexOf(name);
        if (index != k_NoAction && m_actions[index].kind == ActionKind::Cue)
        {
            StopEntry(index);
        }
    }

    void ActorAction::Stop(std::string_view name)
    {
        const std::size_t index = IndexOf(name);
        if (index != k_NoAction && m_actions[index].kind == ActionKind::Action)
        {
            StopEntry(index);
        }
    }

    void ActorAction::StopEntry(std::size_t index)
    {
        const std::string_view name = m_actions[index].name;
        if (m_current == index)
        {
            Stop();
        }
        if (m_actions[index].kind == ActionKind::Cue)
        {
            EndSensorSwitches(SensorClock::Cue, index);
            std::erase_if(m_cues, [index](const PlayingCue& playing) { return playing.index == index; });
            std::erase_if(m_pendingItems, [name](const StartedCueItem& item) { return item.name == name; });
        }
        EndSensorSwitches(SensorClock::Preview, index);
        std::erase_if(m_runs, [&](RunningItem& item) {
            if (item.name != name)
            {
                return false;
            }
            item.run->Stop();
            return true;
        });
    }

    void ActorAction::StopAll()
    {
        Stop();
        EndSensorSwitches(std::nullopt);
        m_cues.clear();
        m_pendingItems.clear();
        for (RunningItem& item : m_runs)
        {
            item.run->Stop();
        }
        m_runs.clear();
    }

    void ActorAction::ScaleCue(std::string_view name, float scale)
    {
        if (!std::isfinite(scale) || scale < 0.0f || scale == 1.0f || FindCue(name) == nullptr)
        {
            return;
        }
        for (RunningItem& item : m_runs)
        {
            if (item.name == name)
            {
                item.run->Scale(scale);
            }
        }
    }

    bool ActorAction::IsCuePlaying(std::string_view name) const noexcept
    {
        const std::size_t index = IndexOf(name);
        if (index == k_NoAction || m_actions[index].kind != ActionKind::Cue)
        {
            return false;
        }
        return std::ranges::any_of(m_cues, [index](const PlayingCue& playing) {
            return playing.index == index;
        }) || std::ranges::any_of(m_runs, [&](const RunningItem& item) { return item.name == name; });
    }

    void ActorAction::StopChannel(const void* channel)
    {
        std::erase_if(m_runs, [channel](RunningItem& item) {
            if (item.run->Channel() != channel)
            {
                return false;
            }
            item.run->Stop();
            return true;
        });
    }

    void ActorAction::StartCueItems(const PlayingCue& playing)
    {
        const ActorActionInfo& action = m_actions[playing.index];
        for (const ActorActionEvent& event : action.events)
        {
            if (event.start == playing.frame)
            {
                m_pendingItems.push_back({.name = action.name, .event = event, .params = playing.params});
            }
        }
    }

    void ActorAction::AdvanceCues()
    {
        std::erase_if(m_cues, [this](const PlayingCue& playing) {
            if (playing.frame < playing.lastFrame)
            {
                return false;
            }
            EndSensorSwitches(SensorClock::Cue, playing.index);
            return true;
        });
        for (PlayingCue& playing : m_cues)
        {
            ++playing.frame;
            EndSensorSwitches(SensorClock::Cue, playing.index, playing.frame);
        }
        for (const PlayingCue& playing : m_cues)
        {
            StartSensorSwitches(SensorClock::Cue, playing.index, playing.frame);
            StartCueItems(playing);
        }
    }

    void ActorAction::AdvancePreviewSensors(std::string_view name, int frame)
    {
        const std::size_t index = IndexOf(name);
        if (index != k_NoAction)
        {
            EndSensorSwitches(SensorClock::Preview, index, frame);
            StartSensorSwitches(SensorClock::Preview, index, frame);
        }
    }

    std::vector<StartedCueItem> ActorAction::TakeStartedCueItems() { return std::exchange(m_pendingItems, {}); }

    void ActorAction::AddRun(std::string_view name, int length, std::unique_ptr<ActionItemRun> run, bool sampleAfterBody)
    {
        if (run == nullptr)
        {
            return;
        }
        if (const void* channel = run->Channel())
        {
            std::erase_if(m_runs, [channel](const RunningItem& active) { return active.run->Channel() == channel; });
        }
        run->Sample(0);
        if (sampleAfterBody)
        {
            run->SampleAfterBody();
        }
        m_runs.push_back({.name = std::string{name}, .length = std::max(length, 1), .run = std::move(run)});
    }

    void ActorAction::SampleAfterBody()
    {
        for (RunningItem& item : m_runs)
        {
            item.run->SampleAfterBody();
        }
    }

    void ActorAction::AdvanceRuns()
    {
        std::erase_if(m_runs, [](RunningItem& item) {
            ++item.frame;
            if (item.frame < item.length)
            {
                item.run->Sample(item.frame);
                return false;
            }
            item.run->Finish();
            return true;
        });
    }

    bool ActorAction::Begin(std::string_view name)
    {
        const std::size_t found = IndexOf(name);
        if (found == k_NoAction || m_actions[found].kind != ActionKind::Action)
        {
            return false;
        }
        Stop();
        m_current = found;
        m_frame = -1;
        return true;
    }

    bool ActorAction::Start(std::string_view name)
    {
        if (!Begin(name))
        {
            return false;
        }
        m_state = nullptr;
        return true;
    }

    void ActorAction::BindClip(const ActionClock& clock) noexcept
    {
        if (!IsRunning() || m_state != nullptr)
        {
            return;
        }
        m_clip = clock.clip != nullptr && clock.clip->duration > 0.0f ? clock.clip : nullptr;
        m_clipLoops = clock.clipLoops;
        m_clipBound = true;
        // 流れていたクリップがそのまま続く時は、今の時刻から数える。前のフレームの事象をまとめて起こさない
        const std::optional<int> now = ClockFrame(clock);
        if (now.has_value())
        {
            m_frame = std::max(m_frame, *now);
        }
    }

    bool ActorAction::StartWithState(std::string_view name, const IStateMachine& machine)
    {
        if (!Begin(name))
        {
            return false;
        }
        m_state = machine.CurrentId();
        m_endEntry = machine.EntryCount();
        m_endLength = m_actions[m_current].length;
        return true;
    }

    const ActorActionInfo* ActorAction::FindAction(std::string_view name) const noexcept
    {
        const ActorActionInfo* entry = FindEntry(name);
        return entry != nullptr && entry->kind == ActionKind::Action ? entry : nullptr;
    }

    const ActorActionInfo* ActorAction::FindCue(std::string_view name) const noexcept
    {
        const ActorActionInfo* entry = FindEntry(name);
        return entry != nullptr && entry->kind == ActionKind::Cue ? entry : nullptr;
    }

    const ActorActionInfo* ActorAction::FindEntry(std::string_view name) const noexcept
    {
        const std::size_t index = IndexOf(name);
        if (index == k_NoAction)
        {
            return nullptr;
        }
        return &m_actions[index];
    }

    std::size_t ActorAction::IndexOf(std::string_view name) const noexcept
    {
        for (std::size_t i = 0; i < m_actions.size(); ++i)
        {
            if (m_actions[i].name == name)
            {
                return i;
            }
        }
        return k_NoAction;
    }

    void ActorAction::Stop()
    {
        EndSensorSwitches(SensorClock::Bound);
        m_current = k_NoAction;
        m_state = nullptr;
        m_clip = nullptr;
        m_clipLoops = 0;
        m_clipBound = false;
        m_started.clear();
    }

    std::optional<int> ActorAction::ClockFrame(const ActionClock& clock) const noexcept
    {
        if (m_state != nullptr)
        {
            // 状態の歩 k の OnStep が走ったフレームに、フレーム k - 1 の事象を起こす
            return static_cast<int>(clock.machine->StepCount()) - 1;
        }
        // 結ぶ前はフレーム 0 だけ。結んだ後、クリップが無ければ Advance が固定フレームで進める
        if (!m_clipBound)
        {
            return 0;
        }
        if (m_clip == nullptr)
        {
            return std::nullopt;
        }
        // クリップの時刻を固定フレームの数に丸める。k 回足した秒は k
        // フレーム分をわずかに下回る事があるので、余白を足して切り捨てる
        return static_cast<int>(std::floor(clock.clipTime / OS::FrameTimer::FixedDelta() + k_FrameRoundingSlack));
    }

    void ActorAction::Advance(const ActionClock& clock, bool advanceFixedTime)
    {
        m_started.clear();
        if (!IsRunning())
        {
            return;
        }
        if (m_state != nullptr && (clock.machine == nullptr || clock.machine->CurrentId() != m_state))
        {
            Stop();
            return;
        }
        // 結んだクリップが別のクリップへ替わったら、状態に結んだ動作が状態を出た時と同じく止める
        const bool followsClip = m_state == nullptr && m_clipBound && m_clip != nullptr;
        if (followsClip && clock.clip != m_clip)
        {
            Stop();
            return;
        }
        const int fallbackFrame =
            advanceFixedTime && m_frame < std::numeric_limits<int>::max() ? m_frame + 1 : m_frame;
        const int clockFrame = ClockFrame(clock).value_or(fallbackFrame);
        // 同じクリップが頭から流れ直した (ループの回数が減った) 時は、フレーム 0 から起こし直す
        if (followsClip && clock.clipLoops < m_clipLoops)
        {
            m_clipLoops = clock.clipLoops;
            EndSensorSwitches(SensorClock::Bound);
            m_frame = -1;
        }
        if (followsClip && clock.clipLoops > m_clipLoops)
        {
            // 前の周で届かなかったクリップの終わりまでと、1 回の Advance の間に過ぎた周の全部を起こしてから、
            // センサーを戻してフレーム 0 から起こし直す
            const int last = LastClipFrame();
            RunFrames(m_frame + 1, last);
            for (uint32 lap = m_clipLoops + 1; lap < clock.clipLoops; ++lap)
            {
                EndSensorSwitches(SensorClock::Bound);
                RunFrames(0, last);
            }
            m_clipLoops = clock.clipLoops;
            EndSensorSwitches(SensorClock::Bound);
            m_frame = -1;
        }
        // 時計の進まなかったフレームは、前と同じかそれより前のフレームになるので回さない
        if (clockFrame <= m_frame)
        {
            return;
        }
        // 時計が 2 フレーム以上進んだ時 (アニメーションの再生が速い時) は、飛んだフレームの事象も起こす
        RunFrames(m_frame + 1, clockFrame);
        m_frame = clockFrame;
    }

    int ActorAction::LastClipFrame() const noexcept
    {
        // 時刻がクリップの長さより前に始まる最後のフレーム
        const float frames = m_clip->duration / OS::FrameTimer::FixedDelta();
        return static_cast<int>(std::ceil(frames - k_FrameRoundingSlack)) - 1;
    }

    void ActorAction::RunFrames(int from, int to)
    {
        const ActorActionInfo& action = m_actions[m_current];
        for (int64 frame = from; frame <= to; ++frame)
        {
            // 同じ歩に終わる物と始まる物があれば、始まる物を残す
            EndSensorSwitches(SensorClock::Bound, m_current, static_cast<int>(frame));
            StartSensorSwitches(SensorClock::Bound, m_current, static_cast<int>(frame));
            for (std::size_t i = 0; i < action.events.size(); ++i)
            {
                if (action.events[i].start == frame)
                {
                    m_started.push_back(i);
                }
            }
        }
    }

    std::string_view ActorAction::CurrentName() const noexcept
    {
        if (!IsRunning())
        {
            return {};
        }
        return m_actions[m_current].name;
    }

    const ActorActionInfo* ActorAction::CurrentAction() const noexcept
    {
        if (!IsRunning())
        {
            return nullptr;
        }
        return &m_actions[m_current];
    }

    std::vector<ActionSensorChange> ActorAction::TakeSensorChanges()
    {
        return std::exchange(m_sensorChanges, {});
    }

    void ActorAction::StartSensorSwitches(SensorClock clock, std::size_t action, int frame)
    {
        const auto& sensors = m_actions[action].sensors;
        for (std::size_t i = 0; i < sensors.size(); ++i)
        {
            const ActionSensorEvent& event = sensors[i];
            if (event.start == frame && event.length > 0)
            {
                m_switched.push_back({.clock = clock, .action = action, .event = i});
                m_sensorChanges.push_back({.sensor = event.sensor, .valid = event.valid});
            }
        }
    }

    void ActorAction::EndSensorSwitches(std::optional<SensorClock> clock, std::optional<std::size_t> action,
                                       std::optional<int> frame)
    {
        const auto eventOf = [this](const ActiveSensorSwitch& entry) -> const ActionSensorEvent& {
            return m_actions[entry.action].sensors[entry.event];
        };
        std::vector<std::string_view> ended;
        std::erase_if(m_switched, [&](const ActiveSensorSwitch& entry) {
            if ((clock && entry.clock != *clock) || (action && entry.action != *action))
            {
                return false;
            }
            const ActionSensorEvent& event = eventOf(entry);
            if (frame && static_cast<int64>(event.start) + event.length > *frame)
            {
                return false;
            }
            if (std::ranges::find(ended, event.sensor) == ended.end())
            {
                ended.push_back(event.sensor);
            }
            return true;
        });
        for (std::string_view sensor : ended)
        {
            const auto active = std::find_if(m_switched.rbegin(), m_switched.rend(), [&](const ActiveSensorSwitch& entry) {
                return eventOf(entry).sensor == sensor;
            });
            std::optional<bool> valid;
            if (active != m_switched.rend())
            {
                valid = eventOf(*active).valid;
            }
            m_sensorChanges.push_back({.sensor = std::string{sensor}, .valid = valid});
        }
    }

    bool IsStateEnd(const EntityActor* actor) noexcept
    {
        NS_ASSERT(Scene, actor != nullptr, "IsStateEnd: 持ち主が null");
        const ActorAction* action = actor->ActorActionClassObj();
        const IStateMachine* machine = actor->GetStateMachine();
        if (action == nullptr || machine == nullptr)
        {
            return false;
        }
        // 動作を始めた入りの間だけ、その動作の長さで答える。移る予約の間は、予約の先が動作を始めた状態と
        // 同じでも入った回数はまだ変わらないので、回数が予約の間に返す uint32 の最大で見分ける
        const uint32 steps = machine->StepCount();
        if (machine->EntryCount() != action->m_endEntry || steps == static_cast<uint32>(-1))
        {
            return false;
        }
        if (action->m_endLength <= 0)
        {
            return false;
        }
        return steps >= static_cast<uint32>(action->m_endLength);
    }
} // namespace NS
