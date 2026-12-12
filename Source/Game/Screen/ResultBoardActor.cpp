#include "Game/Screen/ResultBoardActor.h"

#include "Game/Game.h"
#include "Game/Screen/ScreenFunc.h"
#include "NSlib/Core/Windows/Input.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SubObjs/SoundObj.h"
#include "NSlib/D3D11/D3DTexture.h"
#include "NSlib/UI/ImageRect.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string_view>

namespace
{
    // digits.png に並ぶ字の順
    constexpr std::string_view DIGIT_GLYPHS = "0123456789:.";

    // 並べた字の i 番目の部品を、先頭の字の位置から間隔 i 個分右へ置き、字の UV を写す。字が無い部品は隠す。
    // atlasWidth は数字の画像の横のピクセル数
    template <std::size_t N>
    void ShowDigits(const std::array<NS::UI::ImageRect*, N>& digits,
                    const std::string& text,
                    const ResultBoardParams& params,
                    const NS::Vector2& firstOffset,
                    int atlasWidth)
    {
        for (std::size_t i = 0; i < N; ++i)
        {
            NS::UI::ImageRect& digit = *digits[i];
            const NS::Vector2 offset{firstOffset.x + params.DigitAdvance() * static_cast<float>(i), firstOffset.y};
            ScreenFunc::Place(digit, params.RecordAnchor(), offset, params.DigitSize());
            std::optional<NS::Float4> uv;
            if (i < text.size())
            {
                uv = ResultBoardFunc::DigitUvRect(text[i], atlasWidth);
            }
            digit.SetVisible(uv.has_value());
            if (uv)
            {
                digit.SetUvRect(*uv);
            }
        }
    }
}

void ResultBoardActor::OnInit()
{
    CreateSubObj(m_params);
    CreateSubObj(m_sound);
    NS::UI::Widget& root = m_screen.Widgets()->Root();
    m_background = root.AddChild<NS::UI::ImageRect>();
    m_background->SetStretch(true);
    m_clear = root.AddChild<NS::UI::ImageRect>();
    m_timeLabel = root.AddChild<NS::UI::ImageRect>();
    m_missLabel = root.AddChild<NS::UI::ImageRect>();
    for (NS::UI::ImageRect*& digit : m_timeDigits)
    {
        digit = root.AddChild<NS::UI::ImageRect>();
    }
    for (NS::UI::ImageRect*& digit : m_missDigits)
    {
        digit = root.AddChild<NS::UI::ImageRect>();
    }
    m_prompt = root.AddChild<NS::UI::ImageRect>();
    m_retry = root.AddChild<NS::UI::ImageRect>();
    // シーンの外で作った時 (登録の一覧から作った時など) は開く先が無いので、画面を開かない
    if (NS::Scene* scene = OwningScene())
    {
        m_screen.Open(*scene);
    }
}

void ResultBoardActor::OnAssetsLoaded()
{
    NS::SceneActor::OnAssetsLoaded();
    const char* owner = ClassName();
    const ResultBoardParams& params = *m_params;
    m_background->SetTexture(ScreenFunc::LoadScreenTexture(params.BackgroundImage(), owner));
    m_clear->SetTexture(ScreenFunc::LoadScreenTexture(params.ClearImage(), owner));
    m_timeLabel->SetTexture(ScreenFunc::LoadScreenTexture(params.TimeLabelImage(), owner));
    ScreenFunc::Place(*m_timeLabel, params.RecordAnchor(), params.TimeLabelOffset(), params.TimeLabelSize());
    m_missLabel->SetTexture(ScreenFunc::LoadScreenTexture(params.MissLabelImage(), owner));
    ScreenFunc::Place(*m_missLabel, params.RecordAnchor(), params.MissLabelOffset(), params.MissLabelSize());
    const NS::D3DTexture* digits = ScreenFunc::LoadScreenTexture(params.DigitsImage(), owner);
    m_digitAtlasWidth = 0;
    if (digits != nullptr)
    {
        m_digitAtlasWidth = digits->Size().width;
    }
    for (NS::UI::ImageRect* digit : m_timeDigits)
    {
        digit->SetTexture(digits);
    }
    for (NS::UI::ImageRect* digit : m_missDigits)
    {
        digit->SetTexture(digits);
    }
    m_prompt->SetTexture(ScreenFunc::LoadScreenTexture(params.PromptImage(), owner));
    ScreenFunc::Place(*m_prompt, params.PromptAnchor(), params.PromptOffset(), params.PromptSize());
    m_retry->SetTexture(ScreenFunc::LoadScreenTexture(params.RetryImage(), owner));
    ScreenFunc::Place(*m_retry, params.PromptAnchor(), params.RetryOffset(), params.RetrySize());
    ShowPresentation();
}

