#include "NSlib/CoreRender/DrawItem.h"

#include "NSlib/D3D11/D3DCommandList.h"
#include "NSlib/D3D11/D3DMaterial.h"
#include "NSlib/D3D11/D3DMesh.h"
#include "NSlib/D3D11/D3DDevice.h"
#include "NSlib/D3D11/D3DShader.h"

namespace NS
{
    namespace
    {
        void BindDrawItem(D3DDevice& device, const DrawItem& item) noexcept
        {
            D3DCommandList& cmd = device.Commands();
            item.material->CreateInputLayoutFor(*item.mesh);
            item.material->SetParams(device, item.constants);

            if (item.extraVsCb != nullptr)
            {
                if (item.extraVsData != nullptr && item.extraVsSize != 0)
                {
                    cmd.UpdateSubresource(*item.extraVsCb, item.extraVsData, item.extraVsSize);
                }
                cmd.VSSetConstantBuffer(*item.extraVsCb, item.extraVsSlot);
            }

            if (item.customConstant.data != nullptr && item.customConstant.size != 0)
            {
                device.BindCustomConstantBuffer(
                    item.customConstant.slot, item.customConstant.data, item.customConstant.size);
            }

            item.material->Bind(device);
        }

        void UnbindDrawItem(D3DDevice& device, const DrawItem& item) noexcept
        {
            if (item.customConstant.data != nullptr && item.customConstant.size != 0)
            {
                device.UnbindCustomConstantBuffer(item.customConstant.slot);
            }
        }
    }

    void IssueDrawItem(D3DDevice& device, const DrawItem& item) noexcept
    {
        if (item.mesh == nullptr || item.material == nullptr)
        {
            return;
        }

        D3DCommandList& cmd = device.Commands();

        if (item.occludedOnly)
        {
            cmd.SetPipeline(device.OccludedPipeline(item.twoSided));
        }
        else
        {
            cmd.SetPipeline(device.CommonPipeline(item.blend, item.twoSided));
        }
        BindDrawItem(device, item);
        DrawMesh(cmd, *item.mesh, item.indexStart, item.indexCount);
        UnbindDrawItem(device, item);
    }

    void IssueDrawItemWithPipeline(D3DDevice& device, const DrawItem& item, const D3DPipeline& pipeline) noexcept
    {
        if (item.mesh == nullptr || item.material == nullptr)
        {
            return;
        }

        D3DCommandList& cmd = device.Commands();
        cmd.SetPipeline(pipeline);
        BindDrawItem(device, item);
        DrawMesh(cmd, *item.mesh, item.indexStart, item.indexCount);
        UnbindDrawItem(device, item);
    }

    void IssueDrawItemWith(D3DDevice& device,
                           const DrawItem& item,
                           const D3DPipeline& pipeline,
                           const D3DShader& pixelShader) noexcept
    {
        if (item.mesh == nullptr || item.material == nullptr)
        {
            return;
        }

        D3DCommandList& cmd = device.Commands();
        cmd.SetPipeline(pipeline);
        BindDrawItem(device, item);
        cmd.PSSetShader(pixelShader);
        DrawMesh(cmd, *item.mesh, item.indexStart, item.indexCount);
        UnbindDrawItem(device, item);
    }
}
