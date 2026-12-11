#include "NSlib/CoreObject/System/SceneRenderer.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/SubObjs/DirectionalLight.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/SubObjs/Shadow.h"
#include "NSlib/Core/Frustum.h"
#include "NSlib/CoreObject/Scene/SceneCamera.h"
#include "NSlib/CoreObject/System/UIDirector.h"
#include "NSlib/CoreObject/UIActor.h"
#include "NSlib/CoreRender/Outline.h"
#include "NSlib/CoreRender/Bloom.h"
#include "NSlib/CoreRender/DebugDraw.h"
#include "NSlib/CoreRender/EffectSystem.h"
#include "NSlib/CoreRender/ScreenOverlay.h"
#include "NSlib/CoreRender/RenderContext.h"
#include "NSlib/D3D11/D3DDevice.h"
#include "NSlib/CoreRender/ScreenPasses.h"
#include "NSlib/CoreRender/SceneDepthCopy.h"
#include "NSlib/CoreRender/ShadowMap.h"
#include "NSlib/CoreRender/Skybox.h"
#include "NSlib/D3D11/D3DBuffer.h"
#include "NSlib/D3D11/D3DCommandList.h"
#include "NSlib/CoreRender/DrawConstants.h"
#include "NSlib/D3D11/D3DCommonStates.h"
#include "NSlib/D3D11/D3DMaterial.h"
#include "NSlib/D3D11/D3DShader.h"
#include "NSlib/D3D11/D3DTexture.h"
#include "NSlib/Core/Windows/Clock.h"

#include <algorithm>
#include <string>
#include <utility>

namespace NS
{
    namespace
    {
        // 自分で光る物 (電球・遠景の板) は輪郭線の深度に入れず、線の後に描く。影を落とさない自機は光を受けるので入れない
        bool IsSelfLit(const DrawItem& item) noexcept
        {
            return item.material != nullptr && !item.material->IsLitByScene();
        }

        // 影のテクスチャの一辺のテクセル数と、カメラの注視点から写す範囲の半分の幅 (m)。1 テクセルは約 3 cm
        constexpr int SHADOW_MAP_RESOLUTION = 4096;
        constexpr float SHADOW_RADIUS = 60.0f;
        // 光の向きに写す深さ (m)。注視点の前後に半分ずつ取り、光の側の高い物も影を落とす
        constexpr float SHADOW_DEPTH = 300.0f;
        // 影の中で平行光を消す割合。1 にすると影の中が空と地面の色だけになって青く沈む
        constexpr float SHADOW_STRENGTH = 0.55f;
        // 遠くの面を空の色へ寄せる強さ。遠くても空と同じ色にはせず、形が残るようにする
        constexpr float HAZE_STRENGTH = 0.55f;
    }

    SceneRenderer::SceneRenderer() = default;

    SceneRenderer::~SceneRenderer() = default;

    void SceneRenderer::SetDevice(D3DDevice* device) noexcept
    {
        m_device = device;
        // 描画先は前の装置で作った物なので、差し替えたら作り直す
        m_viewPasses.clear();
        if (device == nullptr)
        {
            m_effects.reset();
            m_overlay.reset();
            m_skybox.reset();
            m_afterSkyDepth.reset();
            m_shadowMap.reset();
            m_viewConstants.reset();
            m_debugShapes.reset();
            m_shaders = BuiltinShaders{};
            return;
        }

        // 描く時は AssetManager を引かない決まりなので、差した時に 1 回だけ引いて描く段へ渡す
        m_shaders = AssetManager::Get().LoadBuiltinShaders();
        m_overlay = std::make_unique<ScreenOverlay>(device, m_shaders);
        m_skybox = std::make_unique<Skybox>(m_shaders);
        m_afterSkyDepth = std::make_unique<SceneDepthCopy>();
        m_shadowMap = std::make_unique<ShadowMap>(SHADOW_MAP_RESOLUTION);
        m_viewConstants = D3DBuffer::Create(MakeConstantBufferDesc(sizeof(ViewConstants)));
        if (!m_viewConstants->IsValid())
        {
            m_viewConstants.reset();
        }
        // 資源は今の装置の物なので、装置を差す度に作り直す
#if !defined(NS_SHIPPING)
        m_debugShapes = std::make_unique<DebugShapePass>(m_shaders);
#endif

        m_effects = std::make_unique<EffectSystem>();
    }

