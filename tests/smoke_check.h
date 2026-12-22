#pragma once
#include <cstdio>
#include <cstdlib>

// Report test expectations as failed processes, not macOS crash reports.
// Engine assertions in other translation units retain their normal behavior.
#undef assert
#define assert(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition); \
        std::fflush(stderr); \
        std::_Exit(EXIT_FAILURE); \
    } \
} while (false)
