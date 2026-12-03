#pragma once

#include "NSlib/Core/Windows/Filesystem.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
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
            EXPECT_TRUE(
                NS::OS::FileSystem::WriteAllBytes(m_path, std::as_bytes(std::span{content->data(), content->size()})));
            return;
        }
        EXPECT_TRUE(NS::OS::FileSystem::RemoveFile(m_path));
    }

    ~TestProjectFile()
    {
        if (m_original)
        {
            EXPECT_TRUE(NS::OS::FileSystem::WriteAllBytes(m_path, *m_original));
            return;
        }
        if (!m_existed)
        {
            (void)NS::OS::FileSystem::RemoveFile(m_path);
        }
    }

    TestProjectFile(const TestProjectFile&) = delete;
    TestProjectFile& operator=(const TestProjectFile&) = delete;

private:
    std::string m_path;
    bool m_existed = false;
    std::optional<std::vector<std::byte>> m_original;
};
