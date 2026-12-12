#pragma once

#include "Game/Scene/CourseRecord.h"
#include "Game/Screen/ResultBoardParams.h"
#include "Game/Screen/ScreenExit.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/UIActor.h"

#include <array>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>

namespace NS
{
    namespace UI
    {
        class ImageRect;
    }
}

//! リザルトの画面。明けきった後にクリアの文字を弾ませて出し、Game の記録の経過時間を 0 から数え上げ、ミスの回数、
//! 決定の案内の順に出す。案内が出た後は、もう一度とタイトルへ戻るを上下で選び、決定でワイプで暗転して、走ったコースか
//! タイトルのシーンを頼む
class ResultBoardActor : public NS::SceneActor
{
public:
    NS_REFLECT_CLASS(ResultBoardActor, NS::SceneActor)

    [[nodiscard]] ResultBoardParams& Params() noexcept { return *m_params; }
    [[nodiscard]] const ResultBoardParams& Params() const noexcept { return *m_params; }

    //! 描いている経過時間とミスの回数の文字。ミスの回数は出すまで空
    [[nodiscard]] const std::string& TimeText() const noexcept { return m_timeText; }
    [[nodiscard]] const std::string& MissText() const noexcept { return m_missText; }

    //! クリアの文字と決定の案内の画像の部品
    [[nodiscard]] const NS::UI::ImageRect& ClearWidget() const noexcept { return *m_clear; }
    [[nodiscard]] const NS::UI::ImageRect& PromptWidget() const noexcept { return *m_prompt; }

    void OnStart() override;
    void OnEndPlay() override;

protected:
    void OnInit() override;
    void OnAssetsLoaded() override;
    void OnFixedUpdate() override;

private:
    // "00:00.00" の字の数と、ミスの回数の桁の上限
    static constexpr std::size_t TIME_CHARS = 8;
    static constexpr std::size_t MISS_CHARS = 3;

    //! 記録の文字を数字の部品の UV と表示に写す
    void ShowRecordText();

    //! 出し始めてからの固定フレーム数で、クリアの文字・記録の文字・決定の案内を置き直す
    void ShowPresentation();

    //! 出し始めてからの固定フレーム数が今の値になった時に鳴らす、クリアの音と刻みの音を頼む
    void PlayPresentationSounds();

    //! 決定の前の間だけ、上下の押しと左スティックで、走り直すかタイトルへ戻るかを選び直す
    void UpdateChoice();

    //! 決定の案内を出す、出し始めてからの固定フレーム数
    [[nodiscard]] int PromptStartFrame() const noexcept;

    NS_SUBOBJ("Params", m_params);
    std::unique_ptr<ResultBoardParams> m_params;

    NS::UIActor m_screen;
    // 画像の部品は m_screen の木が持つ
    NS::UI::ImageRect* m_background = nullptr;
    NS::UI::ImageRect* m_clear = nullptr;
    NS::UI::ImageRect* m_timeLabel = nullptr;
    NS::UI::ImageRect* m_missLabel = nullptr;
    std::array<NS::UI::ImageRect*, TIME_CHARS> m_timeDigits{};
    std::array<NS::UI::ImageRect*, MISS_CHARS> m_missDigits{};
    NS::UI::ImageRect* m_prompt = nullptr;
    NS::UI::ImageRect* m_retry = nullptr;

    CourseRecord m_record;
    std::string m_timeText;
    std::string m_missText;
    // 数字の画像の横のピクセル数。読めていない時は 0
    int m_digitAtlasWidth = 0;
    // 明けきってから出し始めて進めた固定フレームの数。決定の案内を出す固定フレームで止める。
    // プレイの始まりに -1 (出し始める前) にし、プレイしていない間 (エディタの配置) は全部を出す
    int m_showFrame = std::numeric_limits<int>::max();
    // 決定の案内を出してから進めた固定フレームの数。決定の案内の明滅に使う
    int m_frame = 0;
    ScreenExit m_exit;
    // 真なら決定でコースを走り直し、偽ならタイトルへ戻る
    bool m_retrySelected = true;
    // 左スティックを倒したままの間は 1 回だけ選び直す
    bool m_choiceStickTilted = false;
};

namespace ResultBoardFunc
{
    //! 経過の秒を、1/100 秒に丸めた "分:秒.2 桁" にする。負・非数・無限は "00:00.00"、99:59.99 で止める
    [[nodiscard]] std::string FormatCourseTime(float seconds);

    //! ミスの回数を 0〜999 に収めた 10 進の文字にする
    [[nodiscard]] std::string FormatMisses(int misses);

    //! 数字の並びの画像 (0123456789:. の 12 字を同じ幅で横に並べた物) で、字 c の UV の四角。並びに無い字は nullopt。
    //! atlasWidth は画像の横のピクセル数で、0 以下 (読めていない) なら字の境目から内へ寄せない
    [[nodiscard]] std::optional<NS::Float4> DigitUvRect(char c, int atlasWidth) noexcept;
}
