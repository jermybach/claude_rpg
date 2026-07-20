#pragma once
// Engine-wide fundamental types. This header is includable from anywhere and
// must stay dependency-free (see docs/05 §STL boundary: <cstdint>/<cstddef> are blessed).
#include <cstdint>
#include <cstddef>

using u8  = uint8_t;   using u16 = uint16_t;  using u32 = uint32_t;  using u64 = uint64_t;
using i8  = int8_t;    using i16 = int16_t;   using i32 = int32_t;   using i64 = int64_t;
using f32 = float;     using f64 = double;
using usize = size_t;

inline constexpr u32 kInvalidIndex32 = 0xFFFFFFFFu;
inline constexpr u64 kInvalidIndex64 = 0xFFFFFFFFFFFFFFFFull;

#define SDLRPG_NO_COPY(T)  T(const T&) = delete; T& operator=(const T&) = delete
#define SDLRPG_NO_MOVE(T)  T(T&&) = delete; T& operator=(T&&) = delete