    void SceneRenderer::SetCustomConstant(uint slot, const void* data, std::size_t size, const void* source)
    {
        NS_ASSERT(slot >= FIRST_CUSTOM_CONSTANT_SLOT && slot < MAX_CONSTANT_BUFFER_SLOTS,
                  "スロットがカスタムの範囲 (b4..b13) の外");
        NS_ASSERT(data != nullptr && size > 0u && (size % 16u) == 0u, "データが空か 16 バイトの倍数でない");
        for (CustomConstantEntry& entry : m_customConstants)
        {
            if (entry.slot == slot)
            {
                entry.bytes.resize(size);
                std::memcpy(entry.bytes.data(), data, size);
                entry.source = source;
                return;
            }
        }
        CustomConstantEntry entry;
        entry.slot = slot;
        entry.bytes.resize(size);
        std::memcpy(entry.bytes.data(), data, size);
        entry.source = source;
        m_customConstants.push_back(std::move(entry));
    }

    void SceneRenderer::ClearCustomConstant(uint slot, const void* source) noexcept
    {
        NS_ASSERT(slot >= FIRST_CUSTOM_CONSTANT_SLOT && slot < MAX_CONSTANT_BUFFER_SLOTS,
                  "スロットがカスタムの範囲 (b4..b13) の外");
        std::erase_if(m_customConstants, [slot, source](const CustomConstantEntry& entry) {
            return entry.slot == slot && (source == nullptr || entry.source == source);
        });
    }

    std::span<const std::byte> SceneRenderer::CustomConstantBytes(uint slot) const noexcept
    {
        for (const CustomConstantEntry& entry : m_customConstants)
        {
            if (entry.slot == slot)
            {
                return entry.bytes;
            }
        }
        return {};
    }

    void SceneRenderer::Update()
    {
        m_sceneTimeSeconds += FrameTimer::FixedDelta();
        if (m_effects == nullptr)
        {
            return;
        }
        m_effects->Update(FrameTimer::FixedDelta());
    }

    namespace
    {
        template <typename Entries, typename Part>
        [[nodiscard]] std::size_t FindDrawEntry(const Entries& entries, const Part* part) noexcept
        {
            for (std::size_t i = 0; i < entries.size(); ++i)
            {
                if (entries[i].part == part)
                {
                    return i;
                }
            }
            return entries.size();
        }

        template <typename Entries, typename Part>
        void SetDrawEntryEnabled(Entries& entries, const Part* part, bool enabled) noexcept
        {
            const std::size_t index = FindDrawEntry(entries, part);
            if (index < entries.size())
            {
                entries[index].enabled = enabled;
            }
        }

        template <typename Entries>
        [[nodiscard]] std::size_t CountEnabled(const Entries& entries) noexcept
        {
            std::size_t count = 0;
            for (const typename Entries::value_type& entry : entries)
            {
                if (entry.enabled)
                {
                    ++count;
                }
            }
            return count;
        }
    }

    void SceneRenderer::RegisterModel(Model* model, const Transform* root)
    {
        NS_ASSERT(model != nullptr, "Model が null");
        NS_ASSERT(root != nullptr, "持ち主の根が null");
        if (model == nullptr || root == nullptr || FindDrawEntry(m_models, model) < m_models.size())
        {
            return;
        }
        m_models.push_back(DrawEntry<Model>{.part = model, .root = root, .order = m_nextOrder++});
    }

    void SceneRenderer::UnregisterModel(const Model* model) noexcept
    {
        std::erase_if(m_models, [model](const DrawEntry<Model>& entry) { return entry.part == model; });
        std::erase(m_bodyMask, model);
    }

    void SceneRenderer::SetModelEnabled(const Model* model, bool enabled) noexcept
    {
        NS_ASSERT(model != nullptr, "Model が null");
        SetDrawEntryEnabled(m_models, model, enabled);
    }

    void SceneRenderer::RegisterShadow(Shadow* shadow, const Transform* root)
    {
        NS_ASSERT(shadow != nullptr, "Shadow が null");
        NS_ASSERT(root != nullptr, "持ち主の根が null");
        if (shadow == nullptr || root == nullptr || FindDrawEntry(m_shadows, shadow) < m_shadows.size())
        {
            return;
        }
        m_shadows.push_back(DrawEntry<Shadow>{.part = shadow, .root = root, .order = m_nextOrder++});
    }

