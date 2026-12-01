#pragma once

#include "NSlib/Core/NonCopyable.h"

#include <chrono>
#include <memory>

namespace DirectX
{
    class AudioEngine;
}

namespace NS
{
    namespace Audio
    {
        class AudioDevice : private NonCopyable
        {
        public:
            explicit AudioDevice(bool enable);
            ~AudioDevice();

            [[nodiscard]] bool IsValid() const noexcept
            {
                return m_engine != nullptr;
            }

            void Update();

            void Suspend() noexcept;

            [[nodiscard]] DirectX::AudioEngine* Engine() const noexcept
            {
                return m_engine.get();
            }

        private:
            std::unique_ptr<DirectX::AudioEngine> m_engine;
            std::chrono::steady_clock::time_point m_nextRetryAt{};
            bool m_lost = false;
            bool m_createFailed = false;
        };
    }
}
