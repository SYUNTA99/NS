#include "Game/Scene/GameScene.h"

#include "Game/Camera/FollowCameraActor.h"
#include "Game/Player/PlayerActor.h"
#include "NSlib/Audio/SoundSystem.h"
#include "NSlib/CoreObject/ActorList.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "NSlib/CoreObject/SubObjs/Collider.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/SubObjs/VirtualCamera.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/Core/Windows/Clock.h"

#include <algorithm>
#include <optional>
#include <vector>

namespace GL
{
    namespace Level
    {
        GameScene::GameScene() = default;

        GameScene::~GameScene() = default;

        void GameScene::OnStartPlay()
        {
            if (::PlayerActor* player = FindPlayer(Actors()))
            {
                player->OnCourseStart();
            }
            for (NS::SceneActor* actor : Actors())
            {
                if (FollowCameraActor* camera = NS::Cast<FollowCameraActor>(actor))
                {
                    camera->OnCourseStart();
                }
            }
            RestartCourse();
            // 前のプレイの曲は OnStopPlay で止めたので必ず始まる
            const NS::SceneEnvironment& environment = Environment();
            (void)Music().Start(GetSoundSystem(), environment.music, environment.musicVolume);
            UpdateSoundListener();
        }

        void GameScene::OnStopPlay()
        {
            // 暗転とアクターの入力ロックは、続く組み直しが暗転を取り消し、アクターごと捨てる
            m_sequences.CancelAll();
            m_playerDead = false;
            m_restartDelayFrames = 0;
            m_respawnPending = false;
            m_goalReached = false;
            Music().Stop(GetSoundSystem());
        }

        void GameScene::NotifyPlayerDead(int restartDelayFrames) noexcept
        {
            if (m_playerDead)
            {
                return;
            }
            m_playerDead = true;
            m_restartDelayFrames = std::max(restartDelayFrames, 0);
        }

        bool GameScene::NotifyGoal(float fadeOutSeconds, float fadeInSeconds) noexcept
        {
            if (m_sequences.IsRunning() || m_goalReached)
            {
                return false;
            }
            m_fadeOutSeconds = fadeOutSeconds;
            m_fadeInSeconds = fadeInSeconds;
            m_goalReached = true;
            return true;
        }

        void GameScene::OnSceneUpdate()
        {
            CheckTriggers();

            if (m_sequences.IsRunning())
            {
                m_sequences.Update(NS::OS::FrameTimer::FixedDelta());
            }
            else if (m_goalReached)
            {
                m_sequences.Start(ClearSequence());
            }
            m_goalReached = false;

            if (m_playerDead)
            {
                if (m_restartDelayFrames > 0)
                {
                    --m_restartDelayFrames;
                }
                else
                {
                    m_playerDead = false;
                    m_respawnPending = false;
                    RestartCourse();
                }
            }
            if (m_respawnPending)
            {
                m_respawnPending = false;
                RespawnActors();
            }
        }

        void GameScene::CheckTriggers()
        {
            ::PlayerActor* player = FindPlayer(Actors());
            for (NS::SceneActor* actor : Actors())
            {
                NS::Collider* collider = actor->ColliderSubObj();
                if (collider == nullptr || !collider->IsTrigger())
                {
                    continue;
                }
                if (player == nullptr || !player->IsAppeared() || !actor->IsAppeared())
                {
                    collider->SetOverlapping(false);
                    continue;
                }
                const bool inside =
                    collider->OverlapsCapsule(actor->Transform().WorldMatrix(), player->CharaCtrl().WorldCapsule());
                const bool wasInside = collider->IsOverlapping();
                collider->SetOverlapping(inside);
                if (!inside)
                {
                    continue;
                }
                if (wasInside)
                {
                    actor->OnTriggerStay(player);
                }
                else
                {
                    actor->OnTriggerEnter(player);
                }
            }
        }

        void GameScene::OnSceneVisualUpdate()
        {
            UpdateSoundListener();
        }

        void GameScene::UpdateSoundListener()
        {
            NS::Audio::SoundSystem* sounds = GetSoundSystem();
            ::PlayerActor* player = FindPlayer(Actors());
            if (sounds == nullptr || player == nullptr)
            {
                return;
            }
            NS::Vector3 forward = sounds->Listener().forward;
            NS::Vector3 up = sounds->Listener().up;
            if (const std::optional<NS::CameraPose> view = GetCameraManager()->ViewPose())
            {
                forward = view->target - view->position;
                up = view->up;
            }
            sounds->SetListener(player->Transform().Position(), forward, up);
        }

        void GameScene::RestartCourse()
        {
            CancelStopScene();
            if (::PlayerActor* player = FindPlayer(Actors()))
            {
                player->Restart();
            }
            // 出現位置がトリガーの中でも、次の判定で入った事として呼ぶ
            for (NS::SceneActor* actor : Actors())
            {
                if (NS::Collider* collider = actor->ColliderSubObj())
                {
                    collider->SetOverlapping(false);
                }
            }
        }

        void GameScene::RespawnActors()
        {
            // 自機が始めたシーン停止と、同じフレームに要求したヒットストップは、自機が続けるので残す
            const ::PlayerActor* player = FindPlayer(Actors());
            if (!IsStopSceneMover(player) && !IsStopSceneRequester(player))
            {
                CancelStopScene();
            }
        }

        void GameScene::LockPlayerInput(bool locked)
        {
            if (::PlayerActor* player = FindPlayer(Actors()))
            {
                player->SetInputLocked(locked);
            }
        }

        NS::Coroutine GameScene::ClearSequence()
        {
            LockPlayerInput(true);

            Fade().BeginOut(m_fadeOutSeconds);
            co_await NS::WaitUntil{[this] { return Fade().IsBlack(); }};

            // 全黒の裏でやり直すので、出現位置への瞬間移動が黒に隠れる
            RestartCourse();

            Fade().BeginIn(m_fadeInSeconds);
            co_await NS::WaitUntil{[this] { return !Fade().IsFading(); }};

            LockPlayerInput(false);
        }
    }
}
