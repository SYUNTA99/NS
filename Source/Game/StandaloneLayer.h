#pragma once

#include "NSlib/App/Layer.h"

#include "NSlib/Core/Types.h"
#include "NSlib/Core/Windows/InputReader.h"

class StandaloneLayer : public NS::Layer
{
public:
    enum class EscapeResponse : NS::uint8
    {
        ReleaseCursor,
        Quit
    };

    StandaloneLayer();

    void OnAttach() override;

    void OnUpdate() override;

    //! 非表示ならカーソルを解放し、表示中なら終了する
    [[nodiscard]] static EscapeResponse ResolveEscape(bool cursorVisible) noexcept;

private:
    NS::OS::InputReader m_inputReader;
};
