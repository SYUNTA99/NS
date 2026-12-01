#pragma once

#include "NSlib/Core/Coroutine.h"
#include "NSlib/CoreObject/Scene/Scene.h"

#include <memory>

namespace GL
{
    namespace Level
    {
        class GameScene final : public NS::Scene
        {
        public:
            GameScene();
            ~GameScene() override;

            GameScene(const GameScene&) = delete;
            GameScene& operator=(const GameScene&) = delete;
            GameScene(GameScene&&) = delete;
            GameScene& operator=(GameScene&&) = delete;

            //! NS::SceneCast が GameScene を見分けるタグ
            [[nodiscard]] static const void* StaticKind() noexcept
            {
                static const char tag = 0;
                return &tag;
            }
            [[nodiscard]] const void* Kind() const noexcept override { return StaticKind(); }

            void NotifyPlayerDead(int restartDelayFrames) noexcept;

            void RequestRespawnActors() noexcept { m_respawnPending = true; }

            [[nodiscard]] bool NotifyGoal(float fadeOutSeconds, float fadeInSeconds) noexcept;

            [[nodiscard]] bool IsClearing() const noexcept { return m_sequences.IsRunning(); }

            void RestartCourse();

            void RespawnActors();


        protected:
            void OnStartPlay() override;

            void OnStopPlay() override;

            void OnSceneUpdate() override;

            void OnSceneVisualUpdate() override;


        private:
            [[nodiscard]] NS::Coroutine ClearSequence();

            void CheckTriggers();

            void LockPlayerInput(bool locked);

            void UpdateSoundListener();

            float m_fadeOutSeconds = 0.0f;
            float m_fadeInSeconds = 0.0f;

            NS::CoroutineRunner m_sequences;
            bool m_playerDead = false;
            int m_restartDelayFrames = 0;
            bool m_respawnPending = false;
            bool m_goalReached = false;
        };

        //! actor が入っている GameScene の当たりの画面の演出
    }
}
