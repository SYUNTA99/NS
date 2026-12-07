#pragma once

#include "NSlib/Core/Windows/Filesystem.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

//! 有効な間だけ Assets/Project.json を content に替え (無い時は消し)、終わりに元の中身へ戻す
class TestProjectFile
{
public:
    explicit TestProjectFile(std::optional<std::string_view> content)
        : m_path(NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets/Project.json")),
          m_existed(NS::OS::FileSystem::Exists(m_path)), m_original(NS::OS::FileSystem::ReadAllBytes(m_path))
    {
        // 元の中身を読めなかった時は、戻せないので触らない
        if (m_existed && !m_original)
        {
            ADD_FAILURE() << m_path << " を読めない";
            return;
        }
        if (content)
        {
            EXPECT_TRUE(Write(std::as_bytes(std::span{content->data(), content->size()})));
            return;
        }
        EXPECT_TRUE(Remove());
    }

    ~TestProjectFile()
    {
        if (m_original)
        {
            EXPECT_TRUE(Write(*m_original));
            return;
        }
        if (!m_existed)
        {
            EXPECT_TRUE(Remove());
        }
    }

    TestProjectFile(const TestProjectFile&) = delete;
    TestProjectFile& operator=(const TestProjectFile&) = delete;

private:
    // 書いた直後に、フォルダを監視する別の処理が開いて書けない・消せない事がある。
    // 戻せないと Project.json が壊れたまま残るので、待ってやり直す
    template <class Op> [[nodiscard]] static bool Retry(Op op)
    {
        constexpr int MAX_TRIES = 20;
        constexpr std::chrono::milliseconds RETRY_WAIT{50};
        for (int tryIndex = 0; tryIndex < MAX_TRIES; ++tryIndex)
        {
            if (op())
            {
                return true;
            }
            std::this_thread::sleep_for(RETRY_WAIT);
        }
        return false;
    }

    [[nodiscard]] bool Write(std::span<const std::byte> bytes) const
    {
        return Retry([this, bytes] { return NS::OS::FileSystem::WriteAllBytes(m_path, bytes); });
    }

    [[nodiscard]] bool Remove() const
    {
        return Retry([this] { return NS::OS::FileSystem::RemoveFile(m_path); });
    }

    std::string m_path;
    bool m_existed = false;
    std::optional<std::vector<std::byte>> m_original;
};
