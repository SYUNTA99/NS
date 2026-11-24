#include "Game/Level/TackleGhost.h"

#include "Game/Level/BodyShake.h"
#include "Game/PlayerActor.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/Action/ActorActionInfo.h"
#include "NSlib/CoreObject/ClassObjs/Model.h"
#include "NSlib/CoreObject/ClassObjs/Transform.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/System/CameraManager.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace GL
{
    namespace Level
    {
        namespace
        {
            class TackleGhostRun final : public NS::ActionItemRun
            {
            public:
                explicit TackleGhostRun(PlayerActor& player) noexcept
                    : m_player(player), m_runId(player.Ghost()->RunId())
                {
                }

                void Sample(int) override {}

                void Scale(float scale) override
                {
                    TackleGhost& ghost = *m_player.Ghost();
                    if (ghost.RunId() == m_runId)
                    {
                        ghost.ScaleOpacity(scale);
                    }
                }

                void Stop() noexcept override
                {
                    TackleGhost& ghost = *m_player.Ghost();
                    if (ghost.RunId() == m_runId)
                    {
                        ghost.Stop(m_player.ModelClassObj());
                    }
                }

            private:
                PlayerActor& m_player;
                NS::uint32 m_runId;
            };
        }

        NS_ACTION_ITEM(TackleGhostInfo)

        std::unique_ptr<NS::ActionItemRun> TackleGhostInfo::Start(const NS::ActionItemStart& start) const
        {
            auto* player = NS::Cast<PlayerActor>(start.actor);
            if (player == nullptr || player->Ghost() == nullptr || player->ModelClassObj() == nullptr || start.length <= 0)
            {
                return nullptr;
            }
            TackleGhostInfo info = *this;
            info.releaseFrames = std::clamp(info.releaseFrames, 0, start.length - 1);
            info.sideOpacity *= start.params.scale;
            info.releaseOpacity *= start.params.scale;
            if (!player->Ghost()->Start(*player, info, start.length - info.releaseFrames))
            {
                return nullptr;
            }
            player->Ghost()->ShowFirstFrame(*player->ModelClassObj());
            return std::make_unique<TackleGhostRun>(*player);
        }

        bool TackleGhost::Start(const NS::SceneActor& owner, const TackleGhostInfo& info, int holdFrames)
        {
            if (holdFrames <= 0)
            {
                return false;
            }
            NS_ASSERT(Game, owner.OwningScene() != nullptr, "TackleGhost::Start: シーンに居ない");
            const NS::CameraManager* cameras = owner.OwningScene()->GetCameraManager();
            const std::optional<NS::CameraPose> pose = cameras->ViewPose();
            if (!pose.has_value())
            {
                return false;
            }
            const NS::Vector3 forward = cameras->ForwardHorizontal();
            m_axis = NS::Vector3{forward.z, 0.0f, -forward.x};
            m_spreadMeters = NS::ScreenPixelsToMeters(info.spreadPixels, *pose, owner.TransformObj().Position());
            m_runSideOpacity = info.sideOpacity;
            m_stopLength = holdFrames;
            m_releaseFrames = info.releaseFrames;
            m_releaseOpacity = info.releaseOpacity;
            m_frame = 0;
            m_running = true;
            ++m_runId;
            return true;
        }

        void TackleGhost::Stop(NS::Model* model) noexcept
        {
            NS_ASSERT(Game, model != nullptr, "残像の持ち主の Model が渡されていない");
            m_running = false;
            (void)SetSpread(NS::Vector3{});
            (void)SetAfterimageOpacity(0.0f);
            model->SetCopies({}, m_sortPriority);
        }

        void TackleGhost::ScaleOpacity(float scale) noexcept
        {
            m_runSideOpacity *= scale;
            m_releaseOpacity *= scale;
        }

        bool TackleGhost::AdvanceRun(const NS::Model* model, const NS::Matrix& root) noexcept
        {
            (void)SetSpread(m_axis * BodyShakeReach(m_frame, m_stopLength, m_spreadMeters));
            (void)SetSideOpacity(m_runSideOpacity);
            if (m_frame == m_stopLength)
            {
                CaptureAfterimage(model, root);
            }
            const int release = m_frame - m_stopLength - 1;
            if (release < 0 || release >= m_releaseFrames)
            {
                (void)SetAfterimageOpacity(0.0f);
                return release < m_releaseFrames;
            }
            const float left = 1.0f - static_cast<float>(release) / static_cast<float>(m_releaseFrames);
            (void)SetAfterimageOpacity(m_releaseOpacity * left);
            return true;
        }

        bool TackleGhost::SetSpread(const NS::Vector3& spread) noexcept
        {
            if (!NS::IsFinite(spread))
            {
                return false;
            }
            m_spread = spread;
            return true;
        }

        bool TackleGhost::SetSideOpacity(float opacity) noexcept
        {
            if (!std::isfinite(opacity))
            {
                return false;
            }
            m_sideOpacity = std::clamp(opacity, 0.0f, 1.0f);
            return true;
        }

        NS::Matrix TackleGhost::SideWorldMatrix(const NS::Model* model,
                                                const NS::Matrix& root,
                                                float alpha,
                                                float side) const noexcept
        {
            NS_ASSERT(Game, model != nullptr, "残像の元の Model が渡されていない");
            return model->DrawWorldMatrixWithOffset(root, alpha, m_spread * side);
        }

        void TackleGhost::CaptureAfterimage(const NS::Model* model, const NS::Matrix& root) noexcept
        {
            NS_ASSERT(Game, model != nullptr, "残像の元の Model が渡されていない");
            m_afterimageWorld = model->DrawWorldMatrix(root, 1.0f);
        }

        bool TackleGhost::SetAfterimageOpacity(float opacity) noexcept
        {
            if (!std::isfinite(opacity))
            {
                return false;
            }
            m_afterimageOpacity = std::clamp(opacity, 0.0f, 1.0f);
            return true;
        }

        void TackleGhost::Step(const NS::SceneActor* owner, NS::Model* model)
        {
            NS_ASSERT(Game, owner != nullptr, "残像の持ち主が渡されていない");
            NS_ASSERT(Game, model != nullptr, "残像の持ち主の Model が渡されていない");
            if (m_running)
            {
                ++m_frame;
                m_running = AdvanceRun(model, owner->TransformObj().WorldMatrix());
            }
            WriteCopies(*model);
        }

        void TackleGhost::ShowFirstFrame(NS::Model& model)
        {
            // 単体再生で Scene の歩を進める前にも、最初の姿を描けるようにする
            (void)SetSpread(m_axis * BodyShakeReach(1, m_stopLength, m_spreadMeters));
            (void)SetSideOpacity(m_runSideOpacity);
            (void)SetAfterimageOpacity(0.0f);
            WriteCopies(model);
        }

        void TackleGhost::WriteCopies(NS::Model& model) const
        {
            std::vector<NS::ModelDraw> draws;
            if (m_spread.LengthSquared() > 0.0f)
            {
                for (const float side : {1.0f, -1.0f})
                {
                    draws.push_back(
                        NS::ModelDraw{.offset = m_spread * side, .opacity = m_sideOpacity, .sceneValues = false});
                }
            }
            if (m_afterimageOpacity > 0.0f)
            {
                draws.push_back(NS::ModelDraw{.world = m_afterimageWorld,
                                              .opacity = m_afterimageOpacity,
                                              .sceneValues = false,
                                              .objectValues = false});
            }
            model.SetCopies(draws, m_sortPriority);
        }
    } // namespace Level
} // namespace GL
