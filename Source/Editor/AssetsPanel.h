#pragma once

#include "NSlib/Core/NonCopyable.h"

#include <string_view>
#include <string>
#include <vector>
#include <map>
#include <memory>

namespace NS
{
    namespace Gfx
    {
        class D3DRenderTarget;
        class D3DTexture;
    }
    namespace Ed
    {
        class EditorCtrl;

        class AssetsPanel : public NonCopyable
        {
        public:
            AssetsPanel();
            ~AssetsPanel();
            void Render(EditorCtrl& editor) noexcept;

        private:
            void RenderTree(std::string_view dir, EditorCtrl& editor) noexcept;
            void RenderFiles(const std::vector<std::string>& files, EditorCtrl& editor);
            void RenderTile(const std::string& file, EditorCtrl& editor, float width);
            void RenderSceneOpen(EditorCtrl& editor);
            void RenderCreateMenu(std::string_view directory, EditorCtrl& editor, bool onFolder);
            void RenderSceneCreate(EditorCtrl& editor);
            [[nodiscard]] bool OpenPendingScene(EditorCtrl& editor);
            const Gfx::D3DTexture* LoadThumbnail(const std::string& file);
            const Gfx::D3DTexture* LoadActorThumbnail(const std::string& file);

            struct ActorThumbnail;
            std::map<std::string, std::unique_ptr<ActorThumbnail>> m_actorThumbnails;
            std::map<std::string, std::unique_ptr<Gfx::D3DRenderTarget>> m_previews;
            std::string m_pendingSceneName;
            std::string m_sceneOpenError;
            std::string m_sceneCreateDirectory;
            std::string m_newSceneName;
            std::string m_sceneCreateError;
            bool m_sceneCreateRequested = false;
            bool m_revealSceneFolder = false;
        };
    }
}
