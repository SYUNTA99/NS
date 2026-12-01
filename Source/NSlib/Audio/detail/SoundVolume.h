#pragma once

#include <Audio.h>

#include "NSlib/Core/Math.h"

#include <cmath>

namespace NS
{
    namespace Audio
    {
        namespace detail
        {
            [[nodiscard]] inline float ToXAudioVolume(float volume) noexcept
            {
                if (std::isnan(volume))
                {
                    return 0.0f;
                }
                return Clamp(volume, 0.0f, XAUDIO2_MAX_VOLUME_LEVEL);
            }
        }
    }
}
