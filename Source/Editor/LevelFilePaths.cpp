#include "Editor/LevelFilePaths.h"

#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/CoreObject/Scene/SceneManager.h"

namespace NS
{
    namespace Ed
    {
        std::string StartLevelName() noexcept
        {
            return QualifyLevelPath(SanitizeLevelPath(SceneManager::ReadStartSceneName().value_or(std::string{})));
        }

        bool EnsureScenesDirectoryExists() noexcept
        {
            const std::string dir = FileSystem::Combine(FileSystem::ContentRoot(), "Assets/Scenes");
            if (FileSystem::Exists(dir))
            {
                return true;
            }
            if (!FileSystem::CreateDirectories(dir))
            {
                return false;
            }
            return true;
        }
    }
}
