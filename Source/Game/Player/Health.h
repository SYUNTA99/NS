#pragma once

namespace GL
{
    namespace Level
    {
        class Health
        {
        public:
            Health() noexcept = default;
            void SetMaxHealth(int value) noexcept;

            void ApplyDamage(int amount) noexcept;

            void Deplete() noexcept { m_current = 0; }

            void Reset() noexcept { m_current = m_maxHealth; }

            [[nodiscard]] bool IsDead() const noexcept { return m_current <= 0; }
            [[nodiscard]] int Current() const noexcept { return m_current; }

        private:
            int m_maxHealth = 8;
            int m_current = 8;
        };
    }
}
