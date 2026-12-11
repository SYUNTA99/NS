#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/SubObjs/VirtualCamera.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreRender/DebugDraw.h"
#include "NSlib/CoreRender/BuiltinShaders.h"
#include "NSlib/CoreRender/DrawItem.h"
#include "NSlib/CoreRender/RenderContext.h"
#include "NSlib/CoreRender/RenderSettings.h"
#include "NSlib/CoreRender/ScreenFade.h"

#include <array>
#include <cstddef>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace NS
{
    class Outline;
    class CameraData;
    class Bloom;
    class EffectSystem;
    class SceneDepthCopy;
    class ShadowMap;
    class D3DDevice;
    class D3DRenderTarget;
    class D3DBuffer;
    class ScreenPasses;
    class D3DTexture;
    class ScreenOverlay;
    class Skybox;
}

namespace NS
{
    class SceneCamera;
    class DirectionalLight;
    class Model;
    class Shadow;
    class Transform;
    class UIDirector;

    //! 指定の描画先へ指定の視点でシーンを描く単位
    struct SceneView
    {
        D3DRenderTarget* target = nullptr;
        std::optional<CameraPose> viewPose;

        std::function<void(DebugShapes&, const Matrix&)> drawShapes;
    };

    struct SceneScreenItem
    {
        const D3DShader* shader = nullptr;
        std::string shaderPath;
        std::vector<std::byte> params;
        Float3 origin{};
        const Model* maskModel = nullptr;
        int elapsedFrame = 0;
        int totalFrames = 1;
        float scale = 1.0f;
        bool beforeUI = false;
        bool depth = false;
    };

    class SceneRenderer : public NonCopyable
    {
    public:
        SceneRenderer();
        ~SceneRenderer();

        void SetDevice(D3DDevice* device) noexcept;

        [[nodiscard]] EffectSystem* Effects() const noexcept { return m_effects.get(); }

        [[nodiscard]] float SceneTimeSeconds() const noexcept { return m_sceneTimeSeconds; }

        [[nodiscard]] ScreenOverlay* Overlay() const noexcept { return m_overlay.get(); }

        void Update();

        void SetSceneViews(std::vector<SceneView> views) noexcept { m_sceneViews = std::move(views); }

        //! ゲーム側がシーン全体で使う動的定数バッファを b4..b13 へバインドする
        void SetCustomConstant(uint slot, const void* data, std::size_t size, const void* source = nullptr);
        template <typename T> void SetCustomConstant(uint slot, const T& value, const void* source = nullptr)
        {
            static_assert(std::is_trivially_copyable_v<T>, "カスタム定数バッファは trivially copyable 必須");
            static_assert((sizeof(T) % 16u) == 0u, "カスタム定数バッファは 16 バイト倍数必須");
            SetCustomConstant(slot, &value, sizeof(T), source);
        }
        void ClearCustomConstant(uint slot, const void* source = nullptr) noexcept;
        [[nodiscard]] std::span<const std::byte> CustomConstantBytes(uint slot) const noexcept;
        template <typename T> [[nodiscard]] std::optional<T> CustomConstantAs(uint slot) const noexcept
        {
            static_assert(std::is_trivially_copyable_v<T>, "カスタム定数バッファは trivially copyable 必須");
            const std::span<const std::byte> bytes = CustomConstantBytes(slot);
            if (bytes.size() != sizeof(T))
            {
                return std::nullopt;
            }
            T value{};
            std::memcpy(&value, bytes.data(), sizeof(T));
            return value;
        }

        void SetScreenItem(const void* source, SceneScreenItem item);
        void RemoveScreenItem(const void* source) noexcept;
        [[nodiscard]] int ActiveScreenFrames(std::string_view shaderPath = {}) const noexcept;

        void SetBodyMask(std::vector<const Model*> models) noexcept { m_bodyMask = std::move(models); }
        [[nodiscard]] const D3DTexture* BodyMaskShown(std::size_t viewIndex) const noexcept;

        void RegisterModel(Model* model, const Transform* root);
        void UnregisterModel(const Model* model) noexcept;
        void SetModelEnabled(const Model* model, bool enabled) noexcept;

        void RegisterShadow(Shadow* shadow, const Transform* root);
        void UnregisterShadow(const Shadow* shadow) noexcept;
        void SetShadowEnabled(const Shadow* shadow, bool enabled) noexcept;

        void RegisterLight(DirectionalLight* light, const Transform* root);
        void UnregisterLight(const DirectionalLight* light) noexcept;
        void SetLightEnabled(const DirectionalLight* light, bool enabled) noexcept;


        [[nodiscard]] std::size_t ModelCount() const noexcept { return m_models.size(); }
        [[nodiscard]] std::size_t ShadowCount() const noexcept { return m_shadows.size(); }
        [[nodiscard]] std::size_t LightCount() const noexcept { return m_lights.size(); }

        [[nodiscard]] std::size_t EnabledModelCount() const noexcept;
        [[nodiscard]] std::size_t EnabledShadowCount() const noexcept;
        [[nodiscard]] std::size_t EnabledLightCount() const noexcept;
        [[nodiscard]] std::size_t ViewConstantsSentCount() const noexcept { return m_viewConstantsSent; }

        void CollectPass(const RenderContext& context, RenderPass pass, std::vector<DrawItem>& out);

