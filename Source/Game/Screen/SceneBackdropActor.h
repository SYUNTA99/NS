#pragma once

#include "Game/Screen/SceneBackdropParams.h"
#include "NSlib/CoreObject/SceneActor.h"

//! 別のシーンのファイルを読み、種類の一覧に当たるアクターだけをこのシーンへ出して背景にする。
//! ファイルを写さずに読むので、元のシーンを直すと背景も同じになる
class SceneBackdropActor : public NS::SceneActor
{
public:
    NS_REFLECT_BEGIN(SceneBackdropActor, NS::SceneActor)
    NS_SUBOBJ(m_params, "Params")
    NS_REFLECT_END()

    [[nodiscard]] SceneBackdropParams& Params() noexcept { return *m_params; }
    [[nodiscard]] const SceneBackdropParams& Params() const noexcept { return *m_params; }

    void OnStart() override;

protected:
    void OnInit() override;
    void OnFixedUpdate() override;

private:
    void SpawnBackdrop();

    std::unique_ptr<SceneBackdropParams> m_params;
    // 背景を出し終えたか。プレイを始めた後の最初の固定フレームで 1 回だけ出す
    bool m_spawned = false;
};
