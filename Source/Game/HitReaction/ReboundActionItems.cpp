#include "Game/HitReaction/ReboundActionItems.h"

#include "Game/HitReaction/BodyShake.h"
#include "Game/HitReaction/CameraHitModifiers.h"
#include "NSlib/CoreObject/Action/ActorActionInfo.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "NSlib/CoreObject/System/SceneRenderer.h"

#include <cmath>
#include <memory>
#include <utility>

namespace GL::Level
{
    namespace
    {
        NS::Vector3 ContactOffset(const NS::ActionItemStart& start)
        {
            const NS::Vector3 root = start.actor->Transform().Position();
            return start.params.origin.value_or(root) - root;
        }

        NS::Vector3 TowardContact(const NS::ActionItemStart& start)
        {
            const NS::Vector3 offset = ContactOffset(start);
            const float length = offset.Length();
            return NS::HasPositiveMagnitude(length) ? offset / length : NS::Vector3{};
        }

        NS::Vector3 HorizontalDirection(const NS::ActionItemStart& start)
        {
            NS::Vector3 direction{};
            (void)NS::TryNormalizeHorizontal(start.params.direction.value_or(NS::Vector3{}), direction);
            return direction;
        }

        class ModelItemRun final : public NS::ActionItemRun
        {
        public:
            ModelItemRun(NS::SceneActor& actor, std::unique_ptr<ModelMotionRun> motion)
                : m_actor(actor), m_motion(std::move(motion))
            {
            }

            void Sample(int) override {}
            void SampleAfterBody() override
            {
                if (!m_motion->OnUpdate(Target()))
                {
                    Stop();
                }
            }
            void Scale(float scale) override { m_motion->Scale(scale); }
            void Stop() noexcept override { m_motion->Stop(Target()); }
            [[nodiscard]] const void* Channel() const noexcept override { return m_motion->Kind(); }

        private:
            [[nodiscard]] ModelMotionTarget Target() const noexcept
            {
                return {.actor = &m_actor, .model = m_actor.ModelSubObj()};
            }

            NS::SceneActor& m_actor;
            std::unique_ptr<ModelMotionRun> m_motion;
        };

        class CameraItemRun final : public NS::ActionItemRun
        {
        public:
            CameraItemRun(NS::SceneActor& actor, const NS::CameraModifier& modifier) noexcept
                : m_actor(actor), m_modifier(&modifier), m_kind(modifier.Kind())
            {
            }

            void Sample(int) override {}
            void Finish() noexcept override {}
            void Stop() noexcept override
            {
                NS_ASSERT(Game, m_actor.OwningScene() != nullptr, "CameraItemRun::Stop: シーンに居ない");
                NS::CameraManager* camera = m_actor.OwningScene()->GetCameraManager();
                if (camera->FindModifierOf<NS::CameraModifier>(&m_actor, m_kind) == m_modifier)
                {
                    camera->RemoveModifiersOf(&m_actor, m_kind);
                }
            }
            [[nodiscard]] const void* Channel() const noexcept override { return m_kind; }

        private:
            NS::SceneActor& m_actor;
            const NS::CameraModifier* m_modifier;
            const void* m_kind;
        };

        std::unique_ptr<NS::ActionItemRun> StartCamera(NS::SceneActor& actor,
                                                        std::unique_ptr<NS::CameraModifier> modifier)
        {
            NS_ASSERT(Game, actor.OwningScene() != nullptr, "StartCamera: シーンに居ない");
            NS::CameraModifier* identity = modifier.get();
            if (identity == nullptr || !actor.OwningScene()->GetCameraManager()->AddModifier(std::move(modifier), &actor))
            {
                return nullptr;
            }
            return std::make_unique<CameraItemRun>(actor, *identity);
        }

        class GroundWaveRun final : public NS::ActionItemRun
        {
        public:
            GroundWaveRun(NS::SceneRenderer& renderer, const HitGroundWaveInfo& info, NS::Vector3 center, float scale)
                : m_renderer(renderer), m_info(info), m_center(center), m_scale(scale)
            {
            }

