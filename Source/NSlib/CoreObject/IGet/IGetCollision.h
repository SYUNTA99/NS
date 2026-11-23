#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Phys/Capsule.h"

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>

namespace NS
{
    class Collider;

    namespace Phys
    {
        class PhysicsSystem;
    }
} // namespace NS

namespace NS
{
    //! 地形への衝突問い合わせ。個体同士の判定はヒットセンサーを使う
    class IGetCollision
    {
    public:
        //! シーンの PhysicsSystem。シーンに居ない間は nullptr
        [[nodiscard]] virtual Phys::PhysicsSystem* GetPhysicsSystem() const noexcept = 0;

    protected:
        ~IGetCollision() = default;
    };

    //! origin から direction へ maxDistance までで一番近い当たりまでの距離を outDistance に返す
    //! @return 当たりがあれば true。シーンに居ない時と当たりが無い時は false で outDistance を変えない
    [[nodiscard]] bool RaycastCollision(const IGetCollision* user,
                                        const Vector3& origin,
                                        const Vector3& direction,
                                        float maxDistance,
                                        float& outDistance);

    [[nodiscard]] bool RaycastCollision(const IGetCollision* user,
                                        const Vector3& origin,
                                        const Vector3& direction,
                                        float maxDistance,
                                        float& outDistance,
                                        Vector3& outNormal,
                                        JPH::BodyID ignoredBody);

    //! capsule が地形の本当の形に重なっていれば true。シーンに居ない時は false
    [[nodiscard]] bool OverlapsCapsuleCollision(const IGetCollision* user, const Phys::Capsule& capsule);

    //! capsule を direction へ maxDistance まで動かし、進む向きに minFacing 以上向かい合う最初の地形の面を返す
    //! (Phys::PhysicsSystem::CastCapsule)。シーンに居ない時と当たりが無い時は false で outHit を変えない
    [[nodiscard]] bool CastCapsuleCollision(const IGetCollision* user,
                                            const Phys::Capsule& capsule,
                                            const Vector3& direction,
                                            float maxDistance,
                                            float minFacing,
                                            Phys::CapsuleCastHit& outHit);

    //! 当たりの body を 1 回だけ作り、PhysicsSystem の外に置く。出る時に EnableCollision が入れる
    //! 形が何も入れない形状なら作らない。user がシーンに居なければ何もしない
    //! @param[in] world 持ち主の Transform の世界行列
    void InitCollision(const IGetCollision* user, Collider* collider, const Matrix& world);
    //! 外してある当たりの body を PhysicsSystem へ戻し、world へ置き直す。body がまだ無ければ作る
    //! @param[in] world 持ち主の Transform の世界行列
    void EnableCollision(const IGetCollision* user, Collider* collider, const Matrix& world);
    //! 当たりの body を壊さずに PhysicsSystem から外す
    void DisableCollision(const IGetCollision* user, Collider* collider);
    //! 当たりの body を壊す。壊した後と、作っていない当たりでは何もしない
    void EndCollision(const IGetCollision* user, Collider* collider);
} // namespace NS
