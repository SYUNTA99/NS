#pragma once

#include "NSlib/CoreObject/ClassObjs/HitReaction.h"

#include <cstddef>
#include <string_view>
#include <vector>

namespace NS
{
    namespace Ed
    {
        //! 束へ足せる項目の種類 1 つ
        struct HitReactionKindOption
        {
            std::string_view typeName; // ファイルの種類の名前
            std::string_view label;    // エディタに出す名前
        };

        //! 束へ足せる項目の種類を、登録の順に返す
        //! 持ち主へ渡す項目 (Owner) は外す。値の名前は持ち主のコードが決め、インスペクタでは名前を足し引きできないため
        [[nodiscard]] std::vector<HitReactionKindOption> AddableHitReactionKinds();

        //! 欄が全部既定値の typeName の項目を、長さ 1 フレームで束の末尾に足し、行番号を返す
        //! 登録していない名前なら何もせず false を返す
        bool AddHitReactionEntry(HitReactionSet& set, std::string_view typeName, std::size_t& outRow);

        //! row の行の項目を消し、後ろの行を詰める。row が範囲外なら false を返す
        bool RemoveHitReactionEntry(HitReactionSet& set, std::size_t row) noexcept;
    } // namespace Ed
} // namespace NS