            void Sample(int frame) override
            {
                m_frame = frame;
                const float elapsed = static_cast<float>(frame);
                m_renderer.SetSceneValue(0, {m_center.x, m_center.z, m_info.radius.Evaluate(elapsed),
                                            m_info.strength.Evaluate(elapsed) * m_scale}, this);
            }
            void Scale(float scale) override
            {
                m_scale *= scale;
                Sample(m_frame);
            }
            void Stop() noexcept override { m_renderer.ClearSceneValue(0, this); }

        private:
            NS::SceneRenderer& m_renderer;
            HitGroundWaveInfo m_info;
            NS::Vector3 m_center;
            float m_scale;
            int m_frame = 0;
        };
    }

    std::unique_ptr<NS::ActionItemRun> HitShapeInfo::Start(const NS::ActionItemStart& start) const
    {
        if (start.actor->ModelSubObj() == nullptr || start.length <= 0)
        {
            return nullptr;
        }
        NS::Vector3 direction = HorizontalDirection(start);
        if (NS::IsNearlyZero(direction.LengthSquared()))
        {
            (void)NS::TryNormalizeHorizontal(ContactOffset(start), direction);
        }
        return std::make_unique<ModelItemRun>(
            *start.actor, std::make_unique<BodyShapeRun>(*this, direction, start.length));
    }

    std::unique_ptr<NS::ActionItemRun> HitBodyShakeInfo::Start(const NS::ActionItemStart& start) const
    {
        NS_ASSERT(Game, start.actor->OwningScene() != nullptr, "HitBodyShakeInfo::Start: シーンに居ない");
        const NS::CameraManager* cameras = start.actor->OwningScene()->GetCameraManager();
        const std::optional<NS::CameraPose> pose = cameras->ViewPose();
        if (!pose || start.actor->ModelSubObj() == nullptr || start.length <= 0 || !std::isfinite(amplitudePixels))
        {
            return nullptr;
        }
        const NS::Vector3 forward = cameras->ForwardHorizontal();
        const NS::Vector3 right{forward.z, 0.0f, -forward.x};
        const float sign = NS::HasPositiveMagnitude(NS::Dot(HorizontalDirection(start), right)) ? -1.0f : 1.0f;
        const float amplitude = NS::ScreenPixelsToMeters(amplitudePixels, *pose, start.actor->Transform().Position());
        return std::make_unique<ModelItemRun>(*start.actor, std::make_unique<BodyShakeRun>(
            *this, right, amplitude * start.params.scale, start.length, start.params.seed, sign));
    }

    std::unique_ptr<NS::ActionItemRun> HitBodyTremorInfo::Start(const NS::ActionItemStart& start) const
    {
        if (start.actor->ModelSubObj() == nullptr || start.length <= 0)
        {
            return nullptr;
        }
        auto run = std::make_unique<BodyTremorRun>(*this, ContactOffset(start), start.length, start.params.bodyLength);
        run->Scale(start.params.scale);
        return std::make_unique<ModelItemRun>(*start.actor, std::move(run));
    }

    std::unique_ptr<NS::ActionItemRun> HitCameraSinkInfo::Start(const NS::ActionItemStart& start) const
    {
        return StartCamera(*start.actor, CameraSinkModifier::Create(*this, TowardContact(start), start.length));
    }

    std::unique_ptr<NS::ActionItemRun> HitCameraSinkReleaseInfo::Start(const NS::ActionItemStart& start) const
    {
        NS_ASSERT(Game, start.actor->OwningScene() != nullptr, "HitCameraSinkReleaseInfo::Start: シーンに居ない");
        ReleaseCameraSink(*start.actor->OwningScene()->GetCameraManager(), start.actor);
        return nullptr;
    }

    std::unique_ptr<NS::ActionItemRun> HitCameraStrainInfo::Start(const NS::ActionItemStart& start) const
    {
        return StartCamera(*start.actor, CameraStrainModifier::Create(*this, TowardContact(start), start.length));
    }

