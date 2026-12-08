#include "NSlib/D3D11/D3DDevice.h"
#include "NSlib/D3D11/D3DPipeline.h"
#include "NSlib/D3D11/CommonPipelines.h"

#include <gtest/gtest.h>

#include <memory>

// 装置の無い場ではパイプラインが無効になるので、作れなかった事を false で返す
TEST(CommonPipelines, ReportsFailureWhenAPipelineIsInvalid)
{
    ASSERT_EQ(NS::D3DDevice::Current(), nullptr);
    std::unique_ptr<NS::D3DPipeline> common[2][3];
    std::unique_ptr<NS::D3DPipeline> occluded[2];

    EXPECT_FALSE(NS::CreateCommonPipelines(common, occluded));
}
