#pragma once

#include "Game/Level/Health.h"
#include "Game/Level/SensorKinds.h"
#include "Game/Level/TackleGhost.h"
#include "Game/Player/PlayerStatus.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/Sphere.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/StateMachineOf.h"

#include "NSlib/Core/Types.h"
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    class Body;
    class CharaCtrl;
    class ActorList;
    struct ActionPlayParams;
} // namespace NS

namespace GL
{
    namespace Player
    {
        class PlayerInput;
        class PlayerParams;
        class PlayerAppearance;
        class ReboundParticles;
        struct TerrainImpactItem;
        struct ReboundFlightItem;
        struct DashTrailItem;
    } // namespace Player
} // namespace GL

namespace GL
{
    namespace Level
    {
        class ReboundPreview;
        class ThirdPersonFollow;
    } // namespace Level
} // namespace GL

//! 固定の部品を OnInit で組むプレイヤー
//! 死とゴールは持ち主の GameScene に通知する
class PlayerActor : public NS::SceneActor
{
public:
    PlayerActor() noexcept;
    ~PlayerActor() override;

    NS_REFLECT_DECLARE()
    // =========================================================================
    // コンポーネント・基本情報の参照
    // =========================================================================
    [[nodiscard]] NS::StateMachineOf<PlayerActor>& States() noexcept { return *m_states; }
    [[nodiscard]] const NS::StateMachineOf<PlayerActor>& States() const noexcept { return *m_states; }
    [[nodiscard]] GL::Player::PlayerInput& Input() noexcept { return *m_input; }
    [[nodiscard]] const GL::Player::PlayerInput& Input() const noexcept { return *m_input; }
    [[nodiscard]] NS::Body& Body() noexcept { return *m_body; }
    [[nodiscard]] const NS::Body& Body() const noexcept { return *m_body; }
    [[nodiscard]] NS::CharaCtrl& CharaCtrl() noexcept { return *m_charaCtrl; }
    [[nodiscard]] const NS::CharaCtrl& CharaCtrl() const noexcept { return *m_charaCtrl; }
    [[nodiscard]] GL::Player::PlayerParams& Params() noexcept { return *m_params; }
    [[nodiscard]] const GL::Player::PlayerParams& Params() const noexcept { return *m_params; }
    [[nodiscard]] bool IsLandingCueAllowed() const noexcept { return m_landingCue.IsAllowed(); }
    // =========================================================================
    // 当たり・演出サブシステムの参照
    // =========================================================================
    [[nodiscard]] GL::Player::PlayerAppearance& Appearance() noexcept { return *m_appearance; }
    [[nodiscard]] GL::Level::ReboundPreview& ReboundIndicator() noexcept { return *m_reboundPreview; }
    //! エアダッシュの残像の部品。OnInit で作り、写しは自機の Model に書く
    [[nodiscard]] GL::Level::TackleGhost* Ghost() noexcept { return m_ghost.get(); }
    [[nodiscard]] const GL::Level::TackleGhost* Ghost() const noexcept { return m_ghost.get(); }

    // =========================================================================
    // 更新・アニメーション・移動入力・ジャンプ状態
    // =========================================================================
    using NS::SceneActor::Update;
    //! 機器を読まずに slamHeld (エアダッシュのボタンの押し) を差し込み、1 固定ステップ進める。ほかの入力は部品の Set〜
    //! で書いた値のまま
    void Update(bool slamHeld);
    //! 状態と水平の速さから動きの動作を選んで名前で始め、歩きと走りの再生速度を同居する Animation へ渡す
    //! 跳ぶ動作 Jump は選ばない。跳んだ所 (LaunchJump) で始める
    void UpdateAnimation();
    void OnEndPlay() override;

    [[nodiscard]] int JumpsRemaining() const noexcept { return m_jumpsRemaining; }
    //! コヨーテ猶予の残りのフレーム数。0 以下なら宙からは跳べない
    [[nodiscard]] int CoyoteRemaining() const noexcept { return m_coyoteTimer; }
    //! 走行速度を最高速度として返す (m/s、下限 0)
    [[nodiscard]] float MaxSpeed() const noexcept;
    [[nodiscard]] float RunSpeed() const noexcept;
    //! 先に根を出現位置へ置いて呼ぶ。根は動かさず、移動・命中・丸まり・描画倍率を初期状態へ戻す
    void ResetState() noexcept;
    //! 着地でジャンプ回数を戻し、接地中はコヨーテ猶予とエアダッシュの回数を戻す
    void SyncGroundState() noexcept;

