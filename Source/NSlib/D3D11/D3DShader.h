#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Types.h"
#include "NSlib/D3D11/D3dCommon.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{

    //! 空の後の段で読む、画面の深度のコピーと空のキューブマップのテクスチャのスロット
    inline constexpr uint SCENE_DEPTH_SLOT = 8;
    inline constexpr uint SKY_CUBE_SLOT = 9;
    inline constexpr uint SKY_SAMPLER_SLOT = 1;
    //! 平行光から見た深度のテクスチャと、それと比べるサンプラーのスロット。光を受ける面のシェーダが影に入っているかを読む
    inline constexpr uint SHADOW_MAP_SLOT = 10;
    inline constexpr uint SHADOW_SAMPLER_SLOT = 2;
    inline constexpr uint DRAW_CONSTANTS_SLOT = 0;
    //! ビューごとの定数 ViewConstants のスロット
    inline constexpr uint VIEW_CONSTANTS_SLOT = 3;
    //! 骨の行列の並び BonePalette のスロット
    inline constexpr uint BONE_PALETTE_SLOT = 1;
    //! 材質の値を書く定数バッファ MaterialParams のスロット
    inline constexpr uint MATERIAL_PARAMS_SLOT = 2;
    //! ゲーム側の動的定数バッファが自由に使える先頭スロット (b4..b13)
    inline constexpr uint FIRST_CUSTOM_CONSTANT_SLOT = 4;
    inline constexpr uint MAX_CONSTANT_BUFFER_SLOTS = 14;

    enum class ShaderParamType
    {
        Float,
        Float2,
        Float3,
        Float4,
        Int,
        Uint,
        Bool,
        Unsupported,
    };

    struct ShaderParam
    {
        std::string name;
        ShaderParamType type = ShaderParamType::Unsupported;
        uint offset = 0;
        uint size = 0;
        std::array<uint32, 4> initialBits{};
        bool used = false;
    };

    struct ShaderParamLayout
    {
        uint bufferSize = 0;
        std::vector<ShaderParam> params;
    };

    [[nodiscard]] std::optional<ShaderParamLayout> ReflectMaterialParams(std::span<const std::byte> bytecode);

    //! シェーダが影のテクスチャ (Common.hlsli の g_shadowMap) を読むか。使わない物はコンパイラが消すので、読む物だけが真になる
    [[nodiscard]] bool ReadsShadowMap(std::span<const std::byte> bytecode) noexcept;

    //! 頂点とピクセルの MaterialParams を 1 つにする
    [[nodiscard]] std::optional<ShaderParamLayout> MergeMaterialParams(const ShaderParamLayout& vertex,
                                                                       const ShaderParamLayout& pixel);

    enum class ShaderType
    {
        Unknown,
        Vertex,
        Pixel,
        Geometry,
        Hull,
        Domain,
        Compute,
    };

    //! D3DShader の作成と読み直しで、#include を先に探すフォルダを置き換える
    void SetShaderIncludeDirectories(std::vector<std::string> directories);

    //! hlslPath を entryPoint と target でコンパイルする
    [[nodiscard]] ComPtr<ID3DBlob> CompileShaderFile(std::string_view hlslPath,
                                                     const char* entryPoint,
                                                     const char* target,
                                                     std::span<const std::string> includeDirectories) noexcept;

    //! ファイル名からステージを判定して実行時にコンパイルするシェーダ
    class D3DShader : public NonCopyable
    {
    public:
        [[nodiscard]] static std::unique_ptr<D3DShader> Create(std::string_view hlslPath) noexcept;

        [[nodiscard]] bool IsValid() const noexcept;

        [[nodiscard]] bool IsUsingFallback() const noexcept;

        [[nodiscard]] ShaderType Type() const noexcept;

        [[nodiscard]] ID3D11DeviceChild* Native() const noexcept;

        [[nodiscard]] std::span<const std::byte> VertexShaderBytecode() const noexcept;

        [[nodiscard]] uint64 BytecodeId() const noexcept;

        [[nodiscard]] const ShaderParamLayout& MaterialParams() const noexcept;

        //! 影のテクスチャを読むピクセルシェーダか。光を受ける面だけが影を落とすので、影の段階で描く物を選ぶのに使う
        [[nodiscard]] bool ReadsShadowMap() const noexcept { return m_readsShadowMap; }

        [[nodiscard]] bool Reload(std::string_view hlslPath);

    private:
        D3DShader() noexcept = default;

        void TakeBytecode(ComPtr<ID3DBlob> bytecode, std::string_view hlslPath);

        ShaderType m_type = ShaderType::Unknown;
        ComPtr<ID3D11DeviceChild> m_shader;
        ComPtr<ID3DBlob> m_vsBytecode;
        ShaderParamLayout m_materialParams;
        uint64 m_bytecodeId = 0;
        bool m_readsShadowMap = false;
        bool m_fallback = false;
    };

}
