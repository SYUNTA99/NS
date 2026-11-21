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
} // namespace NS

namespace NS
{
    namespace Ed
    {
        //! Seek が 1 フレーム進めるたびに呼ぶ関数。空なら呼ばない
        //! どちらも機器が中立の間に呼ばれる
        struct TimelineStepFns
        {
            std::function<void(int frame)> before;                   // そのフレームの Scene::OnUpdate の直前
            std::function<void(int frame, Scene& scene)> after;  // そのフレームの Scene::OnUpdate の直後
        };

        //! 編集中のシーンと別に持つ、下見のためのシーン
        //! 再生の時計を持たず、指定されたフレームまで進めて止まる。シーンの中身は作る関数が決める
        class TimelinePreview : public NonCopyable
        {
        public:
            TimelinePreview();
            ~TimelinePreview();

            //! 前のシーンを捨て、始まりの状態を作る関数と範囲を受け取る
            //! create は範囲の先頭より 1 歩前のシーンを作る
            //! 素材と D3DDevice はこの下見より長く生きること
            void Reset(std::function<std::unique_ptr<NS::Scene>()> create, TimelineFrameRange range);
            //! シーンと作る関数を手放す
            void Clear() noexcept;
            //! 指定のフレームまで 1 フレームずつ進めて、止めたシーンを所有せずに返す。作れなければ nullptr
            //! 前のフレームへ戻る時は頭から作り直して進め、同じフレームでは進めない
            //! 進める間は読む側の機器を中立にし、実機の振動を止める
            [[nodiscard]] NS::Scene* Seek(int frame, const TimelineStepFns& fns);
            [[nodiscard]] NS::Scene* Scene() const noexcept { return m_scene.get(); }
            [[nodiscard]] std::optional<int> Frame() const noexcept { return m_frame; }
            //! 今のフレームを view の描画先へ描く。時間は進めない
            //! @return 描画を呼べた場合 true
            bool RenderView(const SceneView& view);
            bool RenderViews(std::vector<SceneView> views);

        private:
            std::function<std::unique_ptr<NS::Scene>()> m_create;
            TimelineFrameRange m_range;
            std::unique_ptr<NS::Scene> m_scene;
            std::optional<int> m_frame;
        };
    } // namespace Ed
} // namespace NS