    // =========================================================================
    // 反動・エアダッシュ・丸まりの状態と操作
    // =========================================================================
    [[nodiscard]] bool IsAirDashing() const noexcept;
    [[nodiscard]] bool IsDashRebounding() const noexcept;
    [[nodiscard]] const GL::Player::AirDashStatus& AirDash() const noexcept { return m_airDash; }
    //! ダッシュの速さを控え、エアダッシュの動作 ("AirDash") を今の状態に結んで始める
    //! 動作が無くてもダッシュは続く (WARN だけを出す)
    void StartAirDashAction() noexcept;
    //! @brief 水平は向き × 控えたダッシュの速さ、縦は今の縦の速度に欄「エアダッシュの重力」を足した値を身体に書く
    //! @param[in] dt 状態の歩の時間 (秒)。接地している歩は縦を 0 にする
    void KeepAirDashSpeed(float dt) noexcept;
    //! 当たらずに終わったエアダッシュの勢いを残す。水平だけを欄の残る速さへ落とし、縦の速度は保つ
    void KeepAirDashExitSpeed() noexcept;
    //! エアダッシュの状態で、PlayerParams のエアダッシュのフレーム数の歩を進めた場合 true
    [[nodiscard]] bool IsAirDashOver() const noexcept;
    //! 接地していれば歩きへ、空中なら落下へ移す
    void ChangeToWalkOrFall() noexcept;
    //! 地形の反動の 1 フレームを進める
    void UpdateDashRebound(float dt) noexcept;
    //! 出ていて、当たりの止めの外か
    [[nodiscard]] bool CanMoveBody() const noexcept;
    //! 丸まっているか (当たりを球にしている間は true)
    [[nodiscard]] bool IsCurled() const noexcept;
    [[nodiscard]] GL::Player::PlayerMotion Motion() const noexcept;

    // =========================================================================
    // 物理挙動・速度制御（重力・加速・減速・ジャンプ）
    // =========================================================================
    //! 先行入力とコヨーテ猶予のタイマーを 1 フレーム進める
    void TickTimers() noexcept;
    //! 入力の向きへ加速する。加速の上限は MaxSpeed × 倒し具合で、歩き速度を下回らない
    void AccelerateToInputDirection(float dt) noexcept;
    //! ダッシュと反動の後の落下で、空中の操作が戻る経過を 1 フレーム進める
    void AdvanceAirControlReturn() noexcept;
    //! 次の落下の空中の操作を 0 から戻し直す
    void StartAirControlReturn() noexcept;
    void ApplyFriction(float dt) noexcept;
    void ApplyBrake(float dt) noexcept;
    //! 接地かコヨーテ猶予の内で押されていれば跳ぶ
    void Jump(float dt) noexcept;
    //! 上昇中にボタンを離したフレームだけ縦速度を縮める
    void CutJumpRelease() noexcept;
    //! 上昇と下降で非対称な重力を当てる (頂点の近くは弱める)
    void Gravity(float dt) noexcept;

    // =========================================================================
    // 崖掴まり・よじ登り
    // =========================================================================
    //! 縁を掴めるか試す。掴んだら true (呼び出し側は即 return する)
    [[nodiscard]] bool LedgeGrab() noexcept;
    //! 掴んでいる縁を取り直して位置を合わせ直す。縁を失ったら手を放して false を返す (呼び出し側は即 return する)
    [[nodiscard]] bool HoldLedge() noexcept;
    //! 掴まりからジャンプの初速を与えて落下へ移る。ジャンプしたら true (呼び出し側は即 return する)
    [[nodiscard]] bool LedgeJump() noexcept;
    //! 左右入力で縁に沿って動く。続いていない方向へは動かない
    void Shimmy(float dt) noexcept;
    //! よじ登りを始め、登りの状態へ移る
    void ClimbLedge() noexcept;
    void UpdateLedgeClimb() noexcept;
    //! 手を放し、その場から落下させる
    void DropLedge() noexcept;