    void SceneRenderer::UnregisterShadow(const Shadow* shadow) noexcept
    {
        std::erase_if(m_shadows, [shadow](const DrawEntry<Shadow>& entry) { return entry.part == shadow; });
    }

    void SceneRenderer::SetShadowEnabled(const Shadow* shadow, bool enabled) noexcept
    {
        NS_ASSERT(shadow != nullptr, "Shadow が null");
        SetDrawEntryEnabled(m_shadows, shadow, enabled);
    }

    std::size_t SceneRenderer::EnabledModelCount() const noexcept { return CountEnabled(m_models); }

    std::size_t SceneRenderer::EnabledShadowCount() const noexcept { return CountEnabled(m_shadows); }

    void SceneRenderer::RegisterLight(DirectionalLight* light, const Transform* root)
    {
        NS_ASSERT(light != nullptr, "平行光が null");
        NS_ASSERT(root != nullptr, "持ち主の根が null");
        if (light == nullptr || root == nullptr)
        {
            return;
        }
        // 二重に積むと UnregisterLight が片方しか消さず、外したはずの光が残る
        if (std::any_of(
                m_lights.begin(), m_lights.end(), [light](const LightEntry& entry) { return entry.light == light; }))
        {
            return;
        }
        m_lights.push_back(LightEntry{.light = light, .root = root});
    }

    void SceneRenderer::UnregisterLight(const DirectionalLight* light) noexcept
    {
        std::erase_if(m_lights, [light](const LightEntry& entry) { return entry.light == light; });
    }

    void SceneRenderer::SetLightEnabled(const DirectionalLight* light, bool enabled) noexcept
    {
        NS_ASSERT(light != nullptr, "平行光が null");
        for (LightEntry& entry : m_lights)
        {
            if (entry.light == light)
            {
                entry.enabled = enabled;
            }
        }
    }

    std::size_t SceneRenderer::EnabledLightCount() const noexcept
    {
        return static_cast<std::size_t>(
            std::count_if(m_lights.begin(), m_lights.end(), [](const LightEntry& entry) { return entry.enabled; }));
    }

    void SceneRenderer::GatherVisible(const RenderContext& context, RenderPass pass)
    {
        const Frustum frustum = Frustum::FromViewProjection(context.viewProjection);
        m_visibleScratch.clear();
        const auto keep = [&](VisibleDraw::Kind kind, std::size_t index, const RenderBounds& bounds, uint64 order) {
            if (bounds.pass == pass && frustum.Intersects(bounds.bounds))
            {
                m_visibleScratch.push_back(VisibleDraw{.kind = kind,
                                                       .index = index,
                                                       .sortCenter = bounds.sortCenter,
                                                       .sortPriority = bounds.sortPriority,
                                                       .order = order});
            }
        };
        for (std::size_t i = 0; i < m_models.size(); ++i)
        {
            const DrawEntry<Model>& entry = m_models[i];
            if (!entry.enabled)
            {
                continue;
            }
            const Matrix root = entry.root->WorldMatrix();
            // コピーを書いた Model は、体とコピーの 2 つを積む
            keep(VisibleDraw::Kind::ModelBody, i, entry.part->Bounds(root), entry.order);
            if (entry.part->DrawsCopies())
            {
                keep(VisibleDraw::Kind::ModelCopies, i, entry.part->CopiesBounds(root), entry.order);
            }
        }
        for (std::size_t i = 0; i < m_shadows.size(); ++i)
        {
            const DrawEntry<Shadow>& entry = m_shadows[i];
            if (entry.enabled)
            {
                keep(VisibleDraw::Kind::Shadow, i, entry.part->Bounds(entry.root->WorldMatrix()), entry.order);
            }
        }

        if (pass != RenderPass::Transparent)
        {
            std::ranges::sort(m_visibleScratch, {}, &VisibleDraw::order);
            return;
        }
        const Vector3 camera = context.cameraPosition;
        std::ranges::sort(m_visibleScratch, [camera](const VisibleDraw& a, const VisibleDraw& b) noexcept {
            const float da = (a.sortCenter - camera).LengthSquared();
            const float db = (b.sortCenter - camera).LengthSquared();
            if (da != db)
            {
                return da > db;
            }
            if (a.sortPriority != b.sortPriority)
            {
                return a.sortPriority < b.sortPriority;
            }
            return a.order < b.order;
        });
    }

