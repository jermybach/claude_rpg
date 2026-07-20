#pragma once
#include "Core/CoreTypes.h"

// Narrow helper namespace (docs/05 §2). QPC on Windows.
namespace Time {
    f64 NowSeconds();          // monotonic, from first call
}
