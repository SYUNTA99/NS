#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Windows/ComInitialization.h"
#include "NSlib/Core/Windows/Filesystem.h"

#include <windows.h>

#include <gtest/gtest.h>

int main(int argc, char** argv)
{
    // game.log と tests.log を物理分離するため、Tests 側はここで先に Init して logger 名を固定する
    ::NS::LoggerDesc desc;
    desc.logName = "tests";
    desc.logDirectory = ::NS::OS::FileSystem::Combine(::NS::OS::FileSystem::ContentRoot(), "build");
    ::NS::Logger::Init(desc);

    const ::NS::OS::ComInitialization com;

    ::testing::InitGoogleTest(&argc, argv);
    const int result = RUN_ALL_TESTS();
    ::NS::Logger::Shutdown();
    return result;
}