    void SceneRenderer::CollectPass(const RenderContext& context,
                                    RenderPass pass,
                                    std::vector<DrawItem>& out)
    {
        GatherVisible(context, pass);
        for (const VisibleDraw& visible : m_visibleScratch)
        {
            switch (visible.kind)
            {
                case VisibleDraw::Kind::ModelBody:
                {
                    const DrawEntry<Model>& entry = m_models[visible.index];
                    entry.part->Collect(context, entry.root->InterpolatedWorldMatrix(context.alpha), out);
                    break;
                }
                case VisibleDraw::Kind::ModelCopies:
                {
                    const DrawEntry<Model>& entry = m_models[visible.index];
                    entry.part->CollectCopies(context, entry.root->InterpolatedWorldMatrix(context.alpha), out);
                    break;
                }
                case VisibleDraw::Kind::Shadow:
                {
                    const DrawEntry<Shadow>& entry = m_shadows[visible.index];
                    entry.part->Collect(context, entry.root->InterpolatedWorldMatrix(context.alpha), out);
                    break;
                }
            }
        }
    }

    void SceneRenderer::IssueDrawScratch(const RenderContext& context)
    {
        if (context.device == nullptr)
        {
            return;
        }
        for (const DrawItem& item : m_drawScratch)
        {
            const bool suppress = item.suppressSceneCustomConstants && !m_customConstants.empty();
            if (suppress)
            {
                UnbindSceneCustomConstants();
            }
            IssueDrawItem(*context.device, item);
            if (suppress)
            {
                BindSceneCustomConstants();
            }
            else if (item.customConstant.data != nullptr)
            {
                for (const CustomConstantEntry& entry : m_customConstants)
                {
                    if (entry.slot == item.customConstant.slot)
                    {
                        context.device->BindCustomConstantBuffer(entry.slot, entry.bytes.data(), entry.bytes.size());
                        break;
                    }
                }
            }
        }
    }

    void SceneRenderer::DrawOpaque(const RenderContext& context)
    {
        m_drawScratch.clear();
        CollectPass(context, RenderPass::Opaque, m_drawScratch);
        m_selfLitScratch.clear();
        for (const DrawItem& item : m_drawScratch)
        {
            if (IsSelfLit(item))
            {
                m_selfLitScratch.push_back(item);
            }
        }
        std::erase_if(m_drawScratch, IsSelfLit);
        IssueDrawScratch(context);
    }

    void SceneRenderer::DrawSelfLitOpaque(const RenderContext& context)
    {
        m_drawScratch.swap(m_selfLitScratch);
        m_selfLitScratch.clear();
        IssueDrawScratch(context);
    }

    void SceneRenderer::DrawAfterSky(const RenderContext& context)
    {
        m_drawScratch.clear();
        CollectPass(context, RenderPass::AfterSky, m_drawScratch);
        if (m_drawScratch.empty())
        {
            return;
        }
        const SceneDepthCopy::CaptureResult depth = m_afterSkyDepth->Capture();
        // 描くたびに失敗するので、続いている間は 1 回だけ出す
        if (!depth.failure.empty() && !m_afterSkyDepthFailureLogged)
        {
            NS_LOG_ERROR("{} ({}x{})。深度なしで描く", depth.failure, depth.width, depth.height);
        }
        m_afterSkyDepthFailureLogged = !depth.failure.empty();
        D3DCommandList& commands = m_device->Commands();
        if (depth.texture != nullptr)
        {
            commands.PSSetShaderResource(*depth.texture, SCENE_DEPTH_SLOT);
        }
        IssueDrawScratch(context);
        commands.UnbindPixelShaderResources(SCENE_DEPTH_SLOT, 1);
    }

    void SceneRenderer::DrawTransparent(const RenderContext& context)
    {
        m_drawScratch.clear();
        CollectPass(context, RenderPass::Transparent, m_drawScratch);
        IssueDrawScratch(context);
    }

