#include "NSlib/CoreObject/Asset/Texture.h"

#include "NSlib/D3D11/D3DTexture.h"

namespace NS
{
    Texture::Texture(std::string path) : m_path(std::move(path)), m_texture(D3DTexture::Create({.path = m_path}))
    {
    }

    Texture::~Texture() noexcept = default;

    const std::string& Texture::Path() const noexcept { return m_path; }

    D3DTexture* Texture::D3D() const noexcept { return m_texture.get(); }
}
