#pragma once

#include "Editor/EditorActors.h"
#include "Editor/EditorCamera.h"
#include "Editor/EditorMode.h"
#include "Editor/GizmoEditor.h"
#include "Editor/PlacementCatalog.h"
#include "Editor/PlayControls.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Windows/InputReader.h"
#include "NSlib/CoreObject/SubObjs/VirtualCamera.h"

#include "NSlib/Core/Types.h"
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace GL
{
    namespace Level
    {
        class ThirdPersonFollow;
    }
}

namespace NS
{
    class SceneActor;
    class Transform;
    class CameraManager;
    class SceneCamera;
    class Object;
    class ActorList;
    class Scene;
    struct SceneView;
    class AssetManager;
    class Material;
    enum class FieldType;
    struct ActorActionInfo;
}

namespace NS
{
    namespace Gfx
    {
        class DebugShapes;
    }
}

namespace NS
{
    namespace Ed
    {
        class EditorController : public NonCopyable
        {
        public:
            explicit EditorController(Scene& scene) noexcept;
            ~EditorController();

            //! scene の OnStart 完了後に呼ぶ
            void Setup(std::string_view startLevelName);

            void Tick();

            void Render();

            void DrawSceneViewShapes(Gfx::DebugShapes& shapes, const Matrix& viewProjection) noexcept;

            //! scene 破棄の前に呼ぶ
            void Teardown();

            enum class Mode : uint8
            {
                Edit,
                Play
            };

            [[nodiscard]] Mode CurrentMode() const noexcept { return m_mode; }

            [[nodiscard]] bool IsSceneEditable() const noexcept;

            void SetEditShortcutsBlocked(bool blocked) noexcept { m_editShortcutsBlocked = blocked; }
            [[nodiscard]] bool EditShortcutsBlocked() const noexcept { return m_editShortcutsBlocked; }

            void EnterPlay() noexcept;

            void EnterEdit() noexcept;

            void RequestStepFrame() noexcept;

            void SetGameView(int x, int y, int width, int height, bool hovered) noexcept;
            void ClearGameView() noexcept;
            void HideGameView() noexcept;
            [[nodiscard]] ViewRect CurrentViewRect() const noexcept;

            void TickPlaySceneView(const EditorCameraInput& input) noexcept;

            [[nodiscard]] std::optional<CameraPose> SceneViewPose(bool previewing = false) noexcept;
            [[nodiscard]] std::optional<CameraPose> GameViewPose() noexcept;
            void SetSceneViews(std::vector<SceneView> views);

            [[nodiscard]] EditorMode& Editor() noexcept { return m_editor; }
            [[nodiscard]] const EditorMode& Editor() const noexcept { return m_editor; }
            [[nodiscard]] bool HasUnsavedSceneChanges() const noexcept;

            void SelectSceneSettings();
            [[nodiscard]] const std::string& SkyboxPath() const noexcept;
            bool SetSkyboxPath(std::string_view path);
            [[nodiscard]] const std::string& SceneMusic() const noexcept;
            [[nodiscard]] float SceneMusicVolume() const noexcept;
            [[nodiscard]] float SceneSoundFullVolumeDistance() const noexcept;
            bool SetSceneMusic(std::string_view music, float volume, float soundFullVolumeDistance);

            [[nodiscard]] bool PlayPaused() const noexcept;
            void TogglePlayPause() noexcept;

            void RecaptureCursorOnGameClick(bool gameViewClicked) noexcept;

            [[nodiscard]] const ActorList& Actors() const noexcept;

            void SelectActorById(uint32 id) noexcept;
            [[nodiscard]] uint32 SelectedActorId() const noexcept { return m_selectedActorId; }

            [[nodiscard]] const std::vector<uint32>& SelectedActorIds() const noexcept { return m_selectionIds; }
            [[nodiscard]] bool IsActorSelected(uint32 id) const noexcept;
            void ToggleActorSelection(uint32 id) noexcept;
            void SelectActors(std::vector<uint32> ids, uint32 primary) noexcept;

            [[nodiscard]] bool HasInspectableSelection() const noexcept;

            void BeginTransformEdit() noexcept;
            void CommitTransformEdit() noexcept;

            void BeginSubObjEdit() noexcept;
            void CommitSubObjEdit() noexcept;

            bool ReparentActor(uint32 child, uint32 parent);

            void MirrorPlayEditToBaseline(const SceneActor* actor, const SubObjInfo& row, std::string_view fieldName);

            [[nodiscard]] const nlohmann::json& PlayBaseline() const;

            void NoteFieldEdit(const SceneActor* actor, const SubObjInfo& row, std::string_view fieldName);

            void FinishFieldWrite(SceneActor* actor, FieldType writtenType);

            void PlaceItem(const PlacementItem& item);

            void AddMeshParts(std::string_view meshPath);

            [[nodiscard]] SceneActor* SelectedActor() noexcept;

            void RenameActor(uint32 id, std::string_view name);

            void DuplicateSelectedActor();

            //! 選択中のアクターを消し、取り消しの履歴へ 1 単位で積んでシーンを未保存にする
            void DeleteSelectedActor();

            void FocusSelectedInView() noexcept;

            bool ApplyMaterialToSelected(std::string_view matPath);

            void SelectAsset(std::string_view assetPath);
            [[nodiscard]] const std::string& SelectedAssetPath() const noexcept { return m_selectedAssetPath; }
            [[nodiscard]] bool IsAssetSelected(std::string_view assetPath) const;
            [[nodiscard]] Object* SelectedAsset();
            void MarkAssetEdited() noexcept;
            [[nodiscard]] bool HasUnsavedAssetWrites() const noexcept
            {
                return !m_unsavedActorFiles.empty() || !m_unsavedMaterialFiles.empty();
            }
            [[nodiscard]] bool SavePendingAssets();
            void NoteActorFileFieldEdit(const SubObjInfo& row, std::string_view fieldName);
            void CommitAssetEdit();

