#pragma once

#include "Game/Screen/ScreenExit.h"
#include "Game/Screen/TitleMenuParams.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/UIActor.h"

namespace NS
{
    namespace UI
    {
        class ImageRect;
    }
}

//! タイトルの画面。背景・ロゴ・明滅する決定の案内を描き、決定で案内を光らせて音を鳴らし、ワイプで暗転してコースのシーンを頼む
class TitleMenuActor : public NS::SceneActor
{
public:
    NS_REFLECT_BEGIN(TitleMenuActor, NS::SceneActor)
    NS_SUBOBJ(m_params, "Params")
    NS_REFLECT_END()

    [[nodiscard]] TitleMenuParams& Params() noexcept { return *m_params; }
    [[nodiscard]] const TitleMenuParams& Params() const noexcept { return *m_params; }

    //! 決定の案内の画像の部品
    [[nodiscard]] const NS::UI::ImageRect& PromptWidget() const noexcept { return *m_prompt; }

    void OnStart() override;
    void OnEndPlay() override;

protected:
    void OnInit() override;
    void OnAssetsLoaded() override;
    void OnFixedUpdate() override;

private:
    //! 決定の案内を、決定の前は明滅させ、決定の後は光らせて弾ませる
    void ShowPrompt();

    std::unique_ptr<TitleMenuParams> m_params;

    NS::UIActor m_screen;
    // 画像の部品は m_screen の木が持つ
    NS::UI::ImageRect* m_background = nullptr;
    NS::UI::ImageRect* m_logo = nullptr;
    NS::UI::ImageRect* m_prompt = nullptr;

    // プレイを始めてから進めた固定フレームの数。決定の案内の明滅に使う
    int m_frame = 0;
    ScreenExit m_exit;
};