    void SceneRenderer::DrawOverlays(const RenderContext& context,
                                     UIDirector& ui,
                                     const ScreenFade& fade,
                                     ScreenPasses& screen)
    {
        DrawScreenItems(context, screen, true);
        ui.Draw(context);
        // 暗転は UIActor の描く順に依らず、全ての UI と光を覆う
        if (context.overlay != nullptr)
        {
            fade.Render(*context.overlay);
        }
    }

    RenderSettings SceneRenderer::ResolveSceneSettings(const RenderSettings& projectDefaults)
    {
        RenderSettings resolved = projectDefaults;
        for (const LightEntry& entry : m_lights)
        {
            if (!entry.enabled)
            {
                continue;
            }
            const DirectionalLight* light = entry.light;
            const Vector3 direction = light->Direction(entry.root->WorldMatrix());
            // 0 ベクトルはシェーダ側の正規化で拡散光が消えるため、上書きせず既定の lightDir に残す
            if (direction.LengthSquared() > 1e-6f)
            {
                resolved.lightDir = direction.ToFloat3();
            }
            else if (!m_warnedZeroLightDirection)
            {
                NS_LOG_WARN("平行光の Direction が 0。既定の向きで描く");
                m_warnedZeroLightDirection = true;
            }
            // 多灯合成を持たないので、後から登録した有効な 1 本が前の値を上書きする
            resolved.lightColor = light->Color().ToFloat3();
            resolved.ambientColor = light->Ambient().ToFloat3();
            resolved.groundColor = light->Ground().ToFloat3();
            resolved.exposure = light->Exposure();
        }
        return resolved;
    }

    void SceneRenderer::Render(SceneCamera& camera,
                               UIDirector& ui,
                               const ScreenFade& fade,
                               std::string_view skyboxPath,
                               float alpha)
    {
        if (m_device == nullptr)
        {
            return;
        }
        m_viewConstantsSent = 0;

        // ビュー列が空なら現描画先へ実カメラの視点で 1 回だけ描く
        if (m_sceneViews.empty())
        {
            RenderViewWithOverlays(camera, ui, fade, skyboxPath, SceneView{}, alpha, PassesForView(0));
            return;
        }

        for (std::size_t i = 0; i < m_sceneViews.size(); ++i)
        {
            const SceneView& view = m_sceneViews[i];
            m_device->BeginSceneView(view.target);
            RenderViewWithOverlays(camera, ui, fade, skyboxPath, view, alpha, PassesForView(i));
        }
    }

    const D3DTexture* SceneRenderer::BodyMaskShown(std::size_t viewIndex) const noexcept
    {
        if (viewIndex >= m_viewPasses.size())
        {
            return nullptr;
        }
        return m_viewPasses[viewIndex].screen->BodyMask();
    }

    void SceneRenderer::DrawBodyMask(const RenderContext& context,
                                     ScreenPasses& screen,
                                     std::span<const Model* const> models)
    {
        if (models.empty() || !screen.BeginBodyMask(*m_device))
        {
            screen.DropBodyMask();
            return;
        }
        m_bodyMaskItems.clear();
        for (const Model* model : models)
        {
            const std::size_t index = FindDrawEntry(m_models, model);
            if (index < m_models.size() && m_models[index].enabled)
            {
                model->Collect(context, m_models[index].root->InterpolatedWorldMatrix(context.alpha), m_bodyMaskItems);
            }
        }
        for (const DrawItem& item : m_bodyMaskItems)
        {
            screen.DrawBodyMaskItem(*m_device, item);
        }
        screen.EndBodyMask(*m_device);
    }

    void SceneRenderer::SetScreenItem(const void* source, SceneScreenItem item)
    {
        for (auto& entry : m_screenItems)
        {
            if (entry.first == source)
            {
                entry.second = std::move(item);
                return;
            }
        }
        m_screenItems.emplace_back(source, std::move(item));
    }

    void SceneRenderer::RemoveScreenItem(const void* source) noexcept
    {
        std::erase_if(m_screenItems, [source](const auto& entry) { return entry.first == source; });
    }

    int SceneRenderer::ActiveScreenFrames(std::string_view shaderPath) const noexcept
    {
        int remaining = 0;
        for (const auto& [source, item] : m_screenItems)
        {
            if (shaderPath.empty() || item.shaderPath == shaderPath)
            {
                remaining = std::max(remaining, item.totalFrames - item.elapsedFrame);
            }
        }
        return remaining;
    }

