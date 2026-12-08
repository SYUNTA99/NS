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
}

namespace NS
{
    struct PlayingEffect
    {
        uint32 id = 0;
        const Effect* asset = nullptr;
        Gfx::EffectHandle handle{};
        bool follows = false;
    };

    //! アクターのエフェクトの再生・停止・置き直し・追従を受け持つサブオブジェクト
    class EffectObj : public Object
    {
    public:
        EffectObj(Scene* scene, const Transform* transform) noexcept;

        [[nodiscard]] uint32 Play(const Effect* asset, const Vector3& position);

        [[nodiscard]] uint32 PlayFollowing(const Effect* asset);

        void StopRoot(uint32 id) noexcept;

        void Stop(uint32 id) noexcept;

        void StopRootAll() noexcept;

        void SetTransform(uint32 id,
                          const Vector3& position,
                          const Quaternion& rotation,
                          const Vector3& scale) noexcept;

        void SetDynamicInput(uint32 id, int index, float value) noexcept;

        //! Effekseer から消えた再生を一覧から外し、追従する再生を所有者の Transform の位置と向きへ置き直す
        void Update() noexcept;

        [[nodiscard]] const std::vector<PlayingEffect>& Records() const noexcept { return m_records; }

        NS_REFLECT_CLASS(EffectObj, Object)

    private:
        [[nodiscard]] uint32 Start(const Effect* asset, const Gfx::EffectPlayDesc& desc, bool follows);
        Gfx::EffectHandle TakeOut(uint32 id) noexcept;
        [[nodiscard]] std::size_t IndexOf(uint32 id) const noexcept;

        Scene* m_scene = nullptr;
        const Transform* m_transform = nullptr;
        std::vector<PlayingEffect> m_records;
        uint32 m_nextId = 1;
    };
}
