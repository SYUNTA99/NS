#pragma once

#include "Editor/ActionPreview.h"
#include "Editor/Timeline.h"
#include "Editor/TimelinePreview.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    class Scene;
    class SceneActor;
    namespace Gfx
    {
        class D3DDevice;
    }
    namespace Audio
    {
        class AudioDevice;
    }
}

namespace NS
{
    namespace Ed
    {
        struct PreviewEntry
        {
            std::string name;
            int start = 0;

            [[nodiscard]] bool operator==(const PreviewEntry&) const = default;
        };

        struct PreviewTarget
        {
            std::string name;
            std::vector<PreviewEntry> additional;

            [[nodiscard]] bool operator==(const PreviewTarget&) const = default;
        };

        struct ActionPreviewMotion
        {
            std::function<void(SceneActor&, int)> step;
            std::function<bool(const SceneActor&)> ready;
            bool gameplayStartsAction = true;
        };

        using MakeActionPreviewMotion = ActionPreviewMotion (*)(const SceneActor&, std::string_view);

        struct ActionPreviewSource
        {
            std::function<std::unique_ptr<Scene>()> makeScene;
            nlohmann::json sceneJson;
            Gfx::D3DDevice* device = nullptr;
            Audio::AudioDevice* audio = nullptr;
            TimelineFrameRange range;
            uint32 leadActorId = 0;
            PreviewTarget target;
            std::optional<std::size_t> immediateItem;
            std::vector<PreviewProp> props;
            PreviewItemFilter filter;
            MakeActionPreviewMotion makeActionMotion = nullptr;
        };

        //! プレビューを開く側が 1 回だけ受け取る、シーンの作り方と装置
        struct ActionPreviewEnvironment
        {
            std::function<std::unique_ptr<Scene>()> makeScene;
            std::function<nlohmann::json()> captureScene;
            Gfx::D3DDevice* device = nullptr;
            Audio::AudioDevice* audio = nullptr;
            std::string propsDirectory;
            MakeActionPreviewMotion makeActionMotion = nullptr;
        };

        //! 編集中のシーンのコピーからプレビュー用シーンを作り、主役のアクターのアクションを、フレームを指して再生する
        class ActionPreviewRun : public NonCopyable
        {
        public:
            void Open(ActionPreviewSource source);
            void Close() noexcept;
            [[nodiscard]] bool IsOpen() const noexcept { return m_open; }

            void SetProps(std::vector<PreviewProp> props);
            void SetFilter(PreviewItemFilter filter);
            //! 最後にシーンを作れなかった理由
            [[nodiscard]] const std::string& Error() const noexcept { return m_error; }

            [[nodiscard]] Scene* Seek(int frame, bool playingForward = false);

            [[nodiscard]] std::optional<int> Frame() const noexcept { return m_preview.Frame(); }
            [[nodiscard]] TimelinePreview& Preview() noexcept { return m_preview; }

        private:
            [[nodiscard]] std::unique_ptr<Scene> MakeScene();
            [[nodiscard]] bool PlaceProps(Scene& scene);
            [[nodiscard]] std::string TargetError(Scene& scene) const;
            // 切り替えがあれば、作った直後のシーンの主役のアクターへ絞った並びを渡す
            void ApplyFilter(Scene& scene);
            // step のフレームを進める直前に、主役のアクターを止めて target のそのフレームの分を頼む
            void RunTargetFrame(int step, Scene& scene);
            [[nodiscard]] ActionPlayParams PlayParams(Scene& scene, const SceneActor& lead) const;
            void Rebuild();

            ActionPreviewSource m_source;
            uint32 m_firstPropId = k_NoActorId;
            std::string m_error;
            TimelinePreview m_preview;
            ActionPreviewMotion m_motion;
            bool m_open = false;
        };
    }
}
