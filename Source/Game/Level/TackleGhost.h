#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/Object.h"

#include <memory>
#include <string_view>

namespace NS
{
    class SceneActor;
    class ActionItemRun;
    struct ActionItemStart;
}

namespace GL
{
    namespace Level
    {
        struct TackleGhostInfo
        {
            std::string_view typeName = "TackleGhost";
            std::string_view label = "残像";
            float spreadPixels = 0.0f;
            float sideOpacity = 0.0f;
            float releaseOpacity = 0.0f;
            int releaseFrames = 0;

            [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

            NS_REFLECT_BEGIN(TackleGhostInfo, void)
            NS_FIELD(spreadPixels, "離れのピクセル", NS::FieldRange::NonNegative())
            NS_FIELD(sideOpacity, "左右の残像の不透明度", NS::FieldRange::Unit())
            NS_FIELD(releaseOpacity, "明けの残像の不透明度", NS::FieldRange::Unit())
            NS_FIELD(releaseFrames, "明けの残像のフレーム数")
            NS_REFLECT_END_VALUE()
        };

        class TackleGhost final : public NS::Object
        {
        public:
            NS_REFLECT_BEGIN(TackleGhost, NS::Object)
            NS_FIELD(m_sortPriority, "描く順")
            NS_REFLECT_END()

            //! 長さが0以下かカメラが無ければ始めない
            [[nodiscard]] bool Start(const NS::SceneActor& owner, const TackleGhostInfo& info, int holdFrames);
            void ShowFirstFrame(NS::Model& model);
            [[nodiscard]] NS::uint32 RunId() const noexcept { return m_runId; }
            void Stop(NS::Model* model) noexcept;
            void ScaleOpacity(float scale) noexcept;
            void Step(const NS::SceneActor* owner, NS::Model* model);

            [[nodiscard]] bool SetSpread(const NS::Vector3& spread) noexcept;
            [[nodiscard]] const NS::Vector3& Spread() const noexcept { return m_spread; }
            [[nodiscard]] bool SetSideOpacity(float opacity) noexcept;
            [[nodiscard]] float SideOpacity() const noexcept { return m_sideOpacity; }
            [[nodiscard]] NS::Matrix SideWorldMatrix(const NS::Model* model,
                                                     const NS::Matrix& root,
                                                     float alpha,
                                                     float side) const noexcept;

            void CaptureAfterimage(const NS::Model* model, const NS::Matrix& root) noexcept;
            [[nodiscard]] bool SetAfterimageOpacity(float opacity) noexcept;
            [[nodiscard]] float AfterimageOpacity() const noexcept { return m_afterimageOpacity; }
            [[nodiscard]] const NS::Matrix& AfterimageWorldMatrix() const noexcept { return m_afterimageWorld; }
            [[nodiscard]] int SortPriority() const noexcept { return m_sortPriority; }

        private:
            [[nodiscard]] bool AdvanceRun(const NS::Model* model, const NS::Matrix& root) noexcept;
            void WriteCopies(NS::Model& model) const;

            NS::Vector3 m_axis{1.0f, 0.0f, 0.0f};
            float m_spreadMeters = 0.0f;
            float m_runSideOpacity = 0.0f;
            int m_stopLength = 0;
            int m_releaseFrames = 0;
            float m_releaseOpacity = 0.0f;
            int m_frame = 0;
            NS::uint32 m_runId = 0;
            bool m_running = false;
            NS::Vector3 m_spread{0.0f, 0.0f, 0.0f};
            float m_sideOpacity = 0.0f;
            NS::Matrix m_afterimageWorld = NS::Matrix::Identity;
            float m_afterimageOpacity = 0.0f;
            int m_sortPriority = -1;
        };
    }
}
