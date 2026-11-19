#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Message/Message.h"
#include "NSlib/CoreObject/ActorJson.h"

#include "NSlib/Core/Types.h"
#include <optional>
#include <string>
#include <string_view>

namespace NS
{
    class SceneActor;
    class HitSensor;
    struct HitOwnerInfo;
} // namespace NS

// コースの仕掛けと GameScene がやり取りする知らせ。型ごとに送る関数を置き、受け手は NS::IsMsg・NS::MsgCast で調べる
// 受け手が応じたかは送る関数の戻り値で分かる

namespace GL
{
    namespace Level
    {
        //! 受け手を即死させる知らせ。落下死の範囲がプレイヤーの体へ送る
        //! 死んでからやり直すまでのフレーム数を運ぶ。ゴールの知らせが暗転の秒を運ぶのと同じく、長さは送る範囲が持つ
        class MsgInstantDeath final : public NS::Message
        {
            NS_MESSAGE(MsgInstantDeath)

        public:
            explicit MsgInstantDeath(int restartDelayFrames) noexcept : m_restartDelayFrames(restartDelayFrames) {}
            //! 死んだ所を見せておくフレーム数。0 なら死んだフレームにやり直す
            [[nodiscard]] int RestartDelayFrames() const noexcept { return m_restartDelayFrames; }

        private:
            int m_restartDelayFrames;
        };
        bool SendMsgInstantDeath(NS::HitSensor* receiver, NS::HitSensor* sender, int restartDelayFrames);
        //! ゴールに着いた知らせ。ゴールの範囲がプレイヤーの体へ送る
        class MsgGoal final : public NS::Message
        {
            NS_MESSAGE(MsgGoal)

        public:
            MsgGoal(float fadeOutSeconds, float fadeInSeconds) noexcept
                : m_fadeOutSeconds(fadeOutSeconds), m_fadeInSeconds(fadeInSeconds)
            {}
            [[nodiscard]] float FadeOutSeconds() const noexcept { return m_fadeOutSeconds; }
            [[nodiscard]] float FadeInSeconds() const noexcept { return m_fadeInSeconds; }

        private:
            float m_fadeOutSeconds;
            float m_fadeInSeconds;
        };
        bool SendMsgGoal(NS::HitSensor* receiver, NS::HitSensor* sender, float fadeOutSeconds, float fadeInSeconds);
        //! コースが始まった知らせ。GameScene がやり直しの前に全てのアクターへ 1 回送る
        //! 受け手は今の姿をやり直しの戻り先として控える。配置のデータは読み直さない。
        //! 追従カメラは今の初期の向きへ戻る
        class MsgCourseStart final : public NS::Message
        {
            NS_MESSAGE(MsgCourseStart)
        };
        bool SendMsgCourseStart(NS::SceneActor* receiver);
        //! コースを最初からやり直す知らせ。GameScene が全てのアクターへ送る
        //! 受け手は MsgCourseStart で控えた姿へ戻る。控えの無い物は応じなくてよい
        class MsgCourseRestart final : public NS::Message
        {
            NS_MESSAGE(MsgCourseRestart)
        };
        bool SendMsgCourseRestart(NS::SceneActor* receiver);
        //! 操作を止めるか戻す知らせ。GameScene がクリアの演出の間だけプレイヤーの操作を止める
        //! 世界は止めない。止めている間も重力とカメラは動いたまま。
        //! 受け手は入力を中立にする
        class MsgInputLock final : public NS::Message
        {
            NS_MESSAGE(MsgInputLock)

        public:
            explicit MsgInputLock(bool locked) noexcept : m_locked(locked) {}

            [[nodiscard]] bool Locked() const noexcept { return m_locked; }

        private:
            bool m_locked = false;
        };
        bool SendMsgInputLock(NS::SceneActor* receiver, bool locked);

        //! 持ち主へ渡す項目の値。.actor に書き忘れた値は WARN を出して fallback を使う
        [[nodiscard]] float HitOwnerValue(const NS::HitOwnerInfo& item, std::string_view name, float fallback);

        //! 持ち主へ渡す項目の値をフレーム数として読む。小数は 0 の側へ切り捨てる
        //! 書き忘れた値と、非数・無限・負・int に入らない値は WARN を出して fallback を使う
        [[nodiscard]] int HitOwnerFrames(const NS::HitOwnerInfo& item, std::string_view name, int fallback);
    } // namespace Level
} // namespace GL
