#pragma once

#include "NSlib/Core/Coroutine.h"
#include "NSlib/CoreObject/Scene/Scene.h"

#include <memory>

namespace GL
{
    namespace Level
    {
        //! コースを遊ぶシーン。死とゴールに応じてコースをやり直す
        //! クリア時は操作を止め、世界を動かしたまま暗転・再開・明転する。コースの中身は .scene のデータで、
        //! どのコースもこのクラスで立てる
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

            //! 自機が死んだ知らせ。restartDelayFrames フレームの間は死んだ所を映したままにして、その後の OnSceneUpdate で
            //! コースをやり直す。0 なら次の OnSceneUpdate でやり直す。待っている間に届いた 2 回目は捨てる
            //! @param[in] restartDelayFrames やり直すまでのフレーム数。負の値は 0 として読む
            void NotifyPlayerDead(int restartDelayFrames) noexcept;

            //! 次の OnSceneUpdate で RespawnActors を行う。自機の出し直しの押しが頼む
            void RequestRespawnActors() noexcept { m_respawnPending = true; }

            //! @brief 次の OnSceneUpdate でクリア演出を始める。演出中と、もう受けた後は無視する
            //! @return 今の呼び出しで受けたか。ゴールに触れている間は毎フレーム届くので、true は触れ始めの 1 回だけ
            [[nodiscard]] bool NotifyGoal(float fadeOutSeconds, float fadeInSeconds) noexcept;

            [[nodiscard]] bool IsClearing() const noexcept { return m_sequences.IsRunning(); }

            //! コースを最初からやり直す。シーンの止めを取り消し、自機を StartPlay の時に控えた位置と最初の状態へ戻す
            void RestartCourse();

            //! 自機でないアクターが始めたシーンの止めを取り消す。自機の位置と状態は変えない
            //! 自機以外に開始の時の姿へ戻るアクターは無い (計画 R08-11-20-21 の D-24)
            void RespawnActors();

            //! 当たりの画面の演出 (歪みの輪・床の波)。当たりの反応の項目が頼む

        protected:
            //! 自機に今の位置を控えさせ、追従カメラを初期の向きへ戻し、RestartCourse と同じ処理で始める。
            //! 続けてシーンの設定の曲を鳴らし始める
            void OnStartPlay() override;

            //! 組み直す前に、知らせ・クリアの流れ・曲を戻す
            void OnStopPlay() override;

            //! 自機が範囲の当たり判定内に入ったかを見て範囲の関数を呼び、続けて知らせを受けた分だけ流れを進める
            void OnSceneUpdate() override;

            //! 当たりの画面の演出を 1 フレーム進め、音を聞く点を今の自機とカメラに合わせる。シーンが止まっている歩でも進む
            void OnSceneVisualUpdate() override;

            //! 当たりの画面の演出を全部消す。前の世界のアクターが頼んだ輪と波を次の世界へ持ち越さない

        private:
            [[nodiscard]] NS::Coroutine ClearSequence();

            //! 当たり判定がトリガーのアクターごとに、自機の体が当たり判定内に入ったかを見て、Collider の通知
            //! onTriggerEnter か onTriggerStay を呼ぶ。1 つ呼ぶたびに、自機がまだ出ているかを確かめ直す。
            //! 自機かアクターが出ていない間は、当たり判定に中に居た事を忘れさせる
            void CheckTriggers();

            //! 自機が居れば、自機の操作を止めるか戻す
            void LockPlayerInput(bool locked);

            //! 位置から鳴らす音を聞く点を、位置は自機、向きはカメラの視点にする。OnStartPlay と OnSceneVisualUpdate が呼ぶ。
            //! 自機が居ない歩と、音の装置を受け取っていないシーンでは何もしない
            void UpdateSoundListener();

            float m_fadeOutSeconds = 0.0f;
            float m_fadeInSeconds = 0.0f;

            NS::CoroutineRunner m_sequences; // クリアの流れ
            bool m_playerDead = false;       // 自機が死んで、やり直しを待っているか
            int m_restartDelayFrames = 0;    // やり直すまでに残っているフレーム数
            bool m_respawnPending = false;
            bool m_goalReached = false; // 次の OnSceneUpdate でクリアの流れを始めるか
        };

        //! actor が入っている GameScene の当たりの画面の演出。actor が GameScene に入っていなければ nullptr
    } // namespace Level
} // namespace GL