void ResultBoardActor::OnStart()
{
    NS::SceneActor::OnStart();
    // 記録はコースのシーンが暗転の黒で Game へ書いた後に、このシーンが読まれる
    m_record = CourseRecord{};
    if (const Game* game = Game::Get())
    {
        m_record = game->LastRecord();
    }
    m_showFrame = -1;
    m_frame = 0;
    m_retrySelected = true;
    m_choiceStickTilted = false;
    m_exit.Reset();
    ShowPresentation();
}

int ResultBoardActor::PromptStartFrame() const noexcept
{
    const ResultBoardParams& params = *m_params;
    return params.ClearBounceFrames() + params.CountFrames() + params.MissDelayFrames() + params.PromptDelayFrames();
}

void ResultBoardActor::ShowPresentation()
{
    const ResultBoardParams& params = *m_params;
    const int frame = m_showFrame;
    const int countStart = params.ClearBounceFrames();
    const int countFrames = params.CountFrames();
    const int missFrame = countStart + countFrames + params.MissDelayFrames();

    m_clear->SetVisible(frame >= 0);
    ScreenFunc::PlaceScaled(*m_clear,
                            params.ClearAnchor(),
                            params.ClearOffset(),
                            params.ClearSize(),
                            ScreenFunc::BounceScale(frame, countStart, params.ClearStartScale()));

    // 記録の値に届いた固定フレームは、割り算の誤差で文字がずれないよう記録の値をそのまま出す
    const int counted = std::clamp(frame - countStart, 0, countFrames);
    float seconds = m_record.seconds;
    if (counted < countFrames)
    {
        seconds = m_record.seconds * static_cast<float>(counted) / static_cast<float>(countFrames);
    }
    m_timeText = ResultBoardFunc::FormatCourseTime(seconds);
    m_missText.clear();
    if (frame >= missFrame)
    {
        m_missText = ResultBoardFunc::FormatMisses(m_record.misses);
    }
    ShowRecordText();

    const bool choosing = frame >= PromptStartFrame();
    m_prompt->SetVisible(choosing);
    m_retry->SetVisible(choosing);
    // 明滅させると薄い瞬間に選んでいない項目と見分けが付かないので、選んでいる項目は濃いまま大きくする
    float retryAlpha = params.UnselectedAlpha();
    float retryScale = 1.0f;
    float titleAlpha = params.UnselectedAlpha();
    float titleScale = 1.0f;
    if (m_retrySelected)
    {
        retryAlpha = 1.0f;
        retryScale = params.SelectedScale();
    }
    else
    {
        titleAlpha = 1.0f;
        titleScale = params.SelectedScale();
    }
    m_retry->SetAlpha(retryAlpha);
    ScreenFunc::PlaceScaled(*m_retry, params.PromptAnchor(), params.RetryOffset(), params.RetrySize(), retryScale);
    m_prompt->SetAlpha(titleAlpha);
    ScreenFunc::PlaceScaled(*m_prompt, params.PromptAnchor(), params.PromptOffset(), params.PromptSize(), titleScale);
}

void ResultBoardActor::UpdateChoice()
{
    if (m_exit.FramesSinceDecide() >= 0)
    {
        return;
    }
    const float stickY = NS::Input::Get().Gamepad().LeftStick().y;
    const float threshold = m_params->ChoiceStickThreshold();
    const bool tilted = std::abs(stickY) >= threshold;
    const bool stickUp = tilted && !m_choiceStickTilted && stickY > 0.0f;
    const bool stickDown = tilted && !m_choiceStickTilted && stickY < 0.0f;
    m_choiceStickTilted = tilted;
    // 項目は 2 つなので、上はもう一度、下はタイトルへ戻るを選ぶ
    if (ScreenFunc::WasUpPressed() || stickUp)
    {
        m_retrySelected = true;
    }
    else if (ScreenFunc::WasDownPressed() || stickDown)
    {
        m_retrySelected = false;
    }
}

void ResultBoardActor::PlayPresentationSounds()
{
    const ResultBoardParams& params = *m_params;
    if (m_showFrame == 0)
    {
        (void)m_sound->Play(params.ClearSound(), params.ClearVolume(), false);
    }
    const int counting = m_showFrame - params.ClearBounceFrames();
    if (counting >= 0 && counting < params.CountFrames() && counting % params.TickFrames() == 0)
    {
        (void)m_sound->Play(params.TickSound(), params.TickVolume(), false);
    }
}

