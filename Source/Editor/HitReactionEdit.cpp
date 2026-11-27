#include "Editor/HitReactionEdit.h"

#include <utility>

namespace NS
{
    namespace Ed
    {
        namespace
        {
            constexpr std::string_view k_OwnerTypeName = "Owner";
        } // namespace

        std::vector<HitReactionKindOption> AddableHitReactionKinds()
        {
            std::vector<HitReactionKindOption> options;
            for (const HitReactionItemKind& kind : HitReactionItemRegistry::Get().Kinds())
            {
                if (kind.typeName == k_OwnerTypeName || kind.make == nullptr)
                {
                    continue;
                }
                // 名前は種類の型の文字列リテラルを指すので、作った値を捨てた後も読める
                const HitReactionItem sample = kind.make();
                options.push_back(HitReactionKindOption{.typeName = kind.typeName, .label = sample.Label()});
            }
            return options;
        }

        bool AddHitReactionEntry(HitReactionSet& set, std::string_view typeName, std::size_t& outRow)
        {
            const HitReactionItemKind* kind = HitReactionItemRegistry::Get().Find(typeName);
            if (kind == nullptr || kind->make == nullptr)
            {
                return false;
            }
            HitReactionEntry entry;
            entry.item = kind->make();
            set.entries.push_back(std::move(entry));
            outRow = set.entries.size() - 1;
            return true;
        }

        bool RemoveHitReactionEntry(HitReactionSet& set, std::size_t row) noexcept
        {
            if (row >= set.entries.size())
            {
                return false;
            }
            set.entries.erase(set.entries.begin() + static_cast<std::ptrdiff_t>(row));
            return true;
        }
    } // namespace Ed
} // namespace NS
