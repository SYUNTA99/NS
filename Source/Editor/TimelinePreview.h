#pragma once

#include "Editor/Timeline.h"
#include "NSlib/Core/NonCopyable.h"

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace NS
{
    class Scene;
    struct SceneView;
    namespace OS
    {
        struct InputDevices;
    }
}

namespace NS
{
    namespace Ed
    {
        struct TimelineStepFns
        {
            std::function<void(int frame)> before;                   // そのフレームの Scene::OnUpdate の直前
            std::function<void(int frame, Scene& scene)> after;  // そのフレームの Scene::OnUpdate の直後
        };

        //! 編集中のシーンと別に持つ、プレビューのためのシーン
        class TimelinePreview : public NonCopyable
        {
        public:
            TimelinePreview();
            ~TimelinePreview();

            //! 前のシーンを捨て、始まりの状態を作る関数と範囲を受け取る
            void Reset(std::function<std::unique_ptr<NS::Scene>()> create, TimelineFrameRange range);
            void Clear() noexcept;
            [[nodiscard]] NS::Scene* Seek(int frame, const TimelineStepFns& fns);
            [[nodiscard]] NS::Scene* Scene() const noexcept { return m_scene.get(); }
            [[nodiscard]] std::optional<int> Frame() const noexcept { return m_frame; }
            bool RenderView(const SceneView& view);
            bool RenderViews(std::vector<SceneView> views);

        private:
            std::function<std::unique_ptr<NS::Scene>()> m_create;
            TimelineFrameRange m_range;
            std::unique_ptr<NS::Scene> m_scene;
            std::optional<int> m_frame;
            // 進める間に読む機器。手元の機器を読まず、振動を手元のパッドへ送らない
            std::unique_ptr<OS::InputDevices> m_devices;
        };
    }
}