        void Render(SceneCamera& camera,
                    UIDirector& ui,
                    const ScreenFade& fade,
                    std::string_view skyboxPath,
                    float alpha);

        //! 光を受ける不透明の物を描き、自分で光る物 (電球・遠景の板) は DrawSelfLitOpaque へ回す
        void DrawOpaque(const RenderContext& context);
        //! 遮蔽の後に、DrawOpaque が回した自分で光る不透明の物を描く
        void DrawSelfLitOpaque(const RenderContext& context);
        void DrawAfterSky(const RenderContext& context);
        void DrawTransparent(const RenderContext& context);
        //! 白い光と、ui の画面を DrawOrder 昇順で描く
        void DrawOverlays(const RenderContext& context,
                          UIDirector& ui,
                          const ScreenFade& fade,
                          ScreenPasses& screen);

        [[nodiscard]] RenderSettings ResolveSceneSettings(const RenderSettings& projectDefaults);

    private:
        struct ViewPasses
        {
            std::unique_ptr<Bloom> bloom;
            std::unique_ptr<Outline> outline;
            std::unique_ptr<ScreenPasses> screen;
        };

        //! 1 ビュー分のシーンを描き、その上へデバッグ描画と DrawOverlays の白い光・UI・暗転を出す
        void RenderViewWithOverlays(SceneCamera& camera,
                                    UIDirector& ui,
                                    const ScreenFade& fade,
                                    std::string_view skyboxPath,
                                    const SceneView& view,
                                    float alpha,
                                    ViewPasses& passes);

        //! 不透明→空→半透明→エフェクトの順に 1 ビュー分を bloom の描画先へ描くにじみを足して今の描画先へ書き戻し、画面の段を掛ける
        [[nodiscard]] RenderContext RenderWorld(SceneCamera& camera,
                                                         std::string_view skyboxPath,
                                                         const std::optional<CameraPose>& viewOverride,
                                                         float alpha,
                                                         ViewPasses& passes);

        [[nodiscard]] ViewPasses& PassesForView(std::size_t index);

        void DrawBodyMask(const RenderContext& context,
                          ScreenPasses& screen,
                          std::span<const Model* const> models);
        void DrawScreenItems(const RenderContext& context, ScreenPasses& screen, bool beforeUI);
        void DrawShadowMap(const RenderContext& context, const Vector3& focus);
        void BindShadowMap();
        //! もやと水の映り込みが読む空のキューブマップを、世界を描き始める時に差す
        void BindSkyCube();
        void ApplyOutline(const CameraData& camera, Outline& outline);
        [[nodiscard]] ViewConstants MakeViewConstants(const RenderContext& context) const;
        void SendViewConstants(const RenderContext& context);
        void BindViewConstants();

        template <typename Part>
        struct DrawEntry
        {
            Part* part = nullptr;
            const Transform* root = nullptr;
            uint64 order = 0;
            bool enabled = true;
        };
        std::vector<DrawEntry<Model>> m_models;
        std::vector<DrawEntry<Shadow>> m_shadows;
        uint64 m_nextOrder = 0;

        struct VisibleDraw
        {
            enum class Kind : uint8
            {
                ModelBody,
                ModelCopies,
                Shadow,
            };
            Kind kind = Kind::ModelBody;
            std::size_t index = 0;
            Vector3 sortCenter{};
            int sortPriority = 0;
            uint64 order = 0;
        };
        std::vector<VisibleDraw> m_visibleScratch;
        std::vector<DrawItem> m_drawScratch;
        std::vector<DrawItem> m_selfLitScratch;

        void GatherVisible(const RenderContext& context, RenderPass pass);
        void IssueDrawScratch(const RenderContext& context);

        struct LightEntry
        {
            DirectionalLight* light = nullptr;
            const Transform* root = nullptr;
            bool enabled = true;
        };
        std::vector<LightEntry> m_lights;

        bool m_warnedZeroLightDirection = false;
        D3DDevice* m_device = nullptr;

        std::vector<SceneView> m_sceneViews;

        DebugShapes m_viewShapes;
        std::unique_ptr<DebugShapePass> m_debugShapes;

        std::unique_ptr<EffectSystem> m_effects;

        BuiltinShaders m_shaders{};
        std::vector<std::pair<const void*, SceneScreenItem>> m_screenItems;
        std::unique_ptr<ScreenOverlay> m_overlay;
        std::unique_ptr<Skybox> m_skybox;
        std::unique_ptr<SceneDepthCopy> m_afterSkyDepth;
        bool m_afterSkyDepthFailureLogged = false;
        std::unique_ptr<ShadowMap> m_shadowMap;
        Matrix m_shadowViewProj{};
        bool m_shadowDrawn = false;
        std::unique_ptr<D3DBuffer> m_viewConstants;
        std::size_t m_viewConstantsSent = 0;
        float m_sceneTimeSeconds = 0.0f;

        std::vector<ViewPasses> m_viewPasses;

        void BindSceneCustomConstants();
        void UnbindSceneCustomConstants();

        struct CustomConstantEntry
        {
            uint slot = 0;
            std::vector<std::byte> bytes;
            const void* source = nullptr;
        };
        std::vector<CustomConstantEntry> m_customConstants;
        std::vector<const Model*> m_bodyMask;
        std::vector<DrawItem> m_bodyMaskItems;
    };
}
