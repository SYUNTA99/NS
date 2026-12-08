#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/D3D11/D3dCommon.h"

#include <optional>

namespace NS
{
    class D3DGpuTimer : public NonCopyable
    {
    public:
        D3DGpuTimer() noexcept;
        ~D3DGpuTimer();

        [[nodiscard]] bool IsValid() const noexcept;

        void Begin() noexcept;

        void End() noexcept;

        [[nodiscard]] std::optional<float> ReadMilliseconds() noexcept;

    private:
        ComPtr<ID3D11Query> m_disjoint;
        ComPtr<ID3D11Query> m_start;
        ComPtr<ID3D11Query> m_end;
        bool m_begun = false;
        bool m_ended = false;
    };
}
