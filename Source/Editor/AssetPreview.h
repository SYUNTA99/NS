#pragma once

#include "NSlib/CoreRender/DrawConstants.h"
#include "NSlib/CoreRender/DrawItem.h"

#include <optional>

namespace NS
{
    class Object;
    class D3DRenderTarget;
    namespace Ed
    {
        struct AssetPreviewPose
        {
            float yaw = 0.45f;
            float pitch = -0.15f;
            float zoom = 1.0f;
        };

        struct AssetPreviewItem
        {
            DrawItem item;
            ViewConstants view;
        };

        //! 材質は球、メッシュとアクターは全体が収まる形状表示を組む
        [[nodiscard]] std::optional<AssetPreviewItem> MakeAssetPreviewItem(
            const Object& asset, const AssetPreviewPose& pose = {});
        [[nodiscard]] bool RenderAssetPreview(D3DDevice& device,
                                               D3DRenderTarget& target,
                                               const AssetPreviewItem& preview) noexcept;
    }
}
