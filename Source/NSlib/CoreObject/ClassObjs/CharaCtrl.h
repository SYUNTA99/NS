#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/ClassObjs/Event.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/Phys/Capsule.h"
#include "NSlib/Phys/JoltCharacter.h"

#include <memory>

namespace NS
{
    namespace Phys
    {
        class PhysicsSystem;
    }
    class Transform;
} // namespace NS

namespace NS
{
    //! 接地の出入りの通知
    struct CharaCtrlEvents
    {
        Event<> onGroundEnter;
        Event<> onGroundExit;
    };

    //! カプセルを地形に当てて根を動かす部品。速度と接地を持ち、Move の結果を根の姿勢と自分に書く
    //! 自動更新はしない。持ち主が固定更新の経過秒 dt で各操作を呼ぶ
    //! 速度の設定に有限でない値を渡すことはできない (NS_ASSERT)
    //! 自分への衝突を避けるため、静的な PhysicsSystem の body には登録しない
    class CharaCtrl : public Object
    {
    public:
        //! @param[in] physics 当たる地形の PhysicsSystem。シーンへ入らないアクターは nullptr で、Move は地形を見ない
        //! @param[in] pose 根の姿勢。Move が動かし、WorldCapsule の中心を引く。nullptr なら WorldCapsule は原点で、Move は呼べない
        CharaCtrl(Phys::PhysicsSystem* physics, Transform* pose) noexcept : m_physics(physics), m_pose(pose) {}

        [[nodiscard]] Vector3 Velocity() const noexcept { return m_velocity; }
        void SetVelocity(const Vector3& v) noexcept;

        //! 水平成分のみの速度 (y = 0)。長さが微小な場合は 0 を返す
        [[nodiscard]] Vector3 LateralVelocity() const noexcept;
        //! 水平成分のみを差し替える。引数の y は無視する
        void SetLateralVelocity(const Vector3& v) noexcept;

        [[nodiscard]] float VerticalVelocity() const noexcept { return m_velocity.y; }
        void SetVerticalVelocity(float y) noexcept;

        [[nodiscard]] bool IsGrounded() const noexcept { return m_isGrounded; }
        //! 直前の Move より前の接地状態
        [[nodiscard]] bool WasGrounded() const noexcept { return m_wasGrounded; }
        //! Move を通さず位置を直接変更する際、現在と直前の接地状態を同時に設定する
        void SetGrounded(bool grounded) noexcept;

        //! 直前の Move で進行方向を地形の面に遮られたか (面に沿う移動は含まない)
        [[nodiscard]] bool IsBlocked() const noexcept { return m_isBlocked; }
        //! 直前の Move で遮った面のうち、速度に最も対向する面の外向き単位法線。未遮断時は 0
        [[nodiscard]] Vector3 BlockNormal() const noexcept { return m_blockNormal; }

        //! 負の値で下向きに加速する。非有限値または dt <= 0 なら変更しない
        void Gravity(float gravity, float dt) noexcept;

        [[nodiscard]] CharaCtrlEvents& Events() noexcept { return m_events; }

        //! 当たりのカプセルの半径 (m)。欄「半径」の値で、球にしている間も変わらない
        [[nodiscard]] float CapsuleRadius() const noexcept { return m_radius; }
        //! 当たりのカプセルの半径を置く
        //! 0 以下と有限でない値は捨てて元の値を残す
        //! @param[in] radius 半径 (m)
        void SetCapsuleRadius(float radius) noexcept;
        //! 今の当たりの円柱の半分の高さ。球にしていなければ StandingHalfHeight と同じ。
        //! SetSphereShape で球にしている間は 0
        [[nodiscard]] float CapsuleHalfHeight() const noexcept;
        //! 移動判定と同じカプセルを返す。中心は根、軸は +Y
        //! @param[in] rootPosition 根の位置 (ワールド)
        [[nodiscard]] Phys::Capsule CapsuleAt(const Vector3& rootPosition) const noexcept;
        //! 現在の根の位置に置いたカプセル。姿勢を受け取っていなければ原点を使う
        [[nodiscard]] Phys::Capsule WorldCapsule() const noexcept;
        //! 立ち姿の円柱の半分の高さ (m)。欄「半分の高さ」の値。
        //! 球にしている間も変わらないので、立ち姿の寸法はここから引く
        [[nodiscard]] float StandingHalfHeight() const noexcept { return m_standingHalfHeight; }
        //! 立ち姿の円柱の半分の高さを置く
        //! 負は 0 にし、有限でない値は捨てて元の値を残す
        //! @param[in] halfHeight 半分の高さ (m)
        void SetStandingHalfHeight(float halfHeight) noexcept;

        //! 当たりを円柱の長さ 0 のカプセル (半径が同じ球) にするかを切り替える
        //! 真の間は CapsuleHalfHeight が 0 を返し、移動と裁定が同じ球で当たる。半径は変えない。
        //! 根の位置は動かさないので、足元を揃えるのは呼び手の仕事
        void SetSphereShape(bool sphere) noexcept;
        //! 当たりを球にしているか。SetSphereShape で最後に置いた値
        [[nodiscard]] bool IsSphereShape() const noexcept { return m_sphereShape; }

        //! 作る時に受け取った PhysicsSystem。シーンへ入らないアクターの物は nullptr
        [[nodiscard]] Phys::PhysicsSystem* GetPhysicsSystem() const noexcept { return m_physics; }

        //! 今の速度で根を地形に当てて動かし、位置・速度・接地・遮った面を書いてから、接地の出入りを通知する
        //! dt は秒、maxStepHeight は登れる段差 m、maxSlopeRadians は登れる坂の上限の角度。これより急な面は壁と同じく進む向きを遮る
        //! PhysicsSystem を受け取っていなければ速度分だけ進み、接地は偽で、通知はしない。根を受け取っていなければ呼べない (NS_ASSERT)
        void Move(float dt, float maxStepHeight, float maxSlopeRadians) noexcept;

        // TypeRegistry には登録しない。欄の表示名は保存の鍵
        NS_REFLECT_BEGIN(CharaCtrl, Object)
        NS_ACCESSOR(float, "半径", CapsuleRadius(), SetCapsuleRadius)
        NS_ACCESSOR(float, "半分の高さ", StandingHalfHeight(), SetStandingHalfHeight)
        NS_REFLECT_END()

    private:
        float m_radius = 0.4f;             // 当たりのカプセルの半径 (m)
        float m_standingHalfHeight = 0.5f; // 立ち姿の円柱の半分の高さ (m)。半球を除く
        bool m_sphereShape = false;        // 書くのは SetSphereShape だけ
        Vector3 m_velocity{0.0f, 0.0f, 0.0f}; // m/s
        bool m_isGrounded = false;
        bool m_wasGrounded = false;
        bool m_isBlocked = false;
        Vector3 m_blockNormal{0.0f, 0.0f, 0.0f};
        CharaCtrlEvents m_events;
        std::unique_ptr<Phys::JoltCharacter> m_character;
        Phys::PhysicsSystem* m_physics = nullptr; // 当たる地形 (非所有)。シーンが CharaCtrl より後に壊す
        Transform* m_pose = nullptr;             // 持ち主の根 (非所有)。Move が動かす
    };
} // namespace NS
