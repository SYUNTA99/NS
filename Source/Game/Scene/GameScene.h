#pragma once

#include "Game/Scene/CourseRecord.h"
#include "NSlib/Core/Coroutine.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/Gfx/Render/ScreenFade.h"

#include <memory>
#include <string>

class PlayerActor;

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

    //! resultScene は暗転が黒になった時に Game へ頼むシーンの名前。shape は暗転の形で、リザルトも同じ形で明ける
    [[nodiscard]] bool NotifyGoal(float fadeOutSeconds,
                                  float fadeInSeconds,
                                  std::string resultScene,
                                  const NS::Gfx::FadeShape& shape = NS::Gfx::FadeShape{}) noexcept;

    [[nodiscard]] bool IsClearing() const noexcept { return m_sequences.IsRunning(); }

    //! プレイを始めてから数えている経過時間とミスの回数
    [[nodiscard]] CourseRecord CurrentRecord() const noexcept { return m_record; }

    void RestartCourse();

    void RespawnActors();


protected:
    void OnStartPlay() override;

    void OnStopPlay() override;

    void OnSceneUpdate() override;

    void OnSceneVisualUpdate() override;


private:
    [[nodiscard]] NS::Coroutine ClearSequence();

    //! 記録を Game へ書き、リザルトのシーンを頼む。Game が無いか予約を受けない時は false
    [[nodiscard]] bool RequestResultScene();

    //! player はシーンの自機。居なければ nullptr で、トリガーは全部外に居る事にする
    void CheckTriggers(::PlayerActor* player);

    void LockPlayerInput(bool locked);

    void UpdateSoundListener();

    float m_fadeOutSeconds = 0.0f;
    float m_fadeInSeconds = 0.0f;
    std::string m_resultScene;
    NS::Gfx::FadeShape m_fadeShape;

    NS::CoroutineRunner m_sequences;
    bool m_playerDead = false;
    int m_restartDelayFrames = 0;
    bool m_respawnPending = false;
    bool m_goalReached = false;
    //! ゴールを受けてから、暗転の手順がコースをやり直すまで真。この間の死はやり直しが生き返らせるので受けない
    bool m_clearRestartPending = false;
    //! 経過時間を数えた固定フレーム数。秒を足していくと丸めの誤差が溜まるので、整数で数えて秒は毎回掛け算で出す
    int m_courseFrames = 0;
    CourseRecord m_record;
};

//! actor が入っている GameScene の当たりの画面の演出