            //! actorFileName の .actor の名前の演出を sets に替えてファイルへ書き、取り消しの履歴へ積む
            void WriteActorFileActions(std::string_view actorFileName,
                                       const std::vector<ActorActionInfo>& actions,
                                       std::shared_ptr<std::set<std::string, std::less<>>> dirty);

            bool CreateDerivedActorFile(std::string_view baseName, std::string_view name);

            //! actorId のアクターのシーンの上書きのうち派生に書ける項目を、name の派生の .actorへ移し、アクターをその派生に切り替える派生は CreateDerivedActorFileと同じ形で作るので、移るのはシーンの上書きだけ
            //! WARN を出して何もしない
            bool DeriveActorFileFromActor(uint32 actorId, std::string_view name);

        private:
            //! actorFileName の .actor の文書に change を当て、変わっていればファイルへ書いて取り消しの履歴へ積む
            void PushActorFileChange(std::string_view actorFileName,
                                     const std::function<void(nlohmann::json&)>& change,
                                     std::string_view what,
                                     std::shared_ptr<std::set<std::string, std::less<>>> dirtyActions = {});

            void TickEdit(const OS::InputPresses& presses);
            void FocusLoadedScene() noexcept;

            void ApplyPlayCursor(PlayCursor cursor) noexcept;

            void DiscardPlayerPresses() noexcept;

            void LeavePlayForEdit();

            void CreateActorAndSelect(nlohmann::json object);

            void ClearAssetSelection();

            void RenderCameraGizmos(Gfx::DebugShapes& shapes, const Matrix& viewProjection, Size2D viewport) noexcept;
            void RenderCollisionWireframes(Gfx::DebugShapes& shapes, bool all) noexcept;

            void RenderSelectionOutlines(Gfx::DebugShapes& shapes) noexcept;
            void ResolveSelectionFromId() noexcept;

            void SetPrimarySelection(uint32 id) noexcept;

            void CaptureDragFollowers(const std::vector<uint32>& roots) noexcept;
            void CaptureEditBaselines(const std::vector<uint32>& ids);
            [[nodiscard]] std::vector<std::unique_ptr<ICommand>> TakeEditBaselineCommands();
            void ApplyDragToFollowers() noexcept;

            [[nodiscard]] GL::Level::ThirdPersonFollow* SelectedFollowCamera() noexcept;
            void SyncFollowCameraPoses();
            void ApplyFollowCameraGizmoDrag();
            void CaptureSelectionFromGizmo() noexcept;

            [[nodiscard]] CameraManager& Cameras() const noexcept;
            [[nodiscard]] SceneCamera& MainCamera() const noexcept;

            Scene& m_scene;

            ViewRect m_gameViewRect{};
            bool m_gameViewRectValid = false;
            bool m_gameViewHovered = false;
            bool m_gameViewHidden = false;

            EditorCamera m_editorCamera;

            CameraPose m_editBlendFrom{};
            float m_editBlendElapsed = 0.0f;
            bool m_editBlending = false;

            EditorMode m_editor{};
            Mode m_mode = Mode::Edit;

            GizmoEditor m_gizmo{};

            uint32 m_selectedActorId = k_NoActorId;
            std::vector<uint32> m_selectionIds;
            Transform* m_lastGizmoSelected = nullptr;

            struct DragFollower
            {
                uint32 id = 0;
                Matrix world{};
                // 主対象が始めの姿へ戻った時に、分解し直さずにそのまま戻す値
                Vector3 position{};
                Quaternion rotation{};
                Vector3 scale{};
            };
            std::vector<DragFollower> m_dragFollowers;
            Matrix m_dragPrimaryWorld{};
            uint32 m_dragPrimaryId = k_NoActorId;

            bool m_gizmoWasDragging = false;
            bool m_transformEditing = false;

            struct TransformEditBaseline
            {
                uint32 id = k_NoActorId;
                nlohmann::json snapshot;
                nlohmann::json fields;
            };
            std::vector<TransformEditBaseline> m_editBaselines;

            bool m_subObjEditing = false;
            bool m_subObjFollowing = false;
            uint32 m_subObjEditBaselineId = k_NoActorId;
            nlohmann::json m_subObjEditBaseline;

            std::optional<nlohmann::json> m_playBaseline;
            // このプレイの間に手編集を m_playBaseline へ書いたか
            bool m_playEdited = false;

            struct ActorFileEdit
            {
                uint32 actorId = k_NoActorId;
                const SubObjInfo* row = nullptr;
                std::string fieldName;
            };
            std::vector<ActorFileEdit> m_actorFileEdits;
            std::set<std::string> m_unsavedActorFiles;
            std::set<std::string> m_unsavedMaterialFiles;

            void CommitActorFileEdits();

            // アセットパネルで選んだ素材の ContentRoot からの相対パス
            std::string m_selectedAssetPath;
            bool m_assetEdited = false;

            bool m_editShortcutsBlocked = false;
            OS::InputReader m_inputReader;

            std::unique_ptr<SceneActor> m_actorFileDraft;
            nlohmann::json m_actorFileDraftSource;

            [[nodiscard]] SceneActor* SelectedActorFile();
        };

        //! material の値を、一時ファイルに書いてから filePath の .mat と置き換える
        [[nodiscard]] bool WriteMaterialFile(const AssetManager& assets,
                                             const Material& material,
                                             std::string_view filePath);
    }
}
