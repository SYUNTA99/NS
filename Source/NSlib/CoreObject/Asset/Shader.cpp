#include "NSlib/CoreObject/Asset/Shader.h"

#include "NSlib/D3D11/D3DShader.h"

#include <utility>

namespace NS
{
    Shader::Shader(std::string path) : m_path(std::move(path)), m_shader(D3DShader::Create(m_path)) {}

    Shader::~Shader() noexcept = default;

    const std::string& Shader::Path() const noexcept { return m_path; }

    D3DShader* Shader::D3D() const noexcept { return m_shader.get(); }

    bool Shader::Reload() { return m_shader->Reload(m_path); }
}
