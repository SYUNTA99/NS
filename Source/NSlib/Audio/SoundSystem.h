#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Types.h"

#include <cstddef>
#include <memory>
#include <vector>

namespace DirectX
{
    class SoundEffectInstance;
}

namespace NS
{
    namespace Audio
    {
        class XA2Sound;

        //! SoundSystem が鳴らしている音 1 つを指す番号
        struct SoundHandle
        {
            uint32 value = 0;

            [[nodiscard]] bool IsValid() const noexcept { return value != 0; }
        };

        struct SoundListener
        {
            Vector3 position{0.0f, 0.0f, 0.0f};
            Vector3 forward{0.0f, 0.0f, 1.0f};
            Vector3 up{0.0f, 1.0f, 0.0f};
        };

        class SoundSystem : private NonCopyable
        {
        public:
            SoundSystem() noexcept;
            ~SoundSystem();

            [[nodiscard]] SoundHandle Play(const XA2Sound* sound, float volume, bool loop = false);

            [[nodiscard]] SoundHandle PlayAt(const XA2Sound* sound,
                                             const Vector3& position,
                                             float volume,
                                             bool loop = false);

            void SetListener(const Vector3& position, const Vector3& forward, const Vector3& up) noexcept;

            [[nodiscard]] const SoundListener& Listener() const noexcept { return m_listener; }

            void SetFullVolumeDistance(float meters) noexcept;

            [[nodiscard]] static bool IsUsableFullVolumeDistance(float meters) noexcept;

            [[nodiscard]] float FullVolumeDistance() const noexcept { return m_fullVolumeDistance; }

            void Stop(SoundHandle handle) noexcept;

            void StopAll() noexcept;

            void SetVolume(SoundHandle handle, float volume);
            void SetPitch(SoundHandle handle, float octaves);

            [[nodiscard]] bool Exists(SoundHandle handle) const noexcept;

            void Update();

        private:
            struct Voice
            {
                uint32 id = 0;
                std::unique_ptr<DirectX::SoundEffectInstance> instance;
                bool loop = false;
                bool positional = false;
                Vector3 position{0.0f, 0.0f, 0.0f};
            };

            [[nodiscard]] SoundHandle Start(const XA2Sound* sound, float volume, bool loop, const Vector3* position);

            void Apply3D(const Voice& voice) const;

            [[nodiscard]] std::size_t IndexOf(SoundHandle handle) const noexcept;

            std::vector<Voice> m_voices;
            uint32 m_nextId = 1;
            SoundListener m_listener;
            float m_fullVolumeDistance = 1.0f;
        };
    }
}
