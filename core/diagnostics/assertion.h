#pragma once
#include <cassert>
#define MEX_ASSERT(condition) assert(condition)
#define MEX_ASSERT_MSG(condition, message) do { (void)(message); assert(condition); } while (false)
#if defined(_DEBUG) || !defined(NDEBUG)
#define MEX_DEBUG_ASSERT(condition) assert(condition)
#else
#define MEX_DEBUG_ASSERT(condition) ((void)0)
#endif