    void SceneRenderer::DrawScreenItems(const RenderContext& context, ScreenPasses& screen, bool beforeUI)
    {
        if (context.device == nullptr)
        {
            return;
        }
        const Size2D size = context.device->Size();
        for (const auto& entry : m_screenItems)
        {
            const SceneScreenItem& item = entry.second;
            if (item.beforeUI != beforeUI || item.totalFrames <= 0)
            {
                continue;
            }
            const D3DTexture* mask = nullptr;
            if (item.maskModel != nullptr)
            {
                const Model* models[] = {item.maskModel};
                DrawBodyMask(context, screen, models);
                mask = screen.BodyMask();
            }
            const D3DTexture* depth = item.depth && m_afterSkyDepth ? m_afterSkyDepth->Capture().texture : nullptr;
            ScreenPassCB constants{.originWorld = item.origin,
                                        .elapsedFrame = static_cast<float>(item.elapsedFrame),
                                        .totalFrames = static_cast<float>(item.totalFrames),
                                        .progress = static_cast<float>(item.elapsedFrame) / item.totalFrames,
                                        .scale = item.scale};
            Vector2 originPixel{};
            float w = 0.0f;
            if (TryProjectToPixels(context.viewProjection,
                                        Vector3{item.origin},
                                        static_cast<float>(size.width),
                                        static_cast<float>(size.height),
                                        originPixel,
                                        w))
            {
                constants.originPixel = originPixel.ToFloat2();
                constants.originValid = 1.0f;
            }
            (void)screen.ApplyPass(*context.device, item.shader, constants, item.params, mask, depth);
        }
    }

    void SceneRenderer::ApplyOutline(const CameraData& camera, Outline& outline)
    {
        if (!outline.IsValid() || m_afterSkyDepth == nullptr)
        {
            return;
        }
        const SceneDepthCopy::CaptureResult depth = m_afterSkyDepth->Capture();
        if (depth.texture == nullptr)
        {
            return;
        }
        const D3DTexture& depthTexture = *depth.texture;
        outline.Apply(*m_device,
                      depthTexture,
                      OutlineView{.nearPlane = camera.NearPlane(), .farPlane = camera.FarPlane()});
    }

    void SceneRenderer::DrawShadowMap(const RenderContext& context, const Vector3& focus)
    {
        m_shadowDrawn = false;
        if (m_shadowMap == nullptr || !m_shadowMap->IsValid() || m_viewConstants == nullptr)
        {
            return;
        }
        Vector3 lightDir{context.resolvedSettings.lightDir};
        if (IsNearlyZero(lightDir.LengthSquared()))
        {
            return;
        }
        lightDir.Normalize();
        m_shadowViewProj =
            MakeShadowViewProjection(lightDir, focus, SHADOW_RADIUS, SHADOW_DEPTH, m_shadowMap->Resolution());

        // 頂点シェーダは物ごとの行列を受け取らず ViewCB の viewProj だけで写すので、ViewCB ごと光の物に差し替える
        RenderContext lightContext = context;
        lightContext.viewProjection = m_shadowViewProj;
        lightContext.cameraPosition = focus - lightDir * (SHADOW_DEPTH * 0.5f);
        const ViewConstants view = MakeViewConstants(lightContext);
        m_device->Commands().UpdateSubresource(*m_viewConstants, &view, sizeof(view));
        BindViewConstants();

        m_drawScratch.clear();
        GatherVisible(lightContext, RenderPass::Opaque);
        for (const VisibleDraw& visible : m_visibleScratch)
        {
            if (visible.kind == VisibleDraw::Kind::Shadow)
            {
                continue;
            }
            const DrawEntry<Model>& entry = m_models[visible.index];
            const Matrix world = entry.root->InterpolatedWorldMatrix(context.alpha);
            if (visible.kind == VisibleDraw::Kind::ModelBody)
            {
                entry.part->Collect(lightContext, world, m_drawScratch);
            }
            else
            {
                entry.part->CollectCopies(lightContext, world, m_drawScratch);
            }
        }
        if (!m_shadowMap->Begin(*m_device))
        {
            return;
        }
        for (const DrawItem& item : m_drawScratch)
        {
            // 透ける物・隠れた所だけ描く物・光を受けない物 (電球・遠景の板・水) は影を落とさない
            if (item.blend == BlendMode::Opaque && !item.occludedOnly && item.material != nullptr &&
                item.material->CastsShadow())
            {
                m_shadowMap->Draw(*m_device, item);
            }
        }
        m_shadowMap->End(*m_device);
        m_shadowDrawn = true;
    }

