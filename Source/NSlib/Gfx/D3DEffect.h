#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Types.h"

#pragma warning(push, 0)
#include <Effekseer.h>
#pragma warning(pop)

#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace NS
{
    namespace Gfx
    {
        //! Effekseer のエフェクトデータ
        class D3DEffect : public NonCopyable
        {
        public:
            [[nodiscard]] static std::unique_ptr<D3DEffect> LoadFromFile(std::string_view path,
                                                                         std::optional<uint32> seed = std::nullopt) noexcept;

            [[nodiscard]] static uint32 DefaultSeed(std::string_view path) noexcept;

            ~D3DEffect();

            [[nodiscard]] const Effekseer::EffectRef& Native() const noexcept { return m_effect; }
            [[nodiscard]] uint32 Seed() const noexcept { return m_seed; }

        private:
            D3DEffect(Effekseer::EffectRef effect, uint32 seed) noexcept;

            Effekseer::EffectRef m_effect;
            uint32 m_seed = 1u;
        };
    }
}
