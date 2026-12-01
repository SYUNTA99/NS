#pragma once

#include <array>

namespace NS
{
    class Material;
}

namespace GL
{
    namespace Level
    {
        struct WaterSwellWave
        {
            float angle = 0.0f;
            float wavelength = 0.0f;
            float weight = 0.0f;
        };

        struct WaterSwell
        {
            float height = 0.0f;
            float speed = 0.0f;
            float gravity = 0.0f;
            float directionX = 0.0f;
            float directionZ = 0.0f;
            std::array<WaterSwellWave, 3> waves{};
        };

        [[nodiscard]] WaterSwell ReadWaterSwell(const NS::Material* material);

        [[nodiscard]] float WaterSwellHeight(const WaterSwell& swell, float x, float z, float timeSeconds) noexcept;
    }
}
