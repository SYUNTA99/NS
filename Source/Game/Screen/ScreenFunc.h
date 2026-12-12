#pragma once

#include "NSlib/Core/Math.h"

#include <string_view>

namespace NS
{
    class D3DTexture;
    namespace UI
    {
        class ImageRect;
    }
}

namespace ScreenFunc
{
    //! ContentRoot からの path の画像を AssetManager から取る。読めない時は owner の名前で ERROR を出し、
    //! D3DTexture が作った代わりの絵を返す。ContentRoot の外を指す時は ERROR を出して nullptr。
    //! path が空なら画像を置かない指定として、ERROR を出さずに nullptr を返す (ImageRect は何も描かない)
    [[nodiscard]] const NS::D3DTexture* LoadScreenTexture(std::string_view path, std::string_view owner);

    //! 画面の anchor の割合の点から offset ずらした所へ、image の同じ割合の点を合わせ、size の大きさにする。
    //! 単位は高さ 1080 の基準の画面
    void Place(NS::UI::ImageRect& image,
               const NS::Vector2& anchor,
               const NS::Vector2& offset,
               const NS::Vector2& size) noexcept;

    //! Place と同じ所に置いた image を、中心を動かさずに scale 倍の大きさにする
    void PlaceScaled(NS::UI::ImageRect& image,
                     const NS::Vector2& anchor,
                     const NS::Vector2& offset,
                     const NS::Vector2& size,
                     float scale) noexcept;

    //! 出始めの固定フレーム (frame 0) で startScale、frames で 1 になる倍率。途中で 1 を一度下回って戻る。
    //! frames が 0 以下か frame が frames 以上なら 1。startScale が非数なら 1
    [[nodiscard]] float BounceScale(int frame, int frames, float startScale) noexcept;

    //! frame 番目の固定フレームの不透明度。periodFrames ごとに 1 → minAlpha → 1 と cos で変わる。
    //! periodFrames が 0 以下か minAlpha が非数なら 1。minAlpha は 0〜1 に収める
    [[nodiscard]] float BlinkAlpha(int frame, int periodFrames, float minAlpha) noexcept;

    //! この固定フレームで決定 (Enter・Space・パッドの A・Start) を押したか
    [[nodiscard]] bool WasDecidePressed() noexcept;

    //! この固定フレームで、キーボード (Esc を除く)・マウスのボタン・パッドのボタンとトリガーのどれかを押したか
    [[nodiscard]] bool WasAnyPressed() noexcept;

    //! この固定フレームで、選ぶ項目を上へ (W・↑・パッドの十字の上) か下へ (S・↓・十字の下) 動かす押しをしたか
    [[nodiscard]] bool WasUpPressed() noexcept;
    [[nodiscard]] bool WasDownPressed() noexcept;
}
