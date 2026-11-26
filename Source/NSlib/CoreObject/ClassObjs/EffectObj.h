#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Asset/Effect.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/Gfx/Render/EffectTypes.h"

#include <cstddef>
#include <vector>

namespace NS
{
    class Scene;
    class Transform;

    namespace Gfx
    {
        class EffectSystem;
    }
} // namespace NS

namespace NS
{
    //! 個体が出して、まだ止めていないエフェクト 1 つ
    struct PlayingEffect
    {
        uint32 id = 0;                 //!< 再生の番号。1 から振り、同じ部品の中で使い回さない
        const Effect* asset = nullptr; //!< 出した素材
        Gfx::EffectHandle handle{};    //!< 再生したエフェクト。描画の無い世界では無効
        bool follows = false;          //!< 持ち主の Transform に付いて動く場合 true
    };

    //! 個体のエフェクトの再生・停止・置き直し・追従を受け持つ部品
    //! 作る時に、持ち主が入るシーンと、追従する再生を置く先の Transform を受けて覚える。
    //! 置き場は使うたびに Scene::GetEffectSystem で問い、nullptr は描画の無い世界。
    //! 再生・停止・置き直しの関数は、シーンに居る事を前提にする (居なければ NS_ASSERT が止める)
    class EffectObj : public Object
    {
    public:
        //! @param[in] scene 持ち主が入るシーン。シーンへ入らないアクターの部品は nullptr。この部品より長く生きる
        //! @param[in] transform 追従する再生を置く先の姿勢。事前条件: nullptr でなく、この部品より長く生きる
        EffectObj(Scene* scene, const Transform* transform) noexcept;

        //! エフェクトを 1 つ出し、止めるまで一覧に残す
        //! 描画の無い世界では再生せず、無効なハンドルで一覧に残す
        //! @param[in] asset 参照する素材
        //! @param[in] position 出すワールド座標の位置。向きは回さず、大きさは 1
        //! @return 再生の番号。nullptr と空の道筋は 0 で、一覧に残さない。
        //!         描画のある世界では、再生できなかった素材も 0 で一覧に残さない
        [[nodiscard]] uint32 Play(const Effect* asset, const Vector3& position);

        //! 持ち主の Transform の位置と向きに出し、Update のたびにそこへ置き直す。大きさは 1。ほかは Play と同じ
        [[nodiscard]] uint32 PlayFollowing(const Effect* asset);

        //! 親を止めて一覧から外す。出ていた子は寿命まで残る。無い番号なら何もしない
        void StopRoot(uint32 id) noexcept;

        //! 子も含めて消して一覧から外す。無い番号なら何もしない
        void Stop(uint32 id) noexcept;

        //! 一覧の全部の親を止め、一覧を空にする。持ち主が世界から外れる時に SceneActor が呼ぶ
        void StopRootAll() noexcept;

        //! 位置・向き・大きさを置き直す。無い番号と再生していない物では何もしない
        //! 追従する再生は、次の Update で持ち主の Transform の位置と向き、大きさ 1 へ戻る
        //! @param[in] position ワールド座標の位置
        void SetTransform(uint32 id,
                          const Vector3& position,
                          const Quaternion& rotation,
                          const Vector3& scale) noexcept;

        //! 動的入力を 1 つ書き換える。無い番号と再生していない物では何もしない
        //! @param[in] index 動的入力の番号。0 から 3
        void SetDynamicInput(uint32 id, int index, float value) noexcept;

        //! Effekseer から消えた再生を一覧から外し、追従する再生を持ち主の Transform の位置と向きへ置き直す。
        //! SceneActor::Update が体を動かした後に 1 回呼ぶ
        //! 描画の無い世界では、追従しない再生を全部外し、置き直しはしない
        void Update() noexcept;

        //! 出した順に並んだ、止めていない再生
        [[nodiscard]] const std::vector<PlayingEffect>& Records() const noexcept { return m_records; }

        NS_REFLECT_NONE(EffectObj, Object)

    private:
        [[nodiscard]] uint32 Start(const Effect* asset, const Gfx::EffectPlayDesc& desc, bool follows);        //! 番号の再生を一覧から外す
        //! @return 外した再生のハンドル。無い番号なら無効なハンドル
        Gfx::EffectHandle TakeOut(uint32 id) noexcept;
        //! 番号の再生の、一覧の中の位置。無ければ一覧の長さ
        [[nodiscard]] std::size_t IndexOf(uint32 id) const noexcept;

        Scene* m_scene = nullptr;               // 持ち主が入るシーン (非所有)。シーンへ入らないアクターの部品は nullptr
        const Transform* m_transform = nullptr; // 追従する再生を置く先 (非所有)
        std::vector<PlayingEffect> m_records;
        uint32 m_nextId = 1;
    };
} // namespace NS