    // =========================================================================
    // 丸まり
    // =========================================================================
    //! 丸まりを入れるか解く。丸まると当たりを球にして根を立ち姿の半長ぶん下げ、解くと立ち姿へ戻して上げる
    //! 縁に掴まっている間とよじ登っている間の true は受けない
    void SetCurled(bool curled) noexcept;

    // =========================================================================
    // カメラ追従・コース進行・体力
    // =========================================================================
    //! 接地・速度・見る高さのずれ・反動の状態を、追従カメラへ書く
    void WriteFollowState(GL::Level::ThirdPersonFollow* vcam) const;

    void InitAfterPlacement() override;

    //! OnCourseStart の時の位置へ戻り、動きと命を最初の状態へ戻す (コース開始前は位置を動かさない)
    void Restart() noexcept;

    //! コースの始めの位置として今の位置を控える。GameScene がプレイの始めに呼ぶ
    void OnCourseStart() noexcept;

    //! 即死の範囲に入った。死んで、restartDelayFrames フレーム後のやり直しを GameScene へ頼む
    //! 死ぬ時の音とエフェクトは、呼んだ範囲が出す
    void OnInstantDeath(int restartDelayFrames);

    //! ゴールに触れた。GameScene がクリアを受けた最初の 1 回だけ、ゴールの演出を始める
    void OnGoal(float fadeOutSeconds, float fadeInSeconds);

    //! 操作を止めるか戻す。GameScene がクリアの暗転の間だけ止める
    void SetInputLocked(bool locked) noexcept;

    //! 命を amount 削る (下限 0)
    void ApplyDamage(int amount) noexcept;

    //! 命を 0 にして世界から消える
    void Die() noexcept;

    //! 調整値の「体力」を読み直して命を満タンへ戻す
    void ResetHealth() noexcept;

    [[nodiscard]] bool IsDead() const noexcept;
    [[nodiscard]] int Health() const noexcept;

protected:
    // =========================================================================
    // シーンのステップ
    // =========================================================================
    void OnInit() override;
    void OnAssetsLoaded() override;
    //! 1 固定フレームの順: 動作と音を進める → 入力を読んで決める → 状態機械と仕上げ → 体を動かす →
    //! 当たりとエフェクトを体へそろえる → 見た目 → 止めの残りを減らす
    void OnFixedUpdate() override;

private:
    //! 入力を読み、このフレームの押しと反動の選びを決め、状態機械を進める支度をする。OnFixedUpdate の初めに 1 回
    //! @return 状態機械を進める支度をしたか。止めの間と体を動かせないフレームは false
    [[nodiscard]] bool ReadInputAndDecide();
    //! 動かした後の姿勢から、残像・アニメーション・見た目・演出を更新する。OnFixedUpdate の終わり近くに 1 回
    void UpdateVisuals();

    [[nodiscard]] NS::SensorVolume BodySensorVolume(const NS::Matrix& rootWorld) const noexcept;

