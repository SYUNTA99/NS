#pragma once

#include "NSlib/CoreObject/Object.h"

#include <memory>
#include <string>

namespace NS
{
    namespace Gfx
    {
        class D3DShader;
    }

    class Shader : public Object
    {
    public:
        explicit Shader(std::string path);
        ~Shader() noexcept override;

        [[nodiscard]] const std::string& Path() const noexcept;
        [[nodiscard]] Gfx::D3DShader* D3D() const noexcept;

        [[nodiscard]] bool Reload();

        NS_REFLECT_CLASS(Shader, Object)

    private:
        std::string m_path;
        std::unique_ptr<Gfx::D3DShader> m_shader;
    };
}
