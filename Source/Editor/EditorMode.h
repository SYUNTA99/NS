#pragma once

#include "Editor/LevelFileBrowser.h"
#include "Editor/Undo/UndoStack.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"

#include <functional>
#include <vector>

namespace NS
{
    namespace OS
    {
        class Input;
        class InputPresses;
    }
}
namespace NS
{
    class Scene;
}
namespace NS
{
    namespace Ed
    {
        enum class CreateLevelResult : uint8
        {
            Created,
            BadPath,
            AlreadyExists,
            NotEditable,
            WriteFailed,
        };

        //! レベルを開く・保存する・アクターを作る・取り消す・未保存の版を数えるエディタの機能
        class EditorMode : public NonCopyable
        {
        public:
            //! 保存時に実体からシーンの JSON 文書を作る捕捉関数を差す
            void SetCaptureLevelFn(std::function<nlohmann::json()> fn) noexcept { m_captureLevel = std::move(fn); }

            void SetScene(Scene* scene) noexcept { m_scene = scene; }

            void SetLoadLevelFn(std::function<void(nlohmann::json&&)> fn) noexcept { m_loadLevel = std::move(fn); }

            void SetInput(OS::Input* input) noexcept { m_input = input; }

            void SetSceneEditableFn(std::function<bool()> fn) noexcept { m_sceneEditable = std::move(fn); }

            void SetUndoRedoSuppressed(bool suppressed) noexcept { m_undoRedoSuppressed = suppressed; }

            void Tick(bool editShortcutsBlocked, const OS::InputPresses& presses) noexcept;

            [[nodiscard]] const UndoStack& Undo() const noexcept { return m_undo; }
            [[nodiscard]] UndoStack& Undo() noexcept { return m_undo; }

            [[nodiscard]] std::vector<uint32> CreateActors(std::vector<nlohmann::json> objects);

            //! シーンを変えた後に 1 回呼び、編集の版を進める
            void MarkEdited() noexcept { ++m_editVersion; }
            [[nodiscard]] uint64 EditVersion() const noexcept { return m_editVersion; }
            [[nodiscard]] bool HasUnsavedChanges() const noexcept { return EditVersion() != m_savedEditVersion; }

            [[nodiscard]] const std::string& CurrentLevelName() const noexcept { return m_currentLevelName; }

            [[nodiscard]] bool IsLevelDirty() const noexcept { return m_levelDirty; }
            void ClearLevelDirty() noexcept { m_levelDirty = false; }

            void HandleSaveLoadInput(const OS::InputPresses& presses) noexcept;

            void RenderFileBrowser() noexcept;

            [[nodiscard]] bool SaveForQuit() noexcept;

            [[nodiscard]] std::string QuitSaveLevelName() const noexcept;

            bool OpenLevel(std::string_view name) noexcept;
            void SetSessionPath(std::string path) noexcept { m_sessionPath = std::move(path); }
            [[nodiscard]] bool OpenStartupLevel(std::string_view fallback) noexcept;
            [[nodiscard]] CreateLevelResult CreateLevel(std::string_view name) noexcept;

            bool PerformUndo() noexcept;
            bool PerformRedo() noexcept;
            [[nodiscard]] bool CanUndo() const noexcept { return m_undo.UndoSize() > 0; }
            [[nodiscard]] bool CanRedo() const noexcept { return m_undo.RedoSize() > 0; }

            void RequestSave() noexcept;
            void OpenSaveModal() noexcept { m_fileBrowser.OpenSaveModal(m_currentLevelName); }

        private:
            std::function<nlohmann::json()> m_captureLevel;
            Scene* m_scene = nullptr;
            std::function<void(nlohmann::json&&)> m_loadLevel;
            OS::Input* m_input = nullptr;

            std::function<bool()> m_sceneEditable;
            bool m_undoRedoSuppressed = false;
            bool m_levelDirty = true;

            UndoStack m_undo;
            LevelFileBrowser m_fileBrowser{};

            std::string m_currentLevelName;
            std::string m_sessionPath;
            bool m_bootLevelLoadFailed = false;
            uint64 m_editVersion = 0;
            uint64 m_savedEditVersion = 0; // 最後に保存 / 読込した時点の編集の版

            std::string m_statusMessage;
            bool m_statusError = false;
            float m_statusTimer = 0.0f;

            void HandleUndoRedoInput(const OS::InputPresses& presses) noexcept;

            [[nodiscard]] bool IsSceneEditable() const noexcept;

            [[nodiscard]] bool SaveLevelToName(std::string_view name) noexcept;
            void RememberCurrentLevel() const noexcept;
            void OverwriteCurrentLevel() noexcept;
        };
    }
}
