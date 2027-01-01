#pragma once
#include <cstdint>

inline void* replaceTableEntries(uintptr_t* begin, uintptr_t* end, void const* method, void* original, void* hook) {
    void* found = nullptr;
    for (auto* p = begin; p + 1 < end; p++) {
        if (p[0] != reinterpret_cast<uintptr_t>(original) || p[1] != reinterpret_cast<uintptr_t>(method)) continue;
        __atomic_store_n(p, reinterpret_cast<uintptr_t>(hook), __ATOMIC_RELEASE);
        found = original;
    }
    return found;
}
