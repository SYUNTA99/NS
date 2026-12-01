#pragma once

#include "NSlib/Audio/SoundSystem.h"
#include "NSlib/Core/NonCopyable.h"

namespace NS
{
    class Sound;

    class MusicDirector final : public NonCopyable
    {
    public:
        bool Start(Audio::SoundSystem* sounds, const Sound* music, float volume);

        void Stop(Audio::SoundSystem* sounds) noexcept;

        [[nodiscard]] bool IsStarted() const noexcept { return m_started; }

    private:
        Audio::SoundHandle m_handle{};
        bool m_started = false;
    };
}
