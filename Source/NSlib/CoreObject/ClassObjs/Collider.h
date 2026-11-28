#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/ClassObjs/Event.h"
#include "NSlib/CoreObject/Object.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/BodyID.h>

namespace NS
{
    namespace Phys
    {
        class PhysicsSystem;
        struct Capsule;
    } // namespace Phys
} // namespace NS

namespace NS
{
    class SceneActor;

    //! トリガーの当たり判定内に相手が入った事の通知。引数は入った相手で、nullptr でない
    struct ColliderEvents
    {
        Event<SceneActor*> onTriggerEnter; // 入ったフレームに 1 回
        Event<SceneActor*> onTriggerStay;  // 入った次のフレームから、中に居続ける間は毎フレーム
    };

    //! 地形の body を PhysicsSystem へ入れる部品の基底。具体的な形状は派生が決める
    //! 持ち主を覚えない。持ち主の Transform の世界行列と、持ち主が居るシーンの PhysicsSystem は呼ぶたびに受ける
    class Collider : public Object
    {
    public:
        //! 真の時は physics へ body を入れず、自機を押し戻さない。重なりは OverlapsCapsule で聞く。既定は偽
        [[nodiscard]] bool IsTrigger() const noexcept { return m_isTrigger; }
        //! 次の SyncToPhysics で、真なら入れた body を壊し、偽なら body を入れ直す
        void SetIsTrigger(bool isTrigger) noexcept;

        //! 持ち主の Transform の世界行列 world に置いたこの形と、世界座標の capsule が重なるか。触れているだけも重なりに数える
        //! IsTrigger に依らず答える。基底は答えを持たず、ERROR を出して偽を返す
        [[nodiscard]] virtual bool OverlapsCapsule(const Matrix& world, const Phys::Capsule& capsule) const noexcept;

        //! トリガーの前の判定で、相手が当たり判定内に居たか。入ったフレームと居続けるフレームを分けるために、
        //! 判定するシーンが読み書きする。保存しない。既定は偽
        [[nodiscard]] bool IsOverlapping() const noexcept { return m_overlapping; }
        void SetOverlapping(bool overlapping) noexcept { m_overlapping = overlapping; }

        //! トリガーに入った事の通知。持ち主は OnInit で関数を登録し、判定するシーン (Game の GameScene) が呼ぶ。
        //! 何をするかは持ち主が登録した関数が決め、この部品は運ぶだけ
        [[nodiscard]] ColliderEvents& Events() noexcept { return m_events; }

        //! 世界座標の当たりを body 1 個として physics へ入れる。入れた body があれば置き直す
        //! 前に入れた時から world も形も変わっていなければ何もしない。何も入れない形状もある。
        //! IsTrigger が真なら body を入れず、前に入れた body があれば壊す。
        //!          事前条件: 持ち主が出ている (消えている間は呼ばない)
        //! @param[in] world 持ち主の Transform の世界行列
        void SyncToPhysics(const Matrix& world, Phys::PhysicsSystem& physics);

        //! 当たりの body の id。何も入れなかった形状では無効
        [[nodiscard]] JPH::BodyID BodyId() const noexcept { return m_bodyId; }

        //! 入れた body を壊さずに physics から外す。id は持ったままで、ReturnToPhysics で戻す
        //! body が無ければ何もしない
        void RemoveFromPhysics(Phys::PhysicsSystem& physics);

        //! RemoveFromPhysics で外した body を戻し、world へ置き直す。body がまだ無ければ作る
        //! @param[in] world 持ち主の Transform の世界行列
        void ReturnToPhysics(const Matrix& world, Phys::PhysicsSystem& physics);

        //! body を壊す。body が無ければ何もしない
        void Unregister(Phys::PhysicsSystem& physics);

        NS_REFLECT_NONE(Collider, Object)

    protected:
        //! 形の回転と中心のずれに、持ち主の Transform の世界行列 world を重ねた行列を返す
        [[nodiscard]] static Matrix ShapeWorldMatrix(const Matrix& world,
                                                     const Quaternion& localRotation,
                                                     const Vector3& centerOffset) noexcept;

        //! 形を変える関数 (欄の setter と形の差し替え) が呼ぶ。次の SyncToPhysics が姿の比べを飛ばして入れ直す
        void MarkShapeChanged() noexcept { m_shapeChanged = true; }

    private:
        // 無効な current は新規作成。所属と異なる PhysicsSystem の id と混同しないよう、SyncToPhysics だけが呼ぶ
        [[nodiscard]] virtual JPH::BodyID SyncBody(Phys::PhysicsSystem& physics,
                                                   JPH::BodyID current,
                                                   const Matrix& world) = 0;

        JPH::BodyID m_bodyId;
        // 最後に入れた時の持ち主の世界行列。入れていない間は m_synced が偽
        Matrix m_syncedWorld;
        bool m_synced = false;
        bool m_shapeChanged = false;
        bool m_isTrigger = false;   // 真なら body を入れない
        bool m_overlapping = false; // トリガーの前の判定で相手が中に居たか
        ColliderEvents m_events;
    };
} // namespace NS
