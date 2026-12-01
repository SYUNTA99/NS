#pragma once

#include <string>
#include <string_view>

namespace NS
{
    namespace OS
    {
        //! 内部用のUTF-8と、Win32 API等のOS境界で要求されるワイド文字列を相互変換する
        class StringUtils
        {
        public:
            StringUtils() = delete;

            [[nodiscard]] static std::wstring WideFromUtf8(std::string_view utf8);

            [[nodiscard]] static std::string Utf8FromWide(std::wstring_view wide);
        };
    }
}
