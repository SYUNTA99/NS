#pragma once

#include "NSlib/CoreObject/Object.h"

namespace NS
{
    class Scene;
    class SceneActor;

    // シーンへの登録が必要なサブオブジェクトが使う。
    class SceneSubObj : public Object
    {
    public:
        NS_REFLECT_CLASS(SceneSubObj, Object)

    protected:
        // アクターが部品を作った直後と、配置値や素材が揃って開始する時に呼ばれる。
        virtual void OnSceneAttach(Scene&, SceneActor&) {}
        virtual void OnSceneStart(Scene&, SceneActor&) {}
        virtual void OnOwnerPresenceChanged(Scene&, SceneActor&) noexcept {}
        // 非表示から復帰する場合は呼ばれず、アクターの使用を終える時に呼ばれる。
        virtual void OnSceneDetach(Scene&, SceneActor&) noexcept {}

    private:
        friend class SceneActor;
    };
}
