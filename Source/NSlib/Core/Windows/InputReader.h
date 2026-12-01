#pragma once

#include "NSlib/Core/Types.h"
#include "NSlib/Core/Windows/Gamepad.h"
#include "NSlib/Core/Windows/Keyboard.h"
#include "NSlib/Core/Windows/Mouse.h"

#include <array>
#include <cstddef>

namespace NS
{
    namespace OS
    {
        struct PressCounts
        {
            std::array<uint32, static_cast<std::size_t>(Key::Count)> keys{};
            std::array<uint32, static_cast<std::size_t>(MouseButton::Count)> mouseButtons{};
            std::array<uint32, static_cast<std::size_t>(GamepadButton::Count)> gamepadButtons{};
            std::array<uint32, static_cast<std::size_t>(GamepadTrigger::Count)> gamepadTriggers{};
        };

        //! InputReader::Read が返す、前の Read から後に押されたキーとボタン
        class InputPresses
        {
        public:
            [[nodiscard]] bool WasPressed(Key k) const noexcept;
            [[nodiscard]] bool WasPressed(MouseButton b) const noexcept;
            [[nodiscard]] bool WasPressed(GamepadButton b) const noexcept;
            //! しきい値を超えて引いたか
            [[nodiscard]] bool WasPressed(GamepadTrigger t) const noexcept;

        private:
            friend class InputReader;

            std::array<bool, static_cast<std::size_t>(Key::Count)> m_keys{};
            std::array<bool, static_cast<std::size_t>(MouseButton::Count)> m_mouseButtons{};
            std::array<bool, static_cast<std::size_t>(GamepadButton::Count)> m_gamepadButtons{};
            std::array<bool, static_cast<std::size_t>(GamepadTrigger::Count)> m_gamepadTriggers{};
        };

        class InputReader
        {
        public:
            InputReader() noexcept;

            //! 前の Read から後に押された物を返す
            [[nodiscard]] InputPresses Read() noexcept;

            void Discard() noexcept;

        private:
            PressCounts m_seen{};
        };
    }
}