void ResultBoardActor::ShowRecordText()
{
    ShowDigits(m_timeDigits, m_timeText, *m_params, m_params->TimeDigitsOffset(), m_digitAtlasWidth);
    ShowDigits(m_missDigits, m_missText, *m_params, m_params->MissDigitsOffset(), m_digitAtlasWidth);
}

void ResultBoardActor::OnFixedUpdate()
{
    NS::SceneActor::OnFixedUpdate();
    NS::Scene* owningScene = OwningScene();
    if (owningScene == nullptr)
    {
        return;
    }
    NS::Scene& scene = *owningScene;
    const bool decidePressed = ScreenFunc::WasDecidePressed();
    if (m_showFrame < 0)
    {
        // 明けている間に出すと、ワイプが抜けきる前に弾みと数え上げが進むので、明けきってから出し始める
        if (scene.Fade().IsFading() || scene.Fade().IsBlack())
        {
            return;
        }
        m_showFrame = 0;
        PlayPresentationSounds();
        ShowPresentation();
        return;
    }
    if (m_showFrame < PromptStartFrame())
    {
        if (decidePressed)
        {
            // 出している間の決定は、残りを飛ばして全部を出すだけにし、遷移はしない
            m_showFrame = PromptStartFrame();
        }
        else
        {
            ++m_showFrame;
            PlayPresentationSounds();
        }
        ShowPresentation();
        return;
    }
    ++m_frame;
    UpdateChoice();
    ShowPresentation();
    const ResultBoardParams& params = *m_params;
    ScreenExitRequest request;
    request.nextScene = params.TitleScene();
    const Game* game = Game::Get();
    // 走ったコースが分からない時 (エディタでリザルトを開いた時など) は、もう一度もタイトルへ戻る
    if (m_retrySelected && game != nullptr && !game->LastCourseScene().empty())
    {
        request.nextScene = game->LastCourseScene();
    }
    request.fadeOutSeconds = params.FadeOutSeconds();
    request.fadeInSeconds = params.FadeInSeconds();
    request.shape = params.WipeShape();
    m_exit.Update(scene, decidePressed, request, ClassName());
}

void ResultBoardActor::OnEndPlay()
{
    m_screen.Close();
    NS::SceneActor::OnEndPlay();
}

namespace ResultBoardFunc
{
    std::string FormatCourseTime(float seconds)
    {
        // 99:59.99 を 1/100 秒で数えた値
        constexpr long long MAX_HUNDREDTHS = 99LL * 6000LL + 5999LL;
        long long hundredths = 0;
        if (NS::IsNonNegativeFinite(seconds))
        {
            // 固定フレームの秒を足した値は 1/100 秒の境目のすぐ下に来るので、切り捨てずに丸める。
            // llround は long long に入らない値で結果が決まらないので、丸める前に上限で切る
            const double clamped = std::min(static_cast<double>(seconds) * 100.0, static_cast<double>(MAX_HUNDREDTHS));
            hundredths = std::llround(clamped);
        }
        const long long minutes = hundredths / 6000LL;
        const long long wholeSeconds = (hundredths / 100LL) % 60LL;
        const long long fraction = hundredths % 100LL;
        return std::format("{:02}:{:02}.{:02}", minutes, wholeSeconds, fraction);
    }

    std::string FormatMisses(int misses)
    {
        return std::to_string(std::clamp(misses, 0, 999));
    }

    std::optional<NS::Float4> DigitUvRect(char c, int atlasWidth) noexcept
    {
        const std::size_t index = DIGIT_GLYPHS.find(c);
        if (index == std::string_view::npos)
        {
            return std::nullopt;
        }
        const float count = static_cast<float>(DIGIT_GLYPHS.size());
        // 字の境目でとなりの字の色を拾わないよう、UV を左右から画像の半ピクセル内へ寄せる。
        // 字の数より細い画像 (読めない時の 1 ピクセルの代わり) は、寄せると左右が入れ替わるので寄せない
        float halfTexel = 0.0f;
        if (atlasWidth > static_cast<int>(DIGIT_GLYPHS.size()))
        {
            halfTexel = 0.5f / static_cast<float>(atlasWidth);
        }
        return NS::Float4{static_cast<float>(index) / count + halfTexel,
                          0.0f,
                          static_cast<float>(index + 1) / count - halfTexel,
                          1.0f};
    }
}

NS_PLACEABLE(ResultBoardActor, "リザルトの画面")
