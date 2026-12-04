#include "NSlib/Gfx/Render/DebugDraw.h"
#include "NSlib/Gfx/detail/D3DDeviceAccess.h"
#include "NSlib/Core/Types.h"

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Core/OBB.h"
#include "NSlib/Core/Sphere.h"
#include "NSlib/Gfx/D3DBuffer.h"
#include "NSlib/Gfx/D3DCommandList.h"
#include "NSlib/Gfx/D3dCommon.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Gfx/D3DMesh.h"
#include "NSlib/Gfx/D3DPipeline.h"
#include "NSlib/Gfx/Render/BuiltinShaders.h"
#include "NSlib/Gfx/D3DShader.h"

namespace
{
    constexpr std::size_t k_MaxVertices = 4096;
    constexpr int k_CircleSegments = 12;
    constexpr std::size_t k_VertexStride = 28;

    constexpr std::size_t k_MaxFaceVertices = 38880;

    constexpr std::size_t k_MaxForegroundVertices = 512;

    // 出荷では描く処理と消す処理が無いので、図形を貯めない
#if defined(NS_SHIPPING)
    constexpr bool k_KeepShapes = false;
#else
    constexpr bool k_KeepShapes = true;
#endif

    template <class TVertex>
    void PushLineVertices(std::vector<TVertex>& lines, std::size_t capacity, const TVertex& a, const TVertex& b)
    {
        if constexpr (k_KeepShapes)
        {
            if (lines.size() + 2 > capacity)
            {
                lines.erase(lines.begin(), lines.begin() + 2);
            }
            lines.push_back(a);
            lines.push_back(b);
        }
    }

    NS::Gfx::DebugShapes& EditableStepShapes() noexcept
    {
        static NS::Gfx::DebugShapes g_stepShapes;
        return g_stepShapes;
    }
}

namespace NS
{
    namespace Gfx
    {
        void DebugShapes::Line(const Vector3& a, const Vector3& b, const Color& color)
        {
            const Float4 vertexColor = color.ToFloat4();
            PushLineVertices(m_lines, k_MaxVertices, Vertex{a.ToFloat3(), vertexColor}, Vertex{b.ToFloat3(), vertexColor});
        }

        void DebugShapes::ForegroundLine(const Vector3& a, const Vector3& b, const Color& color)
        {
            const Float4 vertexColor = color.ToFloat4();
            PushLineVertices(m_foregroundLines, k_MaxForegroundVertices,
                             Vertex{a.ToFloat3(), vertexColor}, Vertex{b.ToFloat3(), vertexColor});
        }

        void DebugShapes::AABB(const NS::AABB& box, const Color& color)
        {
            NS::OBB obb{};
            obb.center = box.Center;
            obb.halfExtentX = box.Extents.x;
            obb.halfExtentY = box.Extents.y;
            obb.halfExtentZ = box.Extents.z;
            OBB(obb, color);
        }

        void DebugShapes::OBB(const NS::OBB& obb, const Color& color)
        {
            const Vector3 ex = obb.axisX * obb.halfExtentX;
            const Vector3 ey = obb.axisY * obb.halfExtentY;
            const Vector3 ez = obb.axisZ * obb.halfExtentZ;

            const Vector3 c000 = obb.center - ex - ey - ez;
            const Vector3 c100 = obb.center + ex - ey - ez;
            const Vector3 c110 = obb.center + ex + ey - ez;
            const Vector3 c010 = obb.center - ex + ey - ez;
            const Vector3 c001 = obb.center - ex - ey + ez;
            const Vector3 c101 = obb.center + ex - ey + ez;
            const Vector3 c111 = obb.center + ex + ey + ez;
            const Vector3 c011 = obb.center - ex + ey + ez;

            Line(c000, c100, color);
            Line(c100, c110, color);
            Line(c110, c010, color);
            Line(c010, c000, color);

            Line(c001, c101, color);
            Line(c101, c111, color);
            Line(c111, c011, color);
            Line(c011, c001, color);

            Line(c000, c001, color);
            Line(c100, c101, color);
            Line(c110, c111, color);
            Line(c010, c011, color);
        }

        void DebugShapes::Sphere(const NS::Sphere& sphere, const Color& color)
        {
            const Vector3 rx{sphere.radius, 0.0f, 0.0f};
            const Vector3 ry{0.0f, sphere.radius, 0.0f};
            const Vector3 rz{0.0f, 0.0f, sphere.radius};

            Circle(sphere.center, rx, ry, color);
            Circle(sphere.center, ry, rz, color);
            Circle(sphere.center, rz, rx, color);
        }

