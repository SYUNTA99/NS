#pragma once

#include "NSlib/CoreObject/Object.h"

#include <memory>
#include <string>

namespace NS
{
    namespace Audio
    {
        class XA2Sound;
    }

    class Sound : public Object
    {
    public:
        Sound(std::string path, std::unique_ptr<Audio::XA2Sound> xa2) noexcept;
        ~Sound() noexcept override;

        [[nodiscard]] const std::string& Path() const noexcept;
        [[nodiscard]] bool IsValid() const noexcept;
        [[nodiscard]] Audio::XA2Sound* XA2() const noexcept;

        NS_REFLECT_CLASS(Sound, Object)

    private:
        std::string m_path;
        std::unique_ptr<Audio::XA2Sound> m_xa2;
    };
}
