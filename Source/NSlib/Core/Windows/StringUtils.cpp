#include "NSlib/Core/Windows/StringUtils.h"

#include "NSlib/Core/Logger.h"

#include <limits>

#include <windows.h>

namespace NS
{
    namespace OS
    {
        std::wstring StringUtils::WideFromUtf8(std::string_view utf8)
        {
            if (utf8.empty())
            {
                return {};
            }

            if (utf8.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            {
                NS_LOG_ERROR("UTF-8 が長すぎて変換できない ({} バイト)", utf8.size());
                return {};
            }

            const int srcLen = static_cast<int>(utf8.size());
            const int dstLen = ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), srcLen, nullptr, 0);
            if (dstLen <= 0)
            {
                NS_LOG_ERROR("UTF-8 を UTF-16 へ変換できない ({})", ::GetLastError());
                return {};
            }

            std::wstring result(static_cast<std::size_t>(dstLen), L'\0');
            const int written =
                ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), srcLen, result.data(), dstLen);
            if (written != dstLen)
            {
                NS_LOG_ERROR(
                    "UTF-8 を変換し切れない ({} / {})", written, dstLen);
                return {};
            }
            return result;
        }

        std::string StringUtils::Utf8FromWide(std::wstring_view wide)
        {
            if (wide.empty())
            {
                return {};
            }

            if (wide.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            {
                NS_LOG_ERROR("UTF-16 が長すぎて変換できない ({} 文字)", wide.size());
                return {};
            }

            const int srcLen = static_cast<int>(wide.size());
            const int dstLen =
                ::WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(), srcLen, nullptr, 0, nullptr, nullptr);
            if (dstLen <= 0)
            {
                NS_LOG_ERROR("UTF-16 を UTF-8 へ変換できない ({})", ::GetLastError());
                return {};
            }

            std::string result(static_cast<std::size_t>(dstLen), '\0');
            const int written = ::WideCharToMultiByte(
                CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(), srcLen, result.data(), dstLen, nullptr, nullptr);

            if (written != dstLen)
            {
                NS_LOG_ERROR(
                    "UTF-16 を変換し切れない ({} / {})", written, dstLen);
                return {};
            }
            return result;
        }
    }
}