    // =========================================================================
    // 内部ヘルパー：移動・エアダッシュ・地形反動
    // =========================================================================
    void MoveBody(float dt) noexcept;
    //! 押せばエアダッシュを出せる状態か。残りの回数と今の状態だけを見て、押しは見ない
    [[nodiscard]] bool AcceptsAirDash() const noexcept;
    [[nodiscard]] bool CanStartAirDash() const noexcept;
    //! 今押した時にエアダッシュが出る水平の向き。スティックが動いている最中なら最後に止まっていた向き、
    //! 止まっていれば今入力している向き、入力していなければ向いている向きかカメラの前
    [[nodiscard]] NS::Vector3 AirDashStartDirection() const noexcept;
    [[nodiscard]] bool BeginAirDash() noexcept;
#if !defined(NS_SHIPPING)
    //! @brief UpdateVisuals から毎フレーム呼ぶ。エアダッシュを出せる間とエアダッシュの間に、進む先の地形に当たる点から
    //! 反動の矢印を出す。進む向きは、出す前は AirDashStartDirection、出した後は自機の速度の向き。出荷では描かない
    void UpdateReboundPreview();
#endif
    [[nodiscard]] float AirDashSpeed() const noexcept;
    // 今のエアダッシュの残りの歩の数。移る予約の間 (状態の歩の数が uint32 の最大) と状態機械が無い時は値なし
    [[nodiscard]] std::optional<int> AirDashStepsLeft() const noexcept;
    //! 宙にいて、速度の下向きの割合が欄「落ちたエアダッシュが床で反動になる当て方の下限」以上なら true
    [[nodiscard]] bool IsAirDashFallingDeep() const noexcept;
    void TryBeginTerrainRebound() noexcept;
    //! @brief 遮った面 normal で反動を始める
    //! 返る向き assigned へ当てた速さで返し、欄「反動の止めの最短のフレーム数」だけ止める
    //! @details 入力補正はここでは掛けない。止めが明けたフレームに ChooseReboundAtRelease が掛ける
    //! @param[in] assigned 入力補正を掛ける前の返る向き。単位の長さ
    //! @param[in] baseSpeed 返る速さ (m/s)
    //! エアダッシュならダッシュの速さに地形の反動の倍率を掛けた値、反動の続きなら今の速さ
    void BeginTerrainRebound(const NS::Vector3& incoming,
                             const NS::Vector3& normal,
                             const NS::Vector3& assigned,
                             float baseSpeed) noexcept;
    //! @brief 深く落ちたエアダッシュが歩ける面 normal に当たった時の、入力補正を掛ける前の返る向き
    //! @details ダッシュの向きを面に沿わせた向きから、面の法線の側へ欄「床の反動で飛び出す角度」だけ起こす
    //! @param[out] outDirection 返る向き。単位の長さ。失敗した場合は書き換えない
    //! @return ダッシュの向きが面の法線と平行で、面に沿う向きを作れない場合 false、それ以外の場合は true
    [[nodiscard]] bool FloorReboundDirection(const NS::Vector3& normal, NS::Vector3& outDirection) const noexcept;
    //! @brief 入力補正を掛ける前の返る向き。欄「反動の向きを反射から決める」が真なら物理の反射、偽なら表へ割り当てた向き
    //! @details 物理の反射は SnapReboundToTable で表の向きへそろえる。当て方やカメラの少しのずれを返る向きに出さない
    //! @param[out] outDirection 返る向き。単位の長さ。失敗した場合は書き換えない
    //! @return 面から離れる向きを作れない場合 false、それ以外の場合は true
    [[nodiscard]] bool ReboundBaseDirection(const NS::Vector3& incoming,
                                            const NS::Vector3& normal,
                                            NS::Vector3& outDirection) const noexcept;
    //! @brief 返る向き base を、今のスティックの向きへ欄「入力で反動を曲げる強さ」で曲げた向き。反射から決める時に使う
    //! @details スティックはカメラの水平の右と前で読み、欄「反動の入力を読む向きの数」の向きへそろえる。
    //! 世界の向きにした入力は SnapInputToTable で表の向きへそろえる。入力が欄「スティック遊び」より小さければ base のまま
    [[nodiscard]] NS::Vector3 BendReboundByStick(const NS::Vector3& base, const NS::Vector3& normal) const noexcept;
    //! 世界の向きにした単位の入力 input を、SnapReboundToTable と同じ 2 つの欄で、表の一番近い向きへそろえる。
    //! カメラの少しのずれを、曲げる先に出さない
    [[nodiscard]] NS::Vector3 SnapInputToTable(const NS::Vector3& input) const noexcept;
    //! 単位の向き direction を、欄「反動を表の向きへそろえる角度」と「反動を表の向きへ寄せ始める角度」で、表の一番近い向きへそろえる
    [[nodiscard]] NS::Vector3 SnapReboundToTable(const NS::Vector3& direction, const NS::Vector3& normal) const noexcept;
    //! @brief UpdateDashRebound から、反動のフレーム数を進めた直後に毎フレーム呼ぶ。速さを保ったまま、速度を最後の反動の
    //! 返る向きから選んだ向きへ回す
    //! @details 反射から決める時は、欄「反動を入力の向きへ曲げ終えるフレーム数」(操作なしの段のフレーム数まで)
    //! を掛けて回す。 表から選ぶ時とフレーム数が 0 の時は、止めが明けたフレームに選んだ向きへ向く
    void TurnReboundTowardChosen() noexcept;
    //! @brief ReadInputAndDecide から毎フレーム、ExtendReboundStop
    //! より前に呼ぶ。前の歩から左スティックが欄「スティックが動いているとみなす変化」より
    //! 動いたかを控え、止まっている歩ではその水平の向きを控える
    void ObserveStick() noexcept;
    //! @brief ReadInputAndDecide
    //! から毎フレーム呼ぶ。反動の止めの間に左スティックが動いていたら、欄「反動の止めの上限のフレーム数」まで止めを 1
    //! フレーム延ばす
    void ExtendReboundStop() noexcept;
    //! @brief ReadInputAndDecide から毎フレーム呼ぶ。反動の向きを選んだ後、左スティックを倒している間だけ、
    //! 入力の部品にカメラの向きを保たせる
    //! @details 横へ返るとカメラが返る向きへ回る。回っている間に倒したままのスティックの世界の向きが変わると、
    //! 補正の段で曲がる先が動く。保つのは反動の向きを選んだ後から、反動の状態を出るまで
    void HoldCameraForwardWhileReboundStickIsTilted() noexcept;
    //! @brief ReadInputAndDecide から毎フレーム呼ぶ。反射から決める時に、地形に当たってから向きを選ぶまでの最初の押しを受ける
    //! @details 受けたフレームに成功の束へ替え、残りの止めを欄「反動の押しの後に止めるフレーム数」に書き換える。
    //! 当たる前の押しと、向きを選んだ後の押しは受けない
    void ObserveReboundPress() noexcept;
    //! ReadInputAndDecide から毎フレーム呼ぶ。失敗に決めてからのフレーム数を数える。空中の操作の待ちを過ぎた時と、
    //! エアダッシュを出せない状態に移った時に数えるのをやめる
    void AdvanceMissedFrames() noexcept;
    //! 待機・歩き・落下・ブレーキのどれかの状態なら true。エアダッシュを出せる状態
    [[nodiscard]] bool IsInAirDashStartState() const noexcept;
    //! 失敗の後の、空中の操作が戻り始めるまでの待ちの間なら true
    [[nodiscard]] bool IsWaitingAfterMissedRebound() const noexcept;
    //! 玉にする。宙では玉を立ち姿の中心に戻し、丸めたフレームに半長ぶん下へ飛ばさない
    void CurlKeepingTheBodyCenter() noexcept;
    //! @brief 止めが明けたフレームに 1 度だけ呼ぶ。今の入力で返る向きを選んで入力補正を掛ける
    //! @details 表から選ぶ時は、入力が合えば弱い束を強い束に替える。反射から決める時は、ボタンを押す時機が合った時だけ
    //! 入力を読み、合わなければ当て方のままの向きにする
    void ChooseReboundAtRelease() noexcept;
    //! 連続の成功の数を 0 に戻す。失敗に決めたフレーム・反動の状態でなく接地している歩・縁につかまったフレームに呼ぶ
    void EndReboundChain() noexcept;
    //! @brief 連続の成功の数 chain の段階までの、追加の束を今の束に重ねて始める
    //! @details 束の名前は prefix に「[1 回目]」から順の段階を付けた物。持ち主の .actor に無い段階の束は始めない
    void StartReboundChainCues(std::string_view prefix, int chain) noexcept;
    //! 体を動かす時の登れる坂の上限。向きを選んだ後の操作なしの段で、当たった面から離れて飛ぶ間は欄の広い上限を返す
    [[nodiscard]] float MoveMaxSlopeRadians() const noexcept;
    //! 今の入力で、最後の反動の返る向きを選ぶ。表から選ぶか、反射から決める時は BendReboundByStick で曲げる。
    //! 入力が無ければ割り当てた向きのまま
    [[nodiscard]] GL::Level::ReboundChoice ChooseReboundInput() const noexcept;
    //! 入力補正で選べる幅。欄の角度と表の分割数から作る。向きを選ぶ所と矢印が同じ幅を使う
    [[nodiscard]] GL::Level::ReboundChoiceLimits ReboundLimits() const noexcept;
    //! @brief 選んだ向きを最後の反動の記録に書く。合った時は速さに欄「向きが合った時の返る速さの倍率」を掛け、
    //! 変えた時は走っている演出を弱めて振動を重ねる。速度を選んだ向きへ回すのは TurnReboundTowardChosen
    void ApplyReboundChoice(const GL::Level::ReboundChoice& choice) noexcept;
    //! 欄「向きの表の分割数」と「表に傾きの段を入れる」で作った反動の向きの表
    [[nodiscard]] std::vector<NS::Vector3> ReboundTable() const;
    //! 今のカメラから見た画面の右・上・見る向き。カメラが無ければ水平の前の向きから作る
    [[nodiscard]] GL::Level::ScreenAxes ReboundScreenAxes() const noexcept;
    //! 今の入力を、カメラから見た向きのまま、返る向き assigned に垂直な面の向きにする。入力が無ければゼロ
    [[nodiscard]] NS::Vector3 ReboundShiftInput(const NS::Vector3& assigned) const noexcept;
    //! @brief 地形の反動の束 name を始める。音は鳴らさない
    //! @details 地形には相手のセンサーが無いので、自分の体のセンサーを両方に渡す。相手への向きを使う項目は向き無しになり、
    //! 体の形の項目だけが contact へ向かう向きで潰す
    void StartTerrainReboundCue(const NS::Vector3& contact, std::string_view name) noexcept;
    //! @brief 走っている束に重ねて、束 name を始める。止めが明けたフレームの明けの束 (強い束の続き・弱い束の続き・
    //! 押さなかった時) と、連続の成功の追加の束に使う
    //! @details 当たったフレームの束の残像と振動を残すので、走っている物は止めない。項目 FlightEffect があれば
    //! 飛び出しのエフェクトを頼む
    void StartReboundReleaseCue(std::string_view name) noexcept;
    //! @brief 当たりのエフェクトを、最後の反動の記録と束の項目 HitEffect の値から頼む
    //! @param[in] contact 衝突点。束を始めた位置
    //! @param[in] item 項目の値「中心」が 0 でなければ中心の段、「強さ」は素材へ渡す強さ
    friend struct GL::Player::TerrainImpactItem;
    friend struct GL::Player::ReboundFlightItem;
    friend struct GL::Player::DashTrailItem;
    [[nodiscard]] NS::ActionPlayParams ReboundCueParams(const NS::Vector3& contact);
    //! @brief 反射から決める時の、今の反動の束の名前
    //! @details 押す時機が合わなければ失敗の束。合った時は、最後の反動の返る向きが表の向きなら強い束、違えば弱い束
    [[nodiscard]] std::string_view ReflectedReboundCueName() const;
    //! 反射から決める時に、今の反動が強い束か。押す時機が合い、最後の反動の返る向きが表の向きの場合 true
    [[nodiscard]] bool IsReflectedReboundFull() const;
    //! 入力補正で向きを変えた時の演出。走っている演出と残像を弱め、振動の束を重ねる
    void StartShiftedReboundReaction() noexcept;
    //! 欄「反動の線を描く」が真なら、最後の地形の反動の向きの線と、今の段の輪を描く
    void DrawTerrainRebound() const;
    void DropPresses() noexcept;
    // =========================================================================
    // 内部ヘルパー：命中反応・丸まり切り替え
    // =========================================================================
    void StopTackleHitEffects() noexcept;
    void ChangeCurled(bool curled) noexcept;
    void UncurlWhenSettled() noexcept;
    //! 左スティックをデッドゾーンより倒していれば、その水平の向き (正規化済み) を outDirection に書いて true
    [[nodiscard]] bool TryStickDirection(NS::Vector3& outDirection) const noexcept;
    [[nodiscard]] bool TryMoveInput(NS::Vector3& outDirection, float& outTopSpeed) const noexcept;
    //! 入力用の行列で世界の水平の向きにしたスティックを、世界の軸の「反動の入力を読む向きの数」の向きへそろえる。
    //! 長さはスティックの倒した深さのまま
    [[nodiscard]] NS::Vector3 SnappedStickInWorld() const noexcept;
    // =========================================================================
    // 内部ヘルパー：接地復帰・状態進行・アニメーション選択
    // =========================================================================
    void RestoreOnLanding() noexcept;
    void RestoreWhileGrounded() noexcept;
    void LaunchJump() noexcept;
    void PrepareStateStep();
    void FinishStateStep();
    [[nodiscard]] bool PrepareStateStepOrDropPresses();
    [[nodiscard]] bool FindLedgeTopAt(const NS::Vector3& hangPos,
                                      float& outTop,
                                      NS::Vector3& outFaceNormal,
                                      NS::Vector3& outHangPos) const noexcept;
    // 跳ぶ動作 Jump を始める。跳ぶ所 (LaunchJump) だけが呼ぶ
    void StartJumpAction() noexcept;
    // 状態と水平の速さから選ぶ動きの動作の名前。クリップを流せない動作の代わりは立ちの動作
    // 今の動作を残す時 (自分で動作を始める状態の間と、跳んで上がっている間) は空
    [[nodiscard]] std::string_view ChooseMovementAction(float lateralSpeed) const noexcept;
    // 走っている動作の名前から、Animation の再生速度を選ぶ。歩きと走りだけ速さに比例させる
    [[nodiscard]] float ChoosePlaybackSpeed(std::string_view action, float lateralSpeed) const noexcept;
    // =========================================================================
    // メンバ変数：所有コンポーネント・サブシステム・体力
    // =========================================================================
    std::unique_ptr<GL::Player::PlayerParams> m_params;
    std::unique_ptr<GL::Player::PlayerInput> m_input;
    std::unique_ptr<NS::Body> m_body;
    std::unique_ptr<NS::CharaCtrl> m_charaCtrl;
    std::unique_ptr<GL::Player::PlayerAppearance> m_appearance;
    std::unique_ptr<GL::Level::ReboundPreview> m_reboundPreview;
    GL::Player::LandingCueGate m_landingCue;
    NS::StateMachineOf<PlayerActor>* m_states = nullptr; // 基底が所有し、OnInit の後から有効
    GL::Level::Health m_health;
    std::unique_ptr<GL::Level::TackleGhost> m_ghost;
    std::unique_ptr<GL::Player::ReboundParticles> m_reboundParticles;
    std::optional<NS::Vector3> m_courseStartPosition; // カプセル中心の世界座標

