#pragma once

#include "NSlib/CoreObject/Reflection/Curve.h"
#include "NSlib/Core/NonCopyable.h"

#include <vector>

namespace NS
{
    class SceneActor;

    struct PadRumbleDesc
    {
        Curve left{};
        Curve right{};
        int frames = 0;
    };

    class PadRumbleDirector final : public NonCopyable
    {
    public:
        PadRumbleDirector() = default;
        ~PadRumbleDirector() noexcept;

        void Clear();

        void Start(const SceneActor* requester, const PadRumbleDesc& pad);
        void Blend(const SceneActor* requester, const PadRumbleDesc& pad);
        [[nodiscard]] uint32 Add(const SceneActor* requester, const PadRumbleDesc& pad);
        void Stop(uint32 id);

        void Stop(const SceneActor* requester);

        void Scale(const SceneActor* requester, float scale);

        void Update();

    private:
        void Write();
        void EndRumble();

        struct Layer
        {
            PadRumbleDesc pad;
            int startElapsed = 0;
            const SceneActor* requester = nullptr;
            float scale = 1.0f;
            uint32 id = 0;
        };

        std::vector<Layer> m_layers;
        int m_elapsed = 0;
        bool m_running = false;
        bool m_justStarted = false;
        uint32 m_nextId = 1;
    };
}
