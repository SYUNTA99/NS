#pragma once

#include "NSlib/CoreObject/Object.h"

#include <memory>
#include <string>

namespace NS
{
    class D3DShader;

    class Shader : public Object
    {
    public:
        explicit Shader(std::string path);
        ~Shader() noexcept override;

        [[nodiscard]] const std::string& Path() const noexcept;
        [[nodiscard]] D3DShader* D3D() const noexcept;

        [[nodiscard]] bool Reload();

        NS_REFLECT_CLASS(Shader, Object)

    private:
        std::string m_path;
        std::unique_ptr<D3DShader> m_shader;
    };
}