    // =========================================================================
    // メンバ変数：通常移動・ジャンプ・反動・崖掴まり状態
    // =========================================================================
    bool m_inputInjected = false;
    bool m_prevJumpHeld = false;
    int m_jumpsRemaining = 1;
    int m_coyoteTimer = 0; // コヨーテ猶予の残りのフレーム数
    int m_bufferTimer = 0; // 先行ジャンプ入力の残りのフレーム数
    bool m_airControlReturning = false;
    int m_airControlReturnElapsed = 0; // フレーム数

    GL::Player::AirDashStatus m_airDash;
    NS::uint32 m_reboundEffectSequence = 0;

    NS::Vector3 m_facingDir{0.0f, 0.0f, 0.0f}; // 掴む水平の向き
    float m_lastMoveDistance = 0.0f;           // 直前の Move で動いた距離 (m)
    float m_ledgeTopY = 0.0f;
    NS::Vector3 m_ledgeFaceNormal{0.0f, 0.0f, 0.0f}; // 掴んでいる面の外向き水平法線
    NS::Vector3 m_ledgeMantleStart{0.0f, 0.0f, 0.0f};
    NS::Vector3 m_ledgeMantleEnd{0.0f, 0.0f, 0.0f};
    int m_ledgeMantleTimer = 0; // よじ登りを始めてからのフレーム数
};

[[nodiscard]] PlayerActor* FindPlayer(NS::ActorList& objects) noexcept;
