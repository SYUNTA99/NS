#pragma once

#if defined(NS_CORE_EXPORT)
#define NS_CORE_API __declspec(dllexport)
#else
#define NS_CORE_API __declspec(dllimport)
#endif