    std::unique_ptr<NS::ActionItemRun> HitCameraStrainPeakInfo::Start(const NS::ActionItemStart& start) const
    {
        NS_ASSERT(Game, start.actor->OwningScene() != nullptr, "HitCameraStrainPeakInfo::Start: シーンに居ない");
        RushCameraStrainToPeak(*start.actor->OwningScene()->GetCameraManager(), start.actor, start.length);
        return nullptr;
    }

    std::unique_ptr<NS::ActionItemRun> HitCameraStrainReleaseInfo::Start(const NS::ActionItemStart& start) const
    {
        NS_ASSERT(Game, start.actor->OwningScene() != nullptr, "HitCameraStrainReleaseInfo::Start: シーンに居ない");
        ReleaseCameraStrain(*start.actor->OwningScene()->GetCameraManager(), start.actor, *this, start.length);
        return nullptr;
    }

    std::unique_ptr<NS::ActionItemRun> HitZoomRollInfo::Start(const NS::ActionItemStart& start) const
    {
        NS::Vector3 direction = HorizontalDirection(start);
        if (NS::IsNearlyZero(direction.LengthSquared()))
        {
            direction = NS::Vector3::UnitX;
        }
        NS_ASSERT(Game, start.actor->OwningScene() != nullptr, "HitZoomRollInfo::Start: シーンに居ない");
        NS::CameraManager* manager = start.actor->OwningScene()->GetCameraManager();
        if (!StartCameraZoomRoll(*manager, start.actor, *this, direction, start.length))
        {
            return nullptr;
        }
        return std::make_unique<CameraItemRun>(*start.actor, *manager->FindModifierOf<CameraZoomRollModifier>(start.actor));
    }

    std::unique_ptr<NS::ActionItemRun> HitCameraLurchInfo::Start(const NS::ActionItemStart& start) const
    {
        return StartCamera(*start.actor, CameraNudgeModifier::Create(HorizontalDirection(start), distance,
                                                                    start.length, false, 0.0f));
    }

    std::unique_ptr<NS::ActionItemRun> HitCameraAwaySwayInfo::Start(const NS::ActionItemStart& start) const
    {
        return StartCamera(*start.actor, CameraNudgeModifier::Create(-HorizontalDirection(start), distance,
                                                                    start.length, true, minScreenShare));
    }

    std::unique_ptr<NS::ActionItemRun> HitGroundWaveInfo::Start(const NS::ActionItemStart& start) const
    {
        NS_ASSERT(Game, start.actor->OwningScene() != nullptr, "HitGroundWaveInfo::Start: アクターがシーンに居ない");
        if (start.length <= 0)
        {
            return nullptr;
        }
        NS::SceneRenderer* renderer = start.actor->OwningScene()->GetSceneRenderer();
        return std::make_unique<GroundWaveRun>(*renderer, *this,
            start.params.origin.value_or(start.actor->Transform().Position()), start.params.scale);
    }

    std::unique_ptr<NS::ActionItemRun> HitOthersStopInfo::Start(const NS::ActionItemStart& start) const
    {
        if (NS::Scene* scene = start.actor->OwningScene())
        {
            scene->RequestStopScene(start.actor, start.length);
        }
        return nullptr;
    }

    NS_ACTION_ITEM(HitShapeInfo)
    NS_ACTION_ITEM(HitBodyShakeInfo)
    NS_ACTION_ITEM(HitBodyTremorInfo)
    NS_ACTION_ITEM(HitCameraSinkInfo)
    NS_ACTION_ITEM(HitCameraSinkReleaseInfo)
    NS_ACTION_ITEM(HitCameraStrainInfo)
    NS_ACTION_ITEM(HitCameraStrainPeakInfo)
    NS_ACTION_ITEM(HitCameraStrainReleaseInfo)
    NS_ACTION_ITEM(HitZoomRollInfo)
    NS_ACTION_ITEM(HitCameraLurchInfo)
    NS_ACTION_ITEM(HitCameraAwaySwayInfo)
    NS_ACTION_ITEM(HitGroundWaveInfo)
    NS_ACTION_ITEM(HitOthersStopInfo)
}
