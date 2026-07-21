#pragma once

#include <cstdlib>

#ifdef assert
#undef assert
#endif

// Tests must remain active in Release, where the standard assert macro is
// compiled out by NDEBUG.
#define assert(condition) ((condition) ? static_cast<void>(0) : std::abort())