    ViewConstants SceneRenderer::MakeViewConstants(const RenderContext& context) const
    {
        // context.resolvedSettings は project 既定に配置された平行光まで解決済
        const RenderSettings& settings = context.resolvedSettings;
        ViewConstants view{};
        view.viewProj = context.viewProjection.ToFloat4x4();
        Vector3 lightDir{settings.lightDir};
        lightDir.Normalize();
        view.lightDir = lightDir.ToFloat3();
        view.lightColor = settings.lightColor;
        view.ambientColor = settings.ambientColor;
        view.groundColor = settings.groundColor;
        view.exposure = settings.exposure;
        view.cameraPosition = context.cameraPosition.ToFloat3();
        view.sceneTimeSeconds = context.sceneTimeSeconds;
        return view;
    }

    void SceneRenderer::SendViewConstants(const RenderContext& context)
    {
        if (m_viewConstants == nullptr)
        {
            return;
        }
        ViewConstants view = MakeViewConstants(context);
        if (m_shadowDrawn)
        {
            view.shadowViewProj = m_shadowViewProj.ToFloat4x4();
            view.shadowStrength = SHADOW_STRENGTH;
            view.shadowTexelWorld = 2.0f * SHADOW_RADIUS / static_cast<float>(m_shadowMap->Resolution());
        }
        if (m_skybox != nullptr && m_skybox->Cubemap() != nullptr)
        {
            view.hazeStrength = HAZE_STRENGTH;
        }
        m_device->Commands().UpdateSubresource(*m_viewConstants, &view, sizeof(view));
        ++m_viewConstantsSent;
        BindViewConstants();
    }

    void SceneRenderer::BindShadowMap()
    {
        if (!m_shadowDrawn)
        {
            return;
        }
        D3DCommandList& commands = m_device->Commands();
        commands.PSSetShaderResource(*m_shadowMap->Texture(), SHADOW_MAP_SLOT);
        commands.PSSetSampler(m_device->States().ShadowCompare(), SHADOW_SAMPLER_SLOT);
    }

    void SceneRenderer::BindSkyCube()
    {
        if (m_skybox == nullptr)
        {
            return;
        }
        const D3DTexture* sky = m_skybox->Cubemap();
        if (sky == nullptr)
        {
            return;
        }
        D3DCommandList& commands = m_device->Commands();
        commands.PSSetShaderResource(*sky, SKY_CUBE_SLOT);
        commands.PSSetSampler(m_device->States().LinearClamp(), SKY_SAMPLER_SLOT);
    }

    void SceneRenderer::BindViewConstants()
    {
        if (m_viewConstants == nullptr)
        {
            return;
        }
        m_device->Commands().VSSetConstantBuffer(*m_viewConstants, VIEW_CONSTANTS_SLOT);
        m_device->Commands().PSSetConstantBuffer(*m_viewConstants, VIEW_CONSTANTS_SLOT);
        for (uint slot = FIRST_CUSTOM_CONSTANT_SLOT; slot < MAX_CONSTANT_BUFFER_SLOTS; ++slot)
        {
            m_device->UnbindCustomConstantBuffer(slot);
        }
        BindSceneCustomConstants();
    }

    void SceneRenderer::BindSceneCustomConstants()
    {
        if (m_device == nullptr)
        {
            return;
        }
        for (const CustomConstantEntry& entry : m_customConstants)
        {
            m_device->BindCustomConstantBuffer(entry.slot, entry.bytes.data(), entry.bytes.size());
        }
    }

    void SceneRenderer::UnbindSceneCustomConstants()
    {
        if (m_device == nullptr)
        {
            return;
        }
        for (const CustomConstantEntry& entry : m_customConstants)
        {
            m_device->UnbindCustomConstantBuffer(entry.slot);
        }
    }

