#include "Game/Screen/TitleMenuActor.h"

#include "Game/Screen/ScreenFunc.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/SubObjs/SoundObj.h"
#include "NSlib/UI/ImageRect.h"

void TitleMenuActor::OnInit()
{
    CreateSubObj(m_params);
    CreateSubObj(m_sound);
    NS::UI::Widget& root = m_screen.Widgets()->Root();
    m_background = root.AddChild<NS::UI::ImageRect>();
    m_background->SetStretch(true);
    m_logo = root.AddChild<NS::UI::ImageRect>();
    m_prompt = root.AddChild<NS::UI::ImageRect>();
    // シーンの外で作った時 (登録の一覧から作った時など) は開く先が無いので、画面を開かない
    if (NS::Scene* scene = OwningScene())
    {
        m_screen.Open(*scene);
    }
}

void TitleMenuActor::OnAssetsLoaded()
{
    NS::SceneActor::OnAssetsLoaded();
    const char* owner = ClassName();
    m_background->SetTexture(ScreenFunc::LoadScreenTexture(m_params->BackgroundImage(), owner));
    m_logo->SetTexture(ScreenFunc::LoadScreenTexture(m_params->LogoImage(), owner));
    ScreenFunc::Place(*m_logo, m_params->LogoAnchor(), m_params->LogoOffset(), m_params->LogoSize());
    m_prompt->SetTexture(ScreenFunc::LoadScreenTexture(m_params->PromptImage(), owner));
    ScreenFunc::Place(*m_prompt, m_params->PromptAnchor(), m_params->PromptOffset(), m_params->PromptSize());
}

void TitleMenuActor::OnStart()
{
    NS::SceneActor::OnStart();
    m_frame = 0;
    m_exit.Reset();
    ShowPrompt();
}

void TitleMenuActor::OnFixedUpdate()
{
    NS::SceneActor::OnFixedUpdate();
    NS::Scene* scene = OwningScene();
    if (scene == nullptr)
    {
        return;
    }
    ++m_frame;
    const TitleMenuParams& params = *m_params;
    ScreenExitRequest request;
    request.nextScene = params.CourseScene();
    request.fadeOutSeconds = params.FadeOutSeconds();
    request.fadeInSeconds = params.FadeInSeconds();
    request.shape = params.WipeShape();
    request.decideFrames = params.DecideFrames();
    // PRESS ANY BUTTON の案内なので、Esc のほかはどの押しでも進む
    m_exit.Update(*scene, ScreenFunc::WasAnyPressed(), request, ClassName());
    // 押した事の返事は、決定を受けた固定フレームの中で音と見た目の両方に出す
    if (m_exit.FramesSinceDecide() == 0)
    {
        (void)m_sound->Play(params.DecideSound(), params.DecideVolume(), false);
    }
    ShowPrompt();
}

void TitleMenuActor::ShowPrompt()
{
    const TitleMenuParams& params = *m_params;
    const int sinceDecide = m_exit.FramesSinceDecide();
    if (sinceDecide < 0)
    {
        m_prompt->SetAlpha(ScreenFunc::BlinkAlpha(m_frame, params.BlinkFrames(), params.BlinkMinAlpha()));
        m_prompt->SetFlash(0.0f);
        ScreenFunc::Place(*m_prompt, params.PromptAnchor(), params.PromptOffset(), params.PromptSize());
        return;
    }
    // 決定の後は明滅を止め、光る固定フレーム数の間に白から元の色へ、膨らんだ大きさから元の大きさへ戻す
    const int frames = params.DecideFrames();
    float flash = 0.0f;
    if (sinceDecide < frames)
    {
        flash = 1.0f - static_cast<float>(sinceDecide) / static_cast<float>(frames);
    }
    m_prompt->SetAlpha(1.0f);
    m_prompt->SetFlash(flash);
    ScreenFunc::PlaceScaled(*m_prompt,
                            params.PromptAnchor(),
                            params.PromptOffset(),
                            params.PromptSize(),
                            ScreenFunc::BounceScale(sinceDecide, frames, params.DecideScale()));
}

void TitleMenuActor::OnEndPlay()
{
    m_screen.Close();
    NS::SceneActor::OnEndPlay();
}

NS_PLACEABLE(TitleMenuActor, "タイトルの画面")
