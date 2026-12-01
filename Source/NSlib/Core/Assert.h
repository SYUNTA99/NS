#pragma once

// マクロで NS_LOG_FATAL を使うので、勝手に include が消されないようにする
#include "NSlib/Core/Logger.h"

#if defined(NS_ENABLE_ASSERT) && NS_ENABLE_ASSERT

#define NS_ASSERT(cat, cond, ...)                                                                                      \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            NS_LOG_FATAL(cat, __VA_ARGS__);                                                                            \
        }                                                                                                              \
    }                                                                                                                  \
    while (false)

#else

#define NS_ASSERT(cat, cond, ...) ((void)0)

#endif
