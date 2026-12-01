#pragma once

#include "Editor/EditorAppearance.h"
#include "Editor/InspectorReflection.h"
#include "NSlib/Core/NonCopyable.h"

#include "NSlib/Core/Types.h"
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    class ActorList;
    class Material;
    class Mesh;
    class Object;
    namespace Gfx
    {
        class D3DRenderTarget;
        class Skybox;
    }
    namespace Ed
    {
        class EditorController;
        struct AssetPreviewItem;

        class InspectorPanel : public NonCopyable
        {
        public:
            InspectorPanel();
            ~InspectorPanel();
            void Render(EditorController& editor) noexcept;

        private:
            void DrawSceneSettings(EditorController& editor);
            void DrawSceneMusicButtons(EditorController& editor, bool playing);
            void TakeSceneMusicFrom(const EditorController& editor);
            bool DrawSkyboxPreview(std::string_view path);
            void DrawSelectedAsset(EditorController& editor, Object& asset);
            void DrawMaterialPreview(const Material& material);
            void DrawMeshPreview(const Mesh& mesh);
            void DrawAssetPreview(const AssetPreviewItem& item);
            void DrawActorFileChoice(const SceneActor* actor);

            std::unique_ptr<Gfx::D3DRenderTarget> m_assetPreview;
            std::unique_ptr<Gfx::D3DRenderTarget> m_environmentPreview;
            std::unique_ptr<Gfx::Skybox> m_skyboxPreview;
            std::string m_skyboxSource;
            std::string m_skyboxDraft;
            std::string m_skyboxPreviewPath;
            bool m_skyboxPreviewFailed = false;
            std::string m_musicSource;
            float m_musicVolumeSource = 0.0f;
            std::string m_musicDraft;
            float m_musicVolumeDraft = 0.0f;
            float m_soundDistanceSource = 0.0f;
            float m_soundDistanceDraft = 0.0f;
            std::string m_previewMeshPath;
            float m_previewYaw = 0.45f;
            float m_previewPitch = -0.15f;
            float m_previewZoom = 1.0f;
            char m_nameBuffer[64]{};
            uint32 m_nameId = 0;
            uint32 m_nameCommitId = 0;
            uint32 m_nameEditId = 0;
            char m_derivedNameBuffer[64]{};
            bool m_deriveRequested = false;
            uint32 m_actorFileTargetId = 0;
            EditorAppearance m_appearance;
        };

        [[nodiscard]] std::vector<ActorRefOption> MakeActorRefOptions(const ActorList& objects);
    }
}
