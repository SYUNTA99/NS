#pragma once

#include "Game/Player/PlayerVisualParams.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/Object.h"

#include <vector>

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

namespace ReboundFunc
{
    //! 矢印ごとに、軸と矢じりの 2 本を世界の座標の線で組む
    [[nodiscard]] bool BuildReboundArrowLines(const ReboundPreviewArrows& arrows,
                                              const ReboundPreviewLook& desc,
                                              std::vector<ReboundArrowLine>& outLines);
}

//! エアダッシュで当たる前に、反動で飛ぶ向きと曲げられる先を、開発中の確認用の矢印にして描くサブオブジェクト
class ReboundPreview : public NS::Object
{
public:
    void Show(const ReboundPreviewArrows& arrows);

    void Hide() noexcept;

    [[nodiscard]] const ReboundPreviewArrows* ShownArrows() const noexcept;

    void Draw();

    NS_REFLECT_CLASS(ReboundPreview, NS::Object)
    NS_GROUP("形");
    NS_SHARED("当て方の向きの矢印の長さ", m_desc.assignedLength);
    NS_SHARED("曲げられる先の矢印の長さ", m_desc.choiceLength);
    NS_SHARED("矢じりの長さの割合", m_desc.headLengthRatio);
    NS_SHARED("矢じりの開く角度", m_desc.headAngleDegrees);
    NS_GROUP("色");
    NS_SHARED("当て方の向きの矢印の色", m_desc.assignedColor);
    NS_SHARED("表の向きへ返る時の矢印の色", m_desc.assignedOnTableColor);
    NS_SHARED("曲げられる先の矢印の色", m_desc.choiceColor);

private:
    ReboundPreviewLook m_desc{};
    ReboundPreviewArrows m_shown{};
    bool m_hasShown = false;
    std::vector<ReboundArrowLine> m_lineScratch;
};
