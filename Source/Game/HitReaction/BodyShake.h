#pragma once

#include "Game/HitReaction/ReboundActionItems.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/SubObjs/VirtualCamera.h"

#include <array>

namespace NS
{
    class SceneActor;
    class Model;
}

// 当たりで所有者の描く形だけを動かす 3 つの見た目と、その計算

namespace GL
{
    namespace Level
    {
        struct ModelMotionTarget
        {
            const NS::SceneActor* actor = nullptr;
            NS::Model* model = nullptr;
        };

        class ModelMotionRun
        {
        public:
            virtual ~ModelMotionRun() = default;
            [[nodiscard]] virtual bool OnUpdate(const ModelMotionTarget& target) = 0;
            virtual void Scale(float scale) noexcept = 0;
            virtual void Stop(const ModelMotionTarget& target) noexcept = 0;
            [[nodiscard]] virtual const void* Kind() const noexcept = 0;
        };
        [[nodiscard]] float BodyShakeReach(int frame, int length, float amplitude) noexcept;

        struct BodyTremor
        {
            NS::Vector3 contactOffset{};
            float amplitude = 0.0f;
            NS::Vector3 right{};
            float elapsedFrames = 0.0f;
            NS::Vector3 up{};
            float framesPerMeter = 0.0f;
            float ringFrames = 0.0f;

            //! Model::SetDrawValues へ渡す並びにする
            [[nodiscard]] std::array<NS::Vector4, 4> DrawValues() const noexcept;
            [[nodiscard]] static BodyTremor FromDrawValues(const std::array<NS::Vector4, 4>& values) noexcept;
            [[nodiscard]] bool IsFinite() const noexcept;
        };

        //! 横揺れを毎フレーム Model::SetDrawOffset へ書く
        class BodyShakeRun final : public ModelMotionRun
        {
        public:
            BodyShakeRun(const HitBodyShakeInfo& info,
                         const NS::Vector3& axis,
                         float amplitudeMeters,
                         int length,
                         NS::uint32 seed,
                         float firstSign) noexcept
                : m_info(info), m_axis(axis), m_amplitude(amplitudeMeters), m_length(length), m_seed(seed),
                  m_firstSign(firstSign)
            {
            }
            [[nodiscard]] bool OnUpdate(const ModelMotionTarget& owner) override;
            void Scale(float scale) noexcept override { m_amplitude *= scale; }
            void Stop(const ModelMotionTarget& owner) noexcept override;
            [[nodiscard]] static const void* StaticKind() noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }

            [[nodiscard]] NS::Vector3 OffsetAt(int frame) const noexcept;

        private:
            HitBodyShakeInfo m_info;
            NS::Vector3 m_axis;
            float m_amplitude = 0.0f;
            int m_length = 0;
            NS::uint32 m_seed = 0;
            float m_firstSign = 1.0f;
            int m_frame = 0;
        };

        //! 描く倍率の曲線を毎フレーム Model::SetDrawShapeScale へ書く
        class BodyShapeRun final : public ModelMotionRun
        {
        public:
            BodyShapeRun(const HitShapeInfo& info, const NS::Vector3& alongDirection, int length) noexcept
                : m_info(info), m_alongDirection(alongDirection), m_length(length)
            {
            }
            [[nodiscard]] bool OnUpdate(const ModelMotionTarget& owner) override;
            void Scale(float) noexcept override {}
            void Stop(const ModelMotionTarget& owner) noexcept override;
            [[nodiscard]] static const void* StaticKind() noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }

            [[nodiscard]] NS::Vector3 ScaleAt(int frame) const noexcept;

        private:
            HitShapeInfo m_info;
            NS::Vector3 m_alongDirection;
            int m_length = 0;
            int m_frame = -1;
        };

        //! 震えを毎フレーム Model::SetDrawValues へ書く
        class BodyTremorRun final : public ModelMotionRun
        {
        public:
            BodyTremorRun(const HitBodyTremorInfo& info,
                          const NS::Vector3& contactOffset,
                          int length,
                          float bodyLength) noexcept;
            [[nodiscard]] bool OnUpdate(const ModelMotionTarget& owner) override;
            void Scale(float scale) noexcept override;
            void Stop(const ModelMotionTarget& owner) noexcept override;
            [[nodiscard]] static const void* StaticKind() noexcept;
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }

        private:
            [[nodiscard]] BodyTremor MakeBodyTremor(int elapsedFrames,
                                                    const NS::Vector3& root,
                                                    const NS::CameraPose& pose) const noexcept;

            HitBodyTremorInfo m_info;
            NS::Vector3 m_contactOffset;
            int m_reachFrames = 0;
            int m_length = 0;
            float m_bodyLength = 0.0f;
            int m_elapsed = -1;
        };
    }
}
