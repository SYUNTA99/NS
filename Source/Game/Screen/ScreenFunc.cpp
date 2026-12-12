#include "Game/Screen/ScreenFunc.h"

#include "NSlib/Core/Windows/Input.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Texture.h"
#include "NSlib/D3D11/D3DTexture.h"
#include "NSlib/UI/ImageRect.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

namespace ScreenFunc
{
    const NS::D3DTexture* LoadScreenTexture(std::string_view path, std::string_view owner)
    {
        // 空の名前は画像を置かない指定なので、読まずに何も描かない
        if (path.empty())
        {
            return nullptr;
        }
        const std::optional<std::string> resolved = NS::ResolveContentPath(std::string{path});
        if (!resolved)
        {
            NS_LOG_ERROR("{} の画像 {} は ContentRoot の外", owner, path);
            return nullptr;
        }
        const NS::D3DTexture* texture = NS::AssetManager::Get().LoadTexture(*resolved)->D3D();
        // 代わりの絵は描いて見せ、読めなかった事は ERROR で知らせる
        if (texture != nullptr && texture->IsUsingFallback())
        {
            NS_LOG_ERROR("{} の画像 {} を読めない", owner, path);
        }
        return texture;
    }

    void Place(NS::UI::ImageRect& image,
               const NS::Vector2& anchor,
               const NS::Vector2& offset,
               const NS::Vector2& size) noexcept
    {
        image.SetAnchor(anchor);
        image.SetPivot(anchor);
        image.SetOffset(offset);
        image.SetSize(size);
    }

    void PlaceScaled(NS::UI::ImageRect& image,
                     const NS::Vector2& anchor,
                     const NS::Vector2& offset,
                     const NS::Vector2& size,
                     float scale) noexcept
    {
        // 基準点に合わせる点は画像の anchor の割合の点なので、大きさを変えた分だけ中心からのずれを足し戻す
        const NS::Vector2 grown{size.x * (scale - 1.0f), size.y * (scale - 1.0f)};
        const NS::Vector2 shifted{offset.x + (anchor.x - 0.5f) * grown.x, offset.y + (anchor.y - 0.5f) * grown.y};
        Place(image, anchor, shifted, NS::Vector2{size.x * scale, size.y * scale});
    }

    float BounceScale(int frame, int frames, float startScale) noexcept
    {
        if (frames <= 0 || frame >= frames || std::isnan(startScale))
        {
            return 1.0f;
        }
        const float t = static_cast<float>(std::max(frame, 0)) / static_cast<float>(frames);
        const float decay = (1.0f - t) * (1.0f - t);
        // cos の 1 周で、出始めの大きさ → 元の大きさ → 少し小さい → 元の大きさ と動く
        return 1.0f + (startScale - 1.0f) * decay * std::cos(2.0f * NS::PI * t);
    }

    float BlinkAlpha(int frame, int periodFrames, float minAlpha) noexcept
    {
        if (periodFrames <= 0 || std::isnan(minAlpha))
        {
            return 1.0f;
        }
        const float lowest = NS::Clamp(minAlpha, 0.0f, 1.0f);
        int phase = frame % periodFrames;
        if (phase < 0)
        {
            phase += periodFrames;
        }
        const float angle = 2.0f * NS::PI * static_cast<float>(phase) / static_cast<float>(periodFrames);
        const float wave = 0.5f + 0.5f * std::cos(angle);
        return lowest + (1.0f - lowest) * wave;
    }

    bool WasDecidePressed() noexcept
    {
        const NS::Input& input = NS::Input::Get();
        const NS::Keyboard& keyboard = input.Keyboard();
        const NS::Gamepad& pad = input.Gamepad();
        // UI が文字の入力を受けている間は、キーボードを決定に使わない
        const bool keyboardDecided = !input.UiWantsKeyboard() &&
                                     (keyboard.WasPressed(NS::Key::Enter) || keyboard.WasPressed(NS::Key::Space));
        return keyboardDecided || pad.WasPressed(NS::GamepadButton::A) ||
               pad.WasPressed(NS::GamepadButton::Start);
    }

    bool WasAnyPressed() noexcept
    {
        const NS::Input& input = NS::Input::Get();
        const NS::Keyboard& keyboard = input.Keyboard();
        const NS::Gamepad& pad = input.Gamepad();
        // Esc はカーソルを出す・終える押しなので、進む押しに数えない
        const bool keyboardPressed =
            !input.UiWantsKeyboard() && keyboard.WasAnyPressed() && !keyboard.WasPressed(NS::Key::Escape);
        return keyboardPressed || input.Mouse().WasAnyPressed() || pad.WasAnyPressed() ||
               pad.WasPressed(NS::GamepadTrigger::Left) || pad.WasPressed(NS::GamepadTrigger::Right);
    }

    bool WasUpPressed() noexcept
    {
        const NS::Input& input = NS::Input::Get();
        const NS::Keyboard& keyboard = input.Keyboard();
        const bool keyboardPressed =
            !input.UiWantsKeyboard() && (keyboard.WasPressed(NS::Key::W) || keyboard.WasPressed(NS::Key::Up));
        return keyboardPressed || input.Gamepad().WasPressed(NS::GamepadButton::DPadUp);
    }

    bool WasDownPressed() noexcept
    {
        const NS::Input& input = NS::Input::Get();
        const NS::Keyboard& keyboard = input.Keyboard();
        const bool keyboardPressed =
            !input.UiWantsKeyboard() && (keyboard.WasPressed(NS::Key::S) || keyboard.WasPressed(NS::Key::Down));
        return keyboardPressed || input.Gamepad().WasPressed(NS::GamepadButton::DPadDown);
    }
}
