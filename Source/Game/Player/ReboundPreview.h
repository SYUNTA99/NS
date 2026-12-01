#pragma once

#include "Game/Player/PlayerVisualParams.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Object.h"

#include <vector>

namespace GL
{
    namespace Level
    {
        struct ReboundPreviewArrows
        {
            NS::Vector3 origin{};
            NS::Vector3 assigned{};
            bool assignedOnTable = false;
            std::vector<NS::Vector3> choices;
        };

        struct ReboundArrowLine
        {
            NS::Vector3 start{};
            NS::Vector3 end{};
            NS::Color color{};
        };

        //! 矢印ごとに、軸と矢じりの 2 本を世界の座標の線で組む
        [[nodiscard]] bool BuildReboundArrowLines(const ReboundPreviewArrows& arrows,
                                                  const ReboundPreviewLook& desc,
                                                  std::vector<ReboundArrowLine>& outLines);

        //! エアダッシュで当たる前に、反動で飛ぶ向きと曲げられる先を、開発中の確認用の矢印にして描くサブオブジェクト
        class ReboundPreview : public NS::Object
        {
        public:
            void Show(const ReboundPreviewArrows& arrows);

            void Hide() noexcept;

            [[nodiscard]] const ReboundPreviewArrows* ShownArrows() const noexcept;

            void Draw();

            NS_REFLECT_BEGIN(ReboundPreview, NS::Object)
            NS_GROUP("形")
            NS_FIELD(m_desc.assignedLength, "当て方の向きの矢印の長さ")
            NS_FIELD(m_desc.choiceLength, "曲げられる先の矢印の長さ")
            NS_FIELD(m_desc.headLengthRatio, "矢じりの長さの割合")
            NS_FIELD(m_desc.headAngleDegrees, "矢じりの開く角度")
            NS_GROUP("色")
            NS_FIELD(m_desc.assignedColor, "当て方の向きの矢印の色")
            NS_FIELD(m_desc.assignedOnTableColor, "表の向きへ返る時の矢印の色")
            NS_FIELD(m_desc.choiceColor, "曲げられる先の矢印の色")
            NS_REFLECT_END()

        private:
            ReboundPreviewLook m_desc{};
            ReboundPreviewArrows m_shown{};
            bool m_hasShown = false;
            std::vector<ReboundArrowLine> m_lineScratch;
        };
    }
}
