#pragma once

#include <array>
#include <cassert>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace NS
{
    //! 容量を固定し、追加した要素だけを順に扱う配列
    template <class T, std::size_t N> class LinearArray
    {
    public:
        [[nodiscard]] static constexpr std::size_t Capacity() { return N; }
        [[nodiscard]] constexpr std::size_t Size() const { return m_count; }

        template <class U>
            requires std::is_assignable_v<T&, U&&>
        [[nodiscard]] constexpr bool TryPush(U&& value)
        {
            if (m_count == N)
            {
                return false;
            }
            m_items[m_count] = std::forward<U>(value);
            ++m_count;
            return true;
        }

        constexpr void Clear()
        {
            for (T& item : *this)
            {
                item = T{};
            }
            m_count = 0;
        }

        [[nodiscard]] constexpr T& operator[](std::size_t index)
        {
            assert(index < m_count);
            return m_items[index];
        }

        [[nodiscard]] constexpr const T& operator[](std::size_t index) const
        {
            assert(index < m_count);
            return m_items[index];
        }

        [[nodiscard]] constexpr T* begin() { return m_items.data(); }
        [[nodiscard]] constexpr const T* begin() const { return m_items.data(); }
        [[nodiscard]] constexpr T* end() { return m_items.data() + m_count; }
        [[nodiscard]] constexpr const T* end() const { return m_items.data() + m_count; }

    private:
        std::array<T, N> m_items{};
        std::size_t m_count = 0;
    };
}
