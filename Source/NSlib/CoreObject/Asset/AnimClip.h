#pragma once

#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/CoreObject/Object.h"

#include <memory>
#include <string>

namespace NS
{
    class AnimClip : public Object
    {
    public:
        AnimClip(std::string path, std::unique_ptr<Anim::AnimClip> clip) noexcept;
        ~AnimClip() noexcept override;

        [[nodiscard]] const std::string& Path() const noexcept;
        [[nodiscard]] const Anim::AnimClip* Clip() const noexcept;

        NS_REFLECT_CLASS(AnimClip, Object)

    private:
        std::string m_path;
        std::unique_ptr<Anim::AnimClip> m_clip;
    };
}
