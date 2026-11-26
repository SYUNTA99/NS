#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/ClassObjs/CameraModifier.h"
#include "NSlib/CoreObject/ClassObjs/VirtualCamera.h"
#include "NSlib/Core/NonCopyable.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace NS
{
    class SceneActor;
    class SceneCamera;
    namespace Phys
    {
        class PhysicsSystem;
    }

    //! 有効な仮想カメラを優先度で選び、切り替えを補間して効果を重ねる
    //! 遊びの判定は効果を含まない ViewPose を使う。実カメラへの反映は描画時に行う
    class CameraManager : public NonCopyable
    {
    public:
        CameraManager() noexcept;

        //! 姿勢を書き込む実カメラを差し替える。非所有で、nullptr は書き込む先が無い状態
        void SetCamera(SceneCamera* camera) noexcept { m_camera = camera; }

        //! OnTick が仮想カメラを進める時に渡す、地形を探す PhysicsSystem を差す。非所有
        //! シーンが作る時に自分の PhysicsSystem を差す。差していない管理役は仮想カメラを進めない
        void SetCollision(const Phys::PhysicsSystem* collision) noexcept { m_collision = collision; }

        //! 候補 vcam を有効な組として登録する。空と重複は無視する。所有せず、呼び出し側が寿命を保つ
        //! アクターの部品は、アクターを作る時 (OnInit) にシーンに居れば入れ、終わる時 (OnEndPlay) に外す
        void AddVirtualCamera(VirtualCamera* vcam);

        //! 登録済み vcam を外す。未登録と空は無視する。使用中のカメラを外したら選び直す
        //! 寿命を呼出側が握る vcam を破棄する前に呼んで無効参照を防ぐ
        void RemoveVirtualCamera(const VirtualCamera* vcam) noexcept;

        //! 登録済み vcam の組の有効と無効を書く。無効の組は選ばない。未登録は何もしない
        //! SceneRenderer の Set〜Enabled と組の型が違うので、関数を分けている
        void SetVirtualCameraEnabled(const VirtualCamera* vcam, bool enabled) noexcept;

        //! 登録済み vcam の数。無効の組も数える
        [[nodiscard]] std::size_t VirtualCameraCount() const noexcept { return m_vcams.size(); }
        //! 登録済み vcam のうち有効な組の数
        [[nodiscard]] std::size_t EnabledVirtualCameraCount() const noexcept;

        //! active 切替時のブレンド秒数。0 以下で即時カット。負値は 0 に丸める
        void SetBlendDuration(float seconds) noexcept;
        [[nodiscard]] float BlendDuration() const noexcept { return m_blendDuration; }

        //! 有効な仮想カメラを登録の順に進め (VirtualCamera::Advance)、使うカメラの切り替えを検出し、
        //! 補間の時間と効果を進める。描画はしない
        //! Scene はアクター全部・物理・判定・OnSceneUpdate の後に呼ぶので、それらが動かした後の相手を追う。
        //! シーンが止まっている間 (Scene::RequestStopScene) も回る
        void OnTick();

        //! 補間した姿勢と効果を実カメラへ反映する。時間は進めない
        //! 遊びの判定は ViewPose を使い、実カメラを読まない
        void Evaluate(float alpha) noexcept;

        //! Evaluate 後に有効。選ばれている vcam を返し、無ければ nullptr
        [[nodiscard]] VirtualCamera* ActiveVirtualCamera() const noexcept { return m_active; }

        //! 指定 pose を旧 pose としてブレンドを開始する。active な vcam が居ない状態からの切替も繋がる
        //! editor がプレイ突入時に自由視点の pose から追従カメラへ繋ぐのに使う
        void BeginBlendFrom(const CameraPose& pose) noexcept;

        //! 直近 Evaluate が実カメラへ書いた pose。editor が編集復帰時のブレンド始点に読む
        [[nodiscard]] const CameraPose& LastPose() const noexcept { return m_lastPose; }

        //! モディファイアを積む。requester を頼んだ物 (CameraModifier::Requester) として書いてから積む
        //! 同じ Kind と同じ頼んだ物があれば置き換える。参照先がなければ何もしない
        //! 積んだ後に初めて来る OnTick ではフレームを進めない。積んだフレームに最初の姿を描く
        //! @return 積んだ場合 true、参照先がなく処理しなかった場合は false
        bool AddModifier(std::unique_ptr<CameraModifier> modifier, const SceneActor* requester = nullptr);

        //! 種類のタグが kind のモディファイアを、頼んだ物を問わず外す
        void RemoveModifiers(const void* kind) noexcept;

        //! requester が頼んだ、種類のタグが kind のモディファイアを外す。ほかの物が頼んだ物は残す
        void RemoveModifiersOf(const SceneActor* requester, const void* kind) noexcept;

        //! requester が頼んだモディファイアを全て外す。ほかの物が頼んだ物は残す
        void RemoveModifiersOf(const SceneActor* requester) noexcept;

        //! requester が頼んだモディファイアのうち、種類のタグが keptKind でない物を外す。ほかの物が頼んだ物は残す
        void RemoveModifiersOfExcept(const SceneActor* requester, const void* keptKind) noexcept;

        //! 積んだモディファイアを全て外す。プレイを終えた後の視点に効果が残らないようにする
        void ClearModifiers() noexcept;

        //! requester が頼んだ、種類のタグが kind のモディファイア。kind の省略時は T::StaticKind、無ければ nullptr
        //! 書き換えるために引くので const でない管理役から引く
        template <class T>
        [[nodiscard]] T* FindModifierOf(const SceneActor* requester, const void* kind = T::StaticKind()) noexcept
        {
            for (const std::unique_ptr<CameraModifier>& modifier : m_modifiers)
            {
                if (modifier->Requester() == requester && modifier->Kind() == kind)
                {
                    return static_cast<T*>(modifier.get());
                }
            }
            return nullptr;
        }

        //! kind は検索する種類の識別値。省略時は T::StaticKind、未登録なら nullptr
        template <class T> [[nodiscard]] const T* FindModifier(const void* kind = T::StaticKind()) const noexcept
        {
            for (const std::unique_ptr<CameraModifier>& modifier : m_modifiers)
            {
                if (modifier->Kind() == kind)
                {
                    return static_cast<const T*>(modifier.get());
                }
            }
            return nullptr;
        }

        //! トラウマを足す。トラウマの揺れが積まれていなければ積む
        //! 揺れの途中なら今のトラウマに足す (上限 1)。続けて当てた時に揺れが重なる。
        //! トラウマの揺れは頼んだ物を問わず 1 つで、最後に足した requester を頼んだ物にする
        //! @return 足した場合 true、量か形が壊れていて何も変えなかった場合は false
        bool AddTrauma(const CameraTraumaDesc& desc, const SceneActor* requester = nullptr);

        //! 今のトラウマ。トラウマの揺れが無い時は 0
        [[nodiscard]] float Trauma() const noexcept;

        //! 揺れの振れ幅に掛ける設定の倍率を置く。0〜1 に収め、非数は受けない
        void SetShakeScale(float scale) noexcept;
        [[nodiscard]] float ShakeScale() const noexcept { return m_shakeScale; }

        //! 効果を含まないカメラの右に対する direction の側を返す
        //! @return 内積が負の場合 -1、それ以外の場合は 1
        [[nodiscard]] float SideSignOf(const Vector3& direction) const noexcept;

        //! Evaluate が実カメラへ書く姿勢を、書かずに返す
        //! 仮想カメラ、ブレンド、積んだモディファイアの順に合成する
        //! @param[in] alpha 補間の割合
        //! @return 合成した姿勢。選べる仮想カメラが無い場合は nullopt
        [[nodiscard]] std::optional<CameraPose> ComposePose(float alpha) const noexcept;

        //! 固定更新の視点を効果なしで返す。入力や狙いの判定に使い、描画の補間割合に依存しない
        //! 選べる仮想カメラがなければ nullopt
        [[nodiscard]] std::optional<CameraPose> ViewPose() const noexcept;

        //! 登録済みから priority 最高の vcam の pose を返す。候補が無ければ nullopt
        //! active は問わず選ぶ。ゲーム視点を別ビューへ映す用で実カメラには触れない
        [[nodiscard]] std::optional<CameraPose> EvaluateTopPose(float alpha) const noexcept;

        //! 実カメラの視点と投影の行列。実カメラが無ければ単位行列
        [[nodiscard]] Matrix ViewProjection() const noexcept;

        //! ViewPose の視線を水平に正規化する。視点か水平成分がなければ +Z
        [[nodiscard]] Vector3 ForwardHorizontal() const noexcept;

        //! 姿勢を書き込む実カメラ。無ければ nullptr
        [[nodiscard]] SceneCamera* Camera() const noexcept { return m_camera; }

    private:
        // 有効な組の vcam のうち priority 最高の物。無ければ nullptr
        [[nodiscard]] VirtualCamera* SelectActive() const noexcept;
        // 無効の組も含めて priority 最高の vcam。無ければ nullptr
        [[nodiscard]] VirtualCamera* SelectHighest() const noexcept;
        // vcam が登録済みで有効な組か
        [[nodiscard]] bool IsVirtualCameraEnabled(const VirtualCamera* vcam) const noexcept;

        // 積んであるトラウマの揺れ。無ければ積んで返す
        [[nodiscard]] CameraTraumaModifier* TraumaModifier();

        // 仮想カメラとブレンドまでを合成する。効果は掛けない。選べる仮想カメラが無ければ nullopt
        [[nodiscard]] std::optional<CameraPose> ComposeBeforeEffects(float alpha) const noexcept;

        SceneCamera* m_camera = nullptr;            // Scene が持つ実カメラ (非所有)
        const Phys::PhysicsSystem* m_collision = nullptr; // 仮想カメラを進める時に渡す PhysicsSystem (非所有)
        //! 候補の vcam と、持ち主が出ているか。指す物は非所有
        struct VirtualCameraEntry
        {
            VirtualCamera* vcam = nullptr;
            bool enabled = true; // 正はこの値だけ
        };
        std::vector<VirtualCameraEntry> m_vcams;    // 登録の順
        VirtualCamera* m_active = nullptr;          // 現在選ばれている vcam

        CameraPose m_lastPose{};       // 直近 Evaluate が実カメラへ書いた pose。切替時のブレンド始点になる
        CameraPose m_blendFrom{};      // ブレンド開始時にスナップした旧 pose
        float m_blendDuration = 0.35f; // active 切替のブレンド秒数
        float m_blendElapsed = 0.0f;   // ブレンド開始からの経過秒
        bool m_blending = false;       // ブレンド進行中か
        float m_shakeScale = 1.0f;     // 揺れの振れ幅に掛ける設定の倍率

        std::vector<std::unique_ptr<CameraModifier>> m_modifiers; // 積んだ効果。Order 昇順、同じ順は積んだ順
    };

    //! 高さ referenceHeight を基準にしたピクセル数を、世界の位置 at の奥行きで m に直す
    //! at がカメラの後ろなら距離で測る。基準の高さかカメラの向きが不正なら 0
    [[nodiscard]] float ScreenPixelsToMeters(float pixels,
                                             const CameraPose& pose,
                                             const Vector3& at,
                                             float referenceHeight = 720.0f) noexcept;
} // namespace NS
