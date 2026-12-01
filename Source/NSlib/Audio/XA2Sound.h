#pragma once

#include "NSlib/Core/NonCopyable.h"

#include <memory>
#include <string_view>

namespace DirectX
{
    class SoundEffect;
}

namespace NS
{
    namespace Audio
    {
        class AudioDevice;

        class XA2Sound : private NonCopyable
        {
        public:
            XA2Sound(AudioDevice* device, std::string_view path);
            ~XA2Sound();

            [[nodiscard]] bool IsValid() const noexcept
            {
                return m_effect != nullptr;
            }

            //! SoundSystem がソースボイスを作る時に使う
            [[nodiscard]] DirectX::SoundEffect* Effect() const noexcept
            {
                return m_effect.get();
            }

        private:
            std::unique_ptr<DirectX::SoundEffect> m_effect;
        };
    }
}
