#pragma once

#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"

#include <optional>

namespace NS
{
    namespace Ed
    {
        struct EditorAppearance
        {
            Color placementRowColor{0.30f, 0.85f, 0.60f, 0.22f};

            NS_REFLECT_BEGIN(EditorAppearance, void)
            NS_FIELD(placementRowColor, "placementRowColor", "シーンのファイルのアクターへ書く欄の地の色")
            NS_REFLECT_END_VALUE()
        };

        [[nodiscard]] inline std::optional<Color> FieldRowColor(const EditorAppearance& appearance,
                                                                const SceneActor* actor,
                                                                const FieldDesc& field) noexcept
        {
            NS_ASSERT(App, actor != nullptr, "FieldRowColor: アクターが null");
            if (FieldDestinationOf(actor, field) != FieldDestination::Scene)
            {
                return std::nullopt;
            }
            return appearance.placementRowColor;
        }
    }
}
