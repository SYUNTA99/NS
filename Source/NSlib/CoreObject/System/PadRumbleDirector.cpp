#include "NSlib/CoreObject/System/PadRumbleDirector.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/CoreObject/ActorList.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/Core/Windows/Input.h"

#include <algorithm>

namespace NS
{
    PadRumbleDirector::~PadRumbleDirector() noexcept
    {
        // 振動の途中で場面を捨てても、パッドを震わせたままにしない。
        // EndRumble は曲線を読む Write を通り noexcept でないので、ここでは 0 を直に書く
        if (m_running)
        {
            (void)OS::Input::Get().Gamepad().SetVibration(0.0f, 0.0f);
        }
    }

    void PadRumbleDirector::Clear()
    {
        m_layers.clear();
        EndRumble();
    }

    void PadRumbleDirector::EndRumble()
    {
        // 振動していない時は書かない。ほかの物が書いたパッドの値を 0 で消さない
        if (!m_running)
        {
            return;
        }
        m_elapsed = 0;
        m_running = false;
        m_justStarted = false;
        Write();
    }

    void PadRumbleDirector::Start(const SceneActor* requester, const PadRumbleDesc& pad)
    {
        NS_ASSERT(Scene, requester != nullptr, "PadRumbleDirector::Start: 頼んだ物が null");
        m_layers.clear();
        m_layers.push_back(Layer{.pad = pad, .startElapsed = 0, .requester = requester});
        m_elapsed = 0;
        m_running = true;
        m_justStarted = true;
        Write();
    }

    void PadRumbleDirector::Blend(const SceneActor* requester, const PadRumbleDesc& pad)
    {
        NS_ASSERT(Scene, requester != nullptr, "PadRumbleDirector::Blend: 頼んだ物が null");
        if (!m_running)
        {
            Start(requester, pad);
            return;
        }
        m_layers.push_back(Layer{.pad = pad, .startElapsed = m_elapsed, .requester = requester});
        Write();
    }

    uint32 PadRumbleDirector::Add(const SceneActor* requester, const PadRumbleDesc& pad)
    {
        NS_ASSERT(Scene, requester != nullptr, "PadRumbleDirector::Add: 頼んだ物が null");
        if (pad.frames <= 0)
        {
            return 0;
        }
        if (!m_running)
        {
            m_layers.clear();
            m_elapsed = 0;
            m_running = true;
            m_justStarted = true;
        }
        if (m_nextId == 0)
        {
            ++m_nextId;
        }
        const uint32 id = m_nextId++;
        m_layers.push_back(Layer{.pad = pad, .startElapsed = m_elapsed, .requester = requester, .id = id});
        Write();
        return id;
    }

    void PadRumbleDirector::Stop(uint32 id)
    {
        if (id != 0 && std::erase_if(m_layers, [id](const Layer& layer) { return layer.id == id; }) != 0)
        {
            Write();
        }
    }

    void PadRumbleDirector::Stop(const SceneActor* requester)
    {
        NS_ASSERT(Scene, requester != nullptr, "PadRumbleDirector::Stop: 頼んだ物が null");
        std::erase_if(m_layers, [requester](const Layer& layer) { return layer.requester == requester; });
        if (!m_layers.empty())
        {
            Write();
            return;
        }
        EndRumble();
    }

    void PadRumbleDirector::Scale(const SceneActor* requester, float scale)
    {
        NS_ASSERT(Scene, requester != nullptr, "PadRumbleDirector::Scale: 頼んだ物が null");
        if (!m_running)
        {
            return;
        }
        for (Layer& layer : m_layers)
        {
            if (layer.requester == requester)
            {
                layer.scale *= scale;
            }
        }
        Write();
    }

    // 書かれなかったフレームは Gamepad::Update が 0 にするので、振動の間は毎フレーム書く
    void PadRumbleDirector::OnTick()
    {
        if (m_justStarted)
        {
            m_justStarted = false;
        }
        else if (m_running)
        {
            ++m_elapsed;
            Write();
        }
    }

    void PadRumbleDirector::Write()
    {
        OS::GamepadVibration speed{};
        bool anyRunning = false;
        for (const Layer& layer : m_layers)
        {
            const int elapsed = m_elapsed - layer.startElapsed;
            if (elapsed < layer.pad.frames)
            {
                speed.left += layer.pad.left.Evaluate(static_cast<float>(elapsed)) * layer.scale;
                speed.right += layer.pad.right.Evaluate(static_cast<float>(elapsed)) * layer.scale;
                anyRunning = true;
            }
        }
        if (!anyRunning)
        {
            // 終わりのフレームも 0 を書く。書かないと次の Input::Update までは前の値が読める
            m_running = false;
        }
        // 重ねた和と、キーの値を行き過ぎた曲線は 1 を超えるので、モーターの範囲 0〜1 に収める
        speed.left = std::clamp(speed.left, 0.0f, 1.0f);
        speed.right = std::clamp(speed.right, 0.0f, 1.0f);
        // 非数は clamp を通り抜けて書けないので、以後は書かない
        if (!OS::Input::Get().Gamepad().SetVibration(speed.left, speed.right))
        {
            NS_LOG_WARN(
                Scene, "パッドの振動の速さが非数で、震わせなかった: 左 {} 右 {}", speed.left, speed.right);
            m_running = false;
        }
    }
} // namespace NS
