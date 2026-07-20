#pragma once
#include "Core/CoreTypes.h"
#include <type_traits>

// Narrow helper namespace (allowed single-depth utility style, docs/05 §2).
namespace Hash {

inline constexpr u64 kFnvOffset = 0xCBF29CE484222325ull;
inline constexpr u64 kFnvPrime  = 0x100000001B3ull;

inline u64 Fnv1a64(const void* pData, usize cb)
{
    const u8* p = static_cast<const u8*>(pData);
    u64 h = kFnvOffset;
    for (usize i = 0; i < cb; ++i) { h ^= p[i]; h *= kFnvPrime; }
    return h;
}

inline u64 Fnv1a64(const char* sz)
{
    u64 h = kFnvOffset;
    while (*sz) { h ^= u8(*sz++); h *= kFnvPrime; }
    return h;
}

inline u64 Combine(u64 a, u64 b) { return a ^ (b + 0x9E3779B97F4A7C15ull + (a << 6) + (a >> 2)); }

} // namespace Hash

// HashOf: customization point used by THashMap. Overload for engine key types
// next to their definition (String.h adds String/StringView/Name overloads).
template <typename T>
u64 HashOf(const T& v)
{
    static_assert(std::is_integral_v<T> || std::is_enum_v<T> || std::is_pointer_v<T>,
                  "provide a HashOf overload for this key type");
    // Integer mix (splitmix64 finalizer) — identity hashes cluster badly with linear probing.
    u64 h = u64(v);
    h ^= h >> 30; h *= 0xBF58476D1CE4E5B9ull;
    h ^= h >> 27; h *= 0x94D049BB133111EBull;
    h ^= h >> 31;
    return h;
}
