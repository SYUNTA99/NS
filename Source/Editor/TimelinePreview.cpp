#include "Editor/TimelinePreview.h"

#include "NSlib/Core/Windows/Input.h"
#include "NSlib/CoreObject/Scene/Scene.h"

#include <algorithm>
#include <utility>

namespace NS
{
    namespace Ed
    {
        TimelinePreview::TimelinePreview() = default;
        TimelinePreview::~TimelinePreview()
        {
            Clear();
        }

        void TimelinePreview::Reset(std::function<std::unique_ptr<NS::Scene>()> create, TimelineFrameRange range)
        {
            Clear();
            m_create = std::move(create);
            m_range = range;
        }

        void TimelinePreview::Clear() noexcept
        {
            if (m_scene != nullptr)
            {
                // アクターの終わりの処理が手元の機器を読まないよう、捨てる間も中立にする
                const OS::ScopedNeutralInput neutral;
                m_scene.reset();
            }
            m_create = {};
            m_frame.reset();
        }

        NS::Scene* TimelinePreview::Seek(int frame, const TimelineStepFns& fns)
        {
            if (!m_create || m_range.last < m_range.first)
            {
                return nullptr;
            }
            const int target = std::clamp(frame, m_range.first, m_range.last);
            const OS::ScopedNeutralInput neutral;
            if (!m_scene || (m_frame.has_value() && target < *m_frame))
            {
                m_scene.reset();
                m_frame.reset();
                m_scene = m_create();
                if (!m_scene)
                {
                    return nullptr;
                }
            }
            int next = m_range.first;
            if (m_frame.has_value())
            {
                if (*m_frame == target)
                {
                    return m_scene.get();
                }
                next = *m_frame + 1;
            }
            m_scene->SetSimulationPaused(false);
            // 範囲の先頭のフレームも 1 歩進めた後の姿。記録と描画で同じ番号を使う
            for (int step = next; step <= target; ++step)
            {
                OS::Input::Get().Gamepad().StopVibration();
                if (fns.before)
                {
                    fns.before(step);
                }
                m_scene->OnUpdate();
                if (fns.after)
                {
                    fns.after(step, *m_scene);
                }
            }
            m_scene->SetSimulationPaused(true);
            m_frame = target;
            return m_scene.get();
        }

        bool TimelinePreview::RenderView(const SceneView& view)
        {
            return RenderViews({view});
        }

        bool TimelinePreview::RenderViews(std::vector<SceneView> views)
        {
            if (!m_scene || !m_frame.has_value() || views.empty() ||
                std::ranges::any_of(views, [](const SceneView& view) { return view.target == nullptr; }))
            {
                return false;
            }
            m_scene->GetSceneRenderer()->SetSceneViews(std::move(views));
            m_scene->OnRender();
            m_scene->GetSceneRenderer()->SetSceneViews({});
            return true;
        }
    } // namespace Ed
} // namespace NS
