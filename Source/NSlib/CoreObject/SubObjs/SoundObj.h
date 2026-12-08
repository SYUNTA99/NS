#pragma once

#include "NSlib/Audio/SoundSystem.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Asset/Sound.h"
#include "NSlib/CoreObject/Object.h"

#include <cstddef>
#include <vector>

namespace NS
{
    class Scene;

    struct PlayingSound
    {
        uint32 id = 0;
        Audio::SoundHandle handle{};
        bool loop = false;
    };

    class SoundObj : public Object
    {
    public:
        explicit SoundObj(Scene* scene) noexcept;

        [[nodiscard]] uint32 Play(const Sound* sound, float volume, bool loop);

        [[nodiscard]] uint32 PlayAt(const Sound* sound, const Vector3& position, float volume, bool loop);

        void Stop(uint32 id) noexcept;

        void StopLoopAll() noexcept;

        void SetVolume(uint32 id, float volume);
        void SetPitch(uint32 id, float octaves);

        void Update() noexcept;

        [[nodiscard]] const std::vector<PlayingSound>& Records() const noexcept { return m_records; }

        NS_REFLECT_CLASS(SoundObj, Object)

    private:
        [[nodiscard]] uint32 Start(const Sound* sound, const Vector3* position, float volume, bool loop);

        [[nodiscard]] std::size_t IndexOf(uint32 id) const noexcept;

        Scene* m_scene = nullptr;
        std::vector<PlayingSound> m_records;
        uint32 m_nextId = 1;
    };
}