    SceneRenderer::ViewPasses& SceneRenderer::PassesForView(std::size_t index)
    {
        while (m_viewPasses.size() <= index)
        {
            ViewPasses passes;
            passes.bloom = std::make_unique<Bloom>(BloomDesc{}, m_shaders);
            passes.outline = std::make_unique<Outline>(OutlineSettings{}, m_shaders);
            passes.screen = std::make_unique<ScreenPasses>(m_shaders);
            m_viewPasses.push_back(std::move(passes));
        }
        return m_viewPasses[index];
    }

    void SceneRenderer::RenderViewWithOverlays(SceneCamera& camera,
                                               UIDirector& ui,
                                               const ScreenFade& fade,
                                               std::string_view skyboxPath,
                                               const SceneView& view,
                                               float alpha,
                                               ViewPasses& passes)
    {
        const RenderContext ctx = RenderWorld(camera, skyboxPath, view.viewPose, alpha, passes);

#if !defined(NS_SHIPPING)
        m_debugShapes->Draw(*ctx.device, DebugDrawStepShapes(), ctx.viewProjection);

        // ビューの図形は、このビューの行列で積んで描いたらすぐ捨てる
        if (view.drawShapes)
        {
            m_viewShapes.Clear();
            view.drawShapes(m_viewShapes, ctx.viewProjection);
            m_debugShapes->Draw(*ctx.device, m_viewShapes, ctx.viewProjection);
            m_viewShapes.Clear();
        }
#endif

        DrawOverlays(ctx, ui, fade, *passes.screen);
    }

    RenderContext SceneRenderer::RenderWorld(SceneCamera& camera,
                                                      std::string_view skyboxPath,
                                                      const std::optional<CameraPose>& viewOverride,
                                                      float alpha,
                                                      ViewPasses& passes)
    {
        // 装置の現在サイズから毎回取り直し、リサイズとビュー切替に追従する
        camera.SetAspectRatioFromDevice(*m_device);

        RenderContext ctx{};
        ctx.device = m_device;
        ctx.overlay = m_overlay.get();
        ctx.alpha = alpha;
        ctx.sceneTimeSeconds = m_sceneTimeSeconds;

        CameraData overrideCamera{};
        const CameraData* viewCamera = &camera.Camera();
        if (viewOverride.has_value())
        {
            overrideCamera.SetPosition(viewOverride->position);
            overrideCamera.SetTarget(viewOverride->target);
            overrideCamera.SetUp(viewOverride->up);
            overrideCamera.SetFovY(viewOverride->fovY);
            overrideCamera.SetNearPlane(viewOverride->nearPlane);
            overrideCamera.SetFarPlane(viewOverride->farPlane);

            // aspect は関数の冒頭で device から取り直した実カメラの物をコピーする
            overrideCamera.SetAspectRatio(camera.Camera().AspectRatio());
            viewCamera = &overrideCamera;
        }
        ctx.viewProjection = viewCamera->ViewProjection();
        ctx.cameraPosition = viewCamera->Position();
        ctx.resolvedSettings = ResolveSceneSettings(RenderSettings{});
        DrawShadowMap(ctx, viewCamera->Target());
        SendViewConstants(ctx);
        BindShadowMap();
        BindSkyCube();

        // 物の色は ToDisplay の曲線で 1 未満に収めて書くので、にじむのは 1 を超えて書いたエフェクトだけ
        passes.bloom->BeginWorld(*m_device, m_device->ClearColor());
        DrawOpaque(ctx);
        m_skybox->Draw(*m_device, *viewCamera, skyboxPath);
        // 水・半透明・エフェクトは深度を書かないので、その前に引いて、線の上に水と光が重なるようにする
        ApplyOutline(*viewCamera, *passes.outline);
        DrawSelfLitOpaque(ctx);
        DrawAfterSky(ctx);
        DrawTransparent(ctx);
        if (m_effects != nullptr)
        {
            m_effects->Draw(*viewCamera, m_sceneTimeSeconds);
        }
        // 重ね描きとデバッグの線はにじませも歪ませもしないので、この後に今の描画先へ描く
        passes.bloom->EndWorld(*m_device);
        m_device->Commands().UnbindPixelShaderResources(SHADOW_MAP_SLOT, 1);
        BindViewConstants();
        DrawScreenItems(ctx, *passes.screen, false);
        DrawBodyMask(ctx, *passes.screen, m_bodyMask);
        return ctx;
    }
}
