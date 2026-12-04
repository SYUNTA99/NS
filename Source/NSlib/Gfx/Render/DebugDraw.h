#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/OBB.h"
#include "NSlib/Core/Sphere.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Gfx/D3dCommon.h"

#include <cstddef>
#include <memory>
#include <vector>

namespace NS
{
    namespace Gfx
    {
        class D3DBuffer;
        class D3DDevice;
        class D3DPipeline;
        class D3DShader;
        struct BuiltinShaders;

        class DebugShapes
        {
        public:
            void Line(const Vector3& a, const Vector3& b, const Color& color);

            void ForegroundLine(const Vector3& a, const Vector3& b, const Color& color);

            void AABB(const NS::AABB& box, const Color& color);

            void OBB(const NS::OBB& obb, const Color& color);

            void Sphere(const NS::Sphere& sphere, const Color& color);

            void Circle(const Vector3& center, const Vector3& u, const Vector3& v, const Color& color);

            void Capsule(const Vector3& base, const Vector3& axis, float radius, const Color& color);

            //! 線より先に両面・深度テストなしで描画する半透明三角形を追加する
            void Triangle(const Vector3& a, const Vector3& b, const Vector3& c, const Color& color);

            void Clear() noexcept;

            [[nodiscard]] std::size_t VertexCount() const noexcept { return m_lines.size(); }

            [[nodiscard]] std::size_t FaceVertexCount() const noexcept { return m_faces.size(); }

            [[nodiscard]] std::size_t ForegroundVertexCount() const noexcept { return m_foregroundLines.size(); }

        private:
            friend class DebugShapePass;

            struct Vertex
            {
                Float3 position;
                Float4 color;
            };

            std::vector<Vertex> m_lines;
            std::vector<Vertex> m_foregroundLines;
            std::vector<Vertex> m_faces;
        };

        class DebugShapePass : public NonCopyable
        {
        public:
            explicit DebugShapePass(const BuiltinShaders& shaders) noexcept;
            ~DebugShapePass();

            [[nodiscard]] bool IsValid() const noexcept { return m_valid; }

            void Draw(D3DDevice& device, const DebugShapes& shapes, const Matrix& viewProjection) noexcept;

        private:
            void SelectInputLayout(const D3DShader& vertexShader) noexcept;

            D3DShader* m_vs = nullptr;
            D3DShader* m_ps = nullptr;
            std::unique_ptr<D3DBuffer> m_lineVb;
            std::unique_ptr<D3DBuffer> m_foregroundLineVb;
            std::unique_ptr<D3DBuffer> m_faceVb;
            std::unique_ptr<D3DBuffer> m_cb;
            std::unique_ptr<D3DPipeline> m_facePipeline;
            ComPtr<ID3D11InputLayout> m_inputLayout;
            uint64 m_layoutBytecodeId = 0;
            bool m_valid = false;
        };

        // DrawDebug〜は、固定ステップ単位の共有 DebugShapes へ図形を追加する
        void DrawDebugLine(const Vector3& a, const Vector3& b, const Color& color) noexcept;

        void DrawDebugForegroundLine(const Vector3& a, const Vector3& b, const Color& color) noexcept;

        void DrawDebugAABB(const AABB& box, const Color& color) noexcept;

        void DrawDebugOBB(const OBB& obb, const Color& color) noexcept;

        void DrawDebugSphere(const Sphere& sphere, const Color& color) noexcept;

        void DrawDebugCircle(const Vector3& center, const Vector3& u, const Vector3& v, const Color& color) noexcept;

        void DrawDebugCapsule(const Vector3& base, const Vector3& axis, float radius, const Color& color) noexcept;

        void BeginDebugDrawStep() noexcept;

        [[nodiscard]] const DebugShapes& DebugDrawStepShapes() noexcept;

        void ClearDebugDraw() noexcept;

        [[nodiscard]] std::size_t DebugDrawVertexCount() noexcept;

        //! 線より先に両面・深度テストなしで描画する半透明三角形を追加する
        void DrawDebugTriangle(const Vector3& a, const Vector3& b, const Vector3& c, const Color& color) noexcept;

        [[nodiscard]] std::size_t DebugDrawFaceVertexCount() noexcept;

        [[nodiscard]] std::size_t DebugDrawForegroundVertexCount() noexcept;
    }
}
