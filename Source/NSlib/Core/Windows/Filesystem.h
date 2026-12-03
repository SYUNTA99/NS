#pragma once

#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Types.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    namespace OS
    {
        class FileSystem
        {
        public:
            FileSystem() = delete;

            [[nodiscard]] static bool Exists(std::string_view path) noexcept;

            [[nodiscard]] static bool IsDirectory(std::string_view path) noexcept;

            [[nodiscard]] static std::optional<std::vector<std::byte>> ReadAllBytes(std::string_view path);

            [[nodiscard]] static bool WriteAllBytes(std::string_view path, std::span<const std::byte> bytes);

            [[nodiscard]] static bool ReplaceAllBytes(std::string_view path, std::span<const std::byte> bytes);

            [[nodiscard]] static bool RemoveFile(std::string_view path);

            [[nodiscard]] static bool RenameFile(std::string_view from, std::string_view to) noexcept;

            [[nodiscard]] static std::optional<uint64> FileSize(std::string_view path) noexcept;
            [[nodiscard]] static std::optional<uint64> LastWriteTime(std::string_view path) noexcept;

            [[nodiscard]] static std::optional<std::string> ReadAllText(std::string_view path);

            [[nodiscard]] static bool CreateDirectories(std::string_view path) noexcept;

            //! extension に先頭ドット込みの拡張子を指定して絞り込みができる
            [[nodiscard]] static std::vector<std::string> ListFiles(std::string_view dir,
                                                                    std::string_view extension = {});

            //! ListFiles の再帰版
            [[nodiscard]] static std::vector<std::string> ListFilesRecursive(std::string_view dir,
                                                                             std::string_view extension = {});

            [[nodiscard]] static std::vector<std::string> ListDirectories(std::string_view dir);

            [[nodiscard]] static std::string GetExeDirectory();

            [[nodiscard]] static std::string ContentRoot();

            [[nodiscard]] static std::optional<std::string> ResolveUnder(std::string_view base,
                                                                         std::string_view relative);

            //! path を base からの相対パスにし、区切りを / へ統一して返す
            [[nodiscard]] static std::optional<std::string> RelativeUnder(std::string_view base,
                                                                          std::string_view path);

            [[nodiscard]] static std::string Combine(std::string_view base, std::string_view relative);

            [[nodiscard]] static std::string Normalize(std::string_view path);

            [[nodiscard]] static std::string Extension(std::string_view path);

            [[nodiscard]] static std::string FileName(std::string_view path);

            [[nodiscard]] static std::string Stem(std::string_view path);

            [[nodiscard]] static std::string ParentDirectory(std::string_view path);
        };

        class FileAppender : public NonCopyable
        {
        public:
            explicit FileAppender(std::string_view path) noexcept;
            ~FileAppender() noexcept;

            [[nodiscard]] bool IsValid() const noexcept;

            [[nodiscard]] bool Append(std::span<const std::byte> bytes) noexcept;

        private:
            // Win32 の HANDLE と同じ型
            void* m_handle;
        };
    }
}