        void DebugShapes::Circle(const Vector3& center,
                                 const Vector3& u,
                                 const Vector3& v,
                                 const Color& color)
        {
            constexpr float twoPi = 2.0f * k_Pi;
            Vector3 prev{};
            for (int i = 0; i <= k_CircleSegments; ++i)
            {
                const float t = (static_cast<float>(i) / k_CircleSegments) * twoPi;
                const float ca = std::cos(t);
                const float sa = std::sin(t);
                const Vector3 point{
                    center.x + u.x * ca + v.x * sa, center.y + u.y * ca + v.y * sa, center.z + u.z * ca + v.z * sa};
                if (i > 0)
                {
                    Line(prev, point, color);
                }
                prev = point;
            }
        }

        void DebugShapes::Capsule(const Vector3& base,
                                  const Vector3& axis,
                                  float radius,
                                  const Color& color)
        {
            const Vector3 top = base + axis;
            const Vector3 bottom = base - axis;

            Vector3 axisN = axis;
            if (axisN.Length() > 1e-6f)
            {
                axisN.Normalize();
            }

            Vector3 perpA{1.0f, 0.0f, 0.0f};
            if (std::abs(axisN.y) < 0.99f)
            {
                perpA = Vector3{0.0f, 1.0f, 0.0f};
            }

            perpA = perpA.Cross(axisN);
            if (perpA.Length() > 1e-6f)
            {
                perpA.Normalize();
            }
            const Vector3 perpB = axisN.Cross(perpA);

            const Vector3 uA = perpA * radius;
            const Vector3 uB = perpB * radius;
            Circle(top, uA, uB, color);
            Circle(bottom, uA, uB, color);

            const Vector3 dirs[4] = {uA, -uA, uB, -uB};
            for (const Vector3& d : dirs)
            {
                Line(bottom + d, top + d, color);
            }
        }

        void DebugShapes::Triangle(const Vector3& a,
                                   const Vector3& b,
                                   const Vector3& c,
                                   const Color& color)
        {
            if constexpr (k_KeepShapes)
            {
                if (m_faces.size() + 3 > k_MaxFaceVertices)
                {
                    m_faces.erase(m_faces.begin(), m_faces.begin() + 3);
                }
                const Float4 vertexColor = color.ToFloat4();
                m_faces.push_back({a.ToFloat3(), vertexColor});
                m_faces.push_back({b.ToFloat3(), vertexColor});
                m_faces.push_back({c.ToFloat3(), vertexColor});
            }
        }

        DebugShapePass::DebugShapePass(const BuiltinShaders& shaders) noexcept
            : m_vs(shaders.debugLineVs), m_ps(shaders.debugLinePs)
        {
            m_lineVb = D3DBuffer::Create(MakeVertexBufferDesc(nullptr, k_MaxVertices, k_VertexStride, D3D11_USAGE_DYNAMIC));
            m_foregroundLineVb = D3DBuffer::Create(
                MakeVertexBufferDesc(nullptr, k_MaxForegroundVertices, k_VertexStride, D3D11_USAGE_DYNAMIC));
            m_faceVb =
                D3DBuffer::Create(MakeVertexBufferDesc(nullptr, k_MaxFaceVertices, k_VertexStride, D3D11_USAGE_DYNAMIC));
            m_cb = D3DBuffer::Create(MakeConstantBufferDesc(sizeof(Float4x4)));
            if (!m_lineVb->IsValid() || !m_foregroundLineVb->IsValid() || !m_faceVb->IsValid() || !m_cb->IsValid())
            {
                NS_LOG_ERROR(Graphics, "DebugShapePass: VB / CB 構築失敗");
                return;
            }

            m_facePipeline = D3DPipeline::Create(
                D3DPipelineDesc{.cull = CullMode::None, .blend = BlendMode::Alpha, .depth = DepthMode::Disabled});
            if (!m_facePipeline->IsValid())
            {
                NS_LOG_ERROR(Graphics, "DebugShapePass: 面の D3DPipeline 構築失敗");
                return;
            }
            m_valid = true;
        }

        DebugShapePass::~DebugShapePass() = default;

