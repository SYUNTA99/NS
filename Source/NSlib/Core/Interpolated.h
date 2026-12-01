#pragma once

#include "NSlib/Core/Math.h"

namespace NS
{
    [[nodiscard]] inline Vector3 InterpolateValue(const Vector3& previous, const Vector3& current, float alpha) noexcept
    {
        return Vector3::Lerp(previous, current, alpha);
    }

    [[nodiscard]] inline Quaternion InterpolateValue(const Quaternion& previous,
                                                     const Quaternion& current,
                                                     float alpha) noexcept
    {
        return Quaternion::Slerp(previous, current, alpha);
    }

    template <typename T>
    class Interpolated
    {
    public:
        Interpolated() noexcept = default;
        explicit Interpolated(const T& value) noexcept : m_previous(value), m_current(value) {}

        void Set(const T& value) noexcept { m_current = value; }
        void Teleport(const T& value) noexcept
        {
            m_previous = value;
            m_current = value;
        }
        void Snapshot() noexcept { m_previous = m_current; }
        void Shift(const T& delta) noexcept
        {
            m_previous += delta;
            m_current += delta;
        }

        [[nodiscard]] const T& Previous() const noexcept { return m_previous; }
        [[nodiscard]] const T& Current() const noexcept { return m_current; }

        [[nodiscard]] T Lerp(float alpha) const noexcept
        {
            if (alpha >= 1.0f)
            {
                return m_current;
            }
            return InterpolateValue(m_previous, m_current, alpha);
        }

    private:
        T m_previous{};
        T m_current{};
    };
}
