#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/D3D11/D3DCommandList.h"

#include <array>
#include <memory>

namespace NS
{
    class D3DDevice;
    class D3DPipeline;
    class D3DTexture;
    struct DrawItem;

    //! 平行光から見た正射影の行列。focus を真ん中に一辺 2*radius の四角を写し、光の向きには focus の前後 depth/2 ずつを 0〜1 の深度に写す
    //! 真ん中はテクセルの格子に寄せる。カメラが少し動くたびに格子がずれると、影の縁が毎フレームちらつく
    [[nodiscard]] Matrix MakeShadowViewProjection(const Vector3& lightDir,
                                                  const Vector3& focus,
                                                  float radius,
                                                  float depth,
                                                  int resolution) noexcept;

    //! 平行光から見た深度を描くテクスチャ。光を受ける面のシェーダがこれと比べて、ほかの物の影に入っているかを決める
    class ShadowMap : public NonCopyable
    {
    public:
        explicit ShadowMap(int resolution) noexcept;
        ~ShadowMap();

        [[nodiscard]] bool IsValid() const noexcept { return m_valid; }
        [[nodiscard]] int Resolution() const noexcept { return m_resolution; }

        //! 深度を消して描画先にする。今の描画先とビューポートは End で戻す
        [[nodiscard]] bool Begin(D3DDevice& device) noexcept;
        //! 物の材質のシェーダのまま、深度だけを書く。ピクセルを捨てる材質 (当たりだけの見えない面) は影を落とさない
        void Draw(D3DDevice& device, const DrawItem& item) noexcept;
        void End(D3DDevice& device) noexcept;

        [[nodiscard]] const D3DTexture* Texture() const noexcept;

    private:
        int m_resolution = 0;
        std::unique_ptr<D3DTexture> m_depth;
        std::array<std::unique_ptr<D3DPipeline>, 2> m_pipelines;
        SavedTargets m_saved;
        bool m_drawing = false;
        bool m_valid = false;
    };
}