        void DebugShapePass::SelectInputLayout(const D3DShader& vertexShader) noexcept
        {
            if (m_layoutBytecodeId == vertexShader.BytecodeId())
            {
                return;
            }
            m_layoutBytecodeId = vertexShader.BytecodeId();
            m_inputLayout.Reset();

            ID3D11Device* d3d11Device = detail::CurrentDevice();
            const std::span<const std::byte> bytecode = vertexShader.VertexShaderBytecode();
            if (d3d11Device == nullptr || bytecode.empty())
            {
                NS_LOG_ERROR(Graphics, "DebugShapePass: グローバル Device が無効か、VS バイトコードが空");
                return;
            }
            const D3D11_INPUT_ELEMENT_DESC layout[] = {
                {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
                {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
            };
            const HRESULT hr =
                d3d11Device->CreateInputLayout(layout, 2u, bytecode.data(), bytecode.size(), m_inputLayout.GetAddressOf());
            if (FAILED(hr))
            {
                NS_LOG_ERROR(Graphics, "DebugShapePass: CreateInputLayout 失敗 (hr=0x{:08X})", static_cast<uint>(hr));
                m_inputLayout.Reset();
            }
        }

        void DebugShapePass::Draw(D3DDevice& device, const DebugShapes& shapes, const Matrix& viewProjection) noexcept
        {
            static_assert(sizeof(DebugShapes::Vertex) == k_VertexStride,
                          "Vertex は POSITION(12) + COLOR(16) の 28 byte 前提");

            if (shapes.m_lines.empty() && shapes.m_foregroundLines.empty() && shapes.m_faces.empty())
            {
                return;
            }
            if (!m_valid || !IsUsable(m_vs) || !IsUsable(m_ps))
            {
                return;
            }
            D3DCommandList& cmd = device.Commands();
            if (cmd.Native() == nullptr)
            {
                return;
            }
            SelectInputLayout(*m_vs);
            if (m_inputLayout == nullptr)
            {
                return;
            }

            const Float4x4 constants = viewProjection.ToFloat4x4();
            cmd.UpdateSubresource(*m_cb, &constants, sizeof(constants));
            cmd.VSSetShader(*m_vs);
            cmd.PSSetShader(*m_ps);
            cmd.SetInputLayout(m_inputLayout.Get());
            cmd.VSSetConstantBuffer(*m_cb, k_DrawConstantsSlot);

            // 面を先に描く
            if (!shapes.m_faces.empty())
            {
                cmd.UpdateSubresource(*m_faceVb, shapes.m_faces.data(), shapes.m_faces.size() * sizeof(DebugShapes::Vertex));
                cmd.SetPipeline(*m_facePipeline);
                cmd.SetVertexBuffer(*m_faceVb, 0u);
                cmd.SetTopology(Topology::TriangleList);
                cmd.Draw(static_cast<uint>(shapes.m_faces.size()));
            }

            if (!shapes.m_lines.empty())
            {
                cmd.UpdateSubresource(*m_lineVb, shapes.m_lines.data(), shapes.m_lines.size() * sizeof(DebugShapes::Vertex));
                cmd.SetPipeline(device.CommonPipeline(BlendMode::Opaque));
                cmd.SetVertexBuffer(*m_lineVb, 0u);
                cmd.SetTopology(Topology::LineList);
                cmd.Draw(static_cast<uint>(shapes.m_lines.size()));
            }

            // 前に出す線は最後に、奥行きを比べずに描く
            if (!shapes.m_foregroundLines.empty())
            {
                cmd.UpdateSubresource(*m_foregroundLineVb,
                                      shapes.m_foregroundLines.data(),
                                      shapes.m_foregroundLines.size() * sizeof(DebugShapes::Vertex));
                cmd.SetPipeline(*m_facePipeline);
                cmd.SetVertexBuffer(*m_foregroundLineVb, 0u);
                cmd.SetTopology(Topology::LineList);
                cmd.Draw(static_cast<uint>(shapes.m_foregroundLines.size()));
            }
        }

        void DebugShapes::Clear() noexcept
        {
            m_lines.clear();
            m_foregroundLines.clear();
            m_faces.clear();
        }

        void DrawDebugLine(const Vector3& a, const Vector3& b, const Color& color) noexcept
        {
            EditableStepShapes().Line(a, b, color);
        }
        void DrawDebugForegroundLine(const Vector3& a, const Vector3& b, const Color& color) noexcept
        {
            EditableStepShapes().ForegroundLine(a, b, color);
        }
        void DrawDebugAABB(const AABB& box, const Color& color) noexcept { EditableStepShapes().AABB(box, color); }
        void DrawDebugOBB(const OBB& obb, const Color& color) noexcept { EditableStepShapes().OBB(obb, color); }
        void DrawDebugSphere(const Sphere& sphere, const Color& color) noexcept
        {
            EditableStepShapes().Sphere(sphere, color);
        }
        void DrawDebugCircle(const Vector3& center, const Vector3& u, const Vector3& v, const Color& color) noexcept
        {
            EditableStepShapes().Circle(center, u, v, color);
        }
        void DrawDebugCapsule(const Vector3& base, const Vector3& axis, float radius, const Color& color) noexcept
        {
            EditableStepShapes().Capsule(base, axis, radius, color);
        }
        const DebugShapes& DebugDrawStepShapes() noexcept { return EditableStepShapes(); }
        void BeginDebugDrawStep() noexcept { EditableStepShapes().Clear(); }
        void ClearDebugDraw() noexcept { EditableStepShapes().Clear(); }
        std::size_t DebugDrawVertexCount() noexcept { return EditableStepShapes().VertexCount(); }
        void DrawDebugTriangle(const Vector3& a, const Vector3& b, const Vector3& c, const Color& color) noexcept
        {
            EditableStepShapes().Triangle(a, b, c, color);
        }
        std::size_t DebugDrawFaceVertexCount() noexcept { return EditableStepShapes().FaceVertexCount(); }
        std::size_t DebugDrawForegroundVertexCount() noexcept { return EditableStepShapes().ForegroundVertexCount(); }
    }
}
