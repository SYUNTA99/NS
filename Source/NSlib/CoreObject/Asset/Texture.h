#pragma once

#include "NSlib/CoreObject/Object.h"

#include <memory>
#include <string>

namespace NS
{
    class D3DTexture;

    class Texture : public Object
    {
    public:
        explicit Texture(std::string path);
        ~Texture() noexcept override;

        [[nodiscard]] const std::string& Path() const noexcept;

        [[nodiscard]] D3DTexture* D3D() const noexcept;

        NS_REFLECT_CLASS(Texture, Object)

    private:
        std::string m_path;
        std::unique_ptr<D3DTexture> m_texture;
    };
}
