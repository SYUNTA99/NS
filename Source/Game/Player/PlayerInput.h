#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/Windows/InputReader.h"
#include "NSlib/CoreObject/Object.h"

#include <optional>

namespace NS
{
    class IGetCamera;
} // namespace NS

namespace GL::Player
{

    //! 機器の入力をカメラ相対の移動方向と操作状態へ変換する部品
    //! 操作ロック中は中立値を保持する
    class PlayerInput : public NS::Object
    {
    public:
        struct FrameInput
        {
            float forward = 0.0f;
            bool jumpPressed = false;
            bool jumpHeld = false;
            bool slamHeld = false;
        };

        //! 次の固定ステップ 1 回だけ、デバイスの代わりに指定入力を使う
        void SetNextFrameInput(FrameInput input) noexcept { m_nextFrameInput = input; }

        //! 水平の基準方向から入力用の行列を作り直す。シーンにカメラがあれば更新時に上書きし、未指定なら +Z
        //! 書いた後の世界の向きは、次に SetStick か Update でスティックを書いた時に決まる
        void SetCameraForward(const NS::Vector3& cameraForwardHorizontal) noexcept;
        //! 真の間、Update はカメラの向きを読み直さず、今の入力用の行列のままスティックを世界へ回す
        //! カメラが回っている間も、倒したままのスティックの世界の向きを変えたくない時に使う
        void SetCameraForwardHeld(bool held) noexcept { m_cameraForwardHeld = held; }

        //! カメラで回す前のスティックを直接書く。長さが 1 を超えたら向きを保って 1 に縮め、
        //! 入力用の行列で回した世界の向きと、長さを速度スケールとして書く
        void SetStick(float right, float forward) noexcept;
        //! 跳びの押した瞬間を立てる。ConsumePressed が下ろす
        void SetJumpPressed() noexcept { m_jumpPressed = true; }
        //! 掴まりの手放しの押した瞬間を立てる。ConsumePressed が下ろす
        void SetReleaseLedgePressed() noexcept { m_releaseLedgePressed = true; }
        void SetJumpHeld(bool held) noexcept { m_jumpHeld = held; }
        //! 跳びと掴まりの手放しの押した瞬間と、突進の押しの控えと、出し直しの押しを下ろす
        void ConsumePressed() noexcept;
        //! 移動・掴まり・跳びの入力を全て 0 と false に戻し、まだ読んでいない機器の押しも捨てる
        void ResetMovementInput() noexcept;
        //! 前に Update で読んでから後の機器の押しを、読まずに捨てる。読み取った値は残す
        //! 入力の止めを解く時に呼ぶ。止めている間の押しを、解いた後へ渡さない
        void DiscardUnreadPresses() noexcept { m_reader.Discard(); }
        //! 突進のボタンの押しを書く。試しが機器を通さずに押しを入れる時に使い、操作の停止は見ない
        void SetSlamHeld(bool held) noexcept { m_slamHeld = held; }
        //! 入力を中立へ戻し、解除まで機器からの操作を無視する。直接値を設定する関数には影響しない
        void SetLocked(bool locked) noexcept;
        [[nodiscard]] bool IsLocked() const noexcept { return m_locked; }

        // 読み取った値は自分で持つ。渡し先の型を include できない場所からも引ける
        //! 直近のフレームの世界座標系での目標移動方向。長さは入力の強さのまま
        [[nodiscard]] NS::Vector3 DesiredDirection() const noexcept { return m_desiredDir; }
        //! 直近のフレームの目標速度スケール。入力の大きさで 0..1
        [[nodiscard]] float DesiredSpeedScale() const noexcept { return m_desiredSpeedScale; }
        //! カメラで回す前のスティック。長さは 1 以下
        [[nodiscard]] float StickRight() const noexcept { return m_stickRight; }
        [[nodiscard]] float StickForward() const noexcept { return m_stickForward; }
        //! スティックを世界へ回す入力用の行列。行は順にカメラの水平の右・真上・水平の前で、
        //! (右, 0, 前) を NS::Vector3::TransformNormal で回すと世界の向きになる
        [[nodiscard]] const NS::Matrix& InputMatrix() const noexcept { return m_inputMatrix; }
        [[nodiscard]] bool JumpPressed() const noexcept { return m_jumpPressed; }
        [[nodiscard]] bool JumpHeld() const noexcept { return m_jumpHeld; }
        [[nodiscard]] bool ReleaseLedgePressed() const noexcept { return m_releaseLedgePressed; }
        //! 突進のボタン (マウス左かゲームパッドの X) を押している場合 true、それ以外の場合は false
        [[nodiscard]] bool SlamHeld() const noexcept { return m_slamHeld; }
        //! 自機以外のアクターを開始時の姿へ戻すボタン (R かゲームパッドの Back) を押した場合 true、それ以外の場合は false
        [[nodiscard]] bool RespawnPressed() const noexcept { return m_respawnPressed; }

        //! キーボードとゲームパッドから今の入力を読み、camera のシーンのカメラから水平の前を取る
        //! 押した瞬間 (跳び・突進・手放し) は、前に呼んだ時から後の押しを読む。描くフレームと固定フレームの数が
        //! 揃わないので、読む間に押して放した分を落とさない
        void Update(const NS::IGetCamera* camera);

        // 入力を渡すだけで保存する調整値は無い。型名だけ登録する
        NS_REFLECT_NONE(PlayerInput, NS::Object)

    private:
        NS::Matrix m_inputMatrix = NS::Matrix::Identity; // 単位行列は、カメラの水平の前が +Z の時の行列
        bool m_cameraForwardHeld = false;        // Update が m_inputMatrix を作り直さない間か。保存しない

        // 直近に稼働したフレームで読み取った値。稼働していない間は書き換わらず、止めの間は中立を書く
        NS::Vector3 m_desiredDir{0.0f, 0.0f, 0.0f}; // 世界座標系の目標移動方向
        float m_desiredSpeedScale = 0.0f;
        float m_stickRight = 0.0f;
        float m_stickForward = 0.0f;
        bool m_jumpPressed = false;
        bool m_jumpHeld = false;
        bool m_releaseLedgePressed = false;
        bool m_slamHeld = false;
        bool m_slamSeen = false; // ConsumePressed の後に突進を押したか
        bool m_respawnPressed = false;
        bool m_locked = false; // 操作の停止中か。保存しない
        std::optional<FrameInput> m_nextFrameInput;
        NS::OS::InputReader m_reader;
    };
} // namespace GL::Player
