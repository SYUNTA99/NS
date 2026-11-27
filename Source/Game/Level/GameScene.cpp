#include "Game/Level/GameScene.h"

#include "Game/Level/FollowCameraActor.h"
#include "Game/Level/TriggerActor.h"
#include "Game/PlayerActor.h"
#include "NSlib/Audio/SoundSystem.h"
#include "NSlib/CoreObject/ActorList.h"
#include "NSlib/CoreObject/ClassObjs/CharaCtrl.h"
#include "NSlib/CoreObject/ClassObjs/Transform.h"
#include "NSlib/CoreObject/ClassObjs/VirtualCamera.h"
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
            // 前のプレイの曲は OnStopPlay で止めたので必ず始まる。RestartCourse は曲に触らず、やり直しても曲が続く
            const NS::SceneEnvironment& environment = Environment();
            (void)Music().Start(GetSoundSystem(), environment.music, environment.musicVolume);
            // 最初の歩でアクターが位置から鳴らす音も、今の自機の位置で聞く
            UpdateSoundListener();
        }

        void GameScene::OnStopPlay()
        {
            // 暗転とアクターの入力の止めは、続く組み直し (Scene::ClearWorld) が暗転を取り消し、アクターごと捨てる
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
            // 範囲の判定は物理の後で、同じ歩の下の流れが、範囲から届いたゴールと死の知らせを読む
            CheckTriggers();

            if (m_sequences.IsRunning())
            {
                m_sequences.Tick(NS::OS::FrameTimer::FixedDelta());
            }
            else if (m_goalReached)
            {
                m_sequences.Start(ClearSequence());
            }
            // ゴールは触れ始めに 1 回だけ届く。クリアの流れの最中に届いた物は捨てる
            m_goalReached = false;

            if (m_playerDead)
            {
                if (m_restartDelayFrames > 0)
                {
                    // 死んだ所を映したまま待つ。自機は消えていて、カメラはその位置に残る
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
                TriggerActor* trigger = NS::Cast<TriggerActor>(actor);
                if (trigger == nullptr)
                {
                    continue;
                }
                // 先の範囲が自機を消した時も、ここで止まる。出直した時は入った事として呼ぶ
                if (player == nullptr || !player->IsAppeared() || !trigger->IsAppeared())
                {
                    trigger->ForgetPlayer();
                    continue;
                }
                trigger->CheckPlayer(player, player->CharaCtrl().WorldCapsule());
            }
        }

        void GameScene::OnSceneVisualUpdate()
        {
            // 仮想カメラが進んだ後で、音の Update の前。シーンが止まっている歩でも、聞く向きがカメラに付いていく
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
            // 聞く位置は自機にする。カメラの位置にすると、カメラが引いた時に自機の音が小さくなる
            NS::Vector3 forward = sounds->Listener().forward;
            NS::Vector3 up = sounds->Listener().up;
            // 視点が無い時は、向きを前のままにする
            if (const std::optional<NS::CameraPose> view = GetCameraManager()->ViewPose())
            {
                forward = view->target - view->position;
                up = view->up;
            }
            sounds->SetListener(player->TransformObj().Position(), forward, up);
        }

        void GameScene::RestartCourse()
        {
            // 止めを残すと、戻した自機が止まったまま待つ
            CancelStopScene();
            if (::PlayerActor* player = FindPlayer(Actors()))
            {
                player->Restart();
            }
            // 出現位置が範囲の中でも、次の判定で入った事として呼ぶ
            for (NS::SceneActor* actor : Actors())
            {
                if (TriggerActor* trigger = NS::Cast<TriggerActor>(actor))
                {
                    trigger->ForgetPlayer();
                }
            }
        }

        void GameScene::RespawnActors()
        {
            // 自機が始めた止めと、同じ歩に頼んだ止めは、自機が続けるので残す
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
            // 世界は止めず操作だけ止める。暗転の間も重力とカメラは動いたまま
            LockPlayerInput(true);

            Fade().BeginOut(m_fadeOutSeconds);
            co_await NS::WaitUntil{[this] { return Fade().IsBlack(); }};

            // 全黒の裏でやり直すので、出現位置への瞬間移動が黒に隠れる
            RestartCourse();

            Fade().BeginIn(m_fadeInSeconds);
            co_await NS::WaitUntil{[this] { return !Fade().IsFading(); }};

            LockPlayerInput(false);
        }
    } // namespace Level
} // namespace GL
