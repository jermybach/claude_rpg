#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"

// Narrow helper namespace (docs/05 §2). Synchronous child processes — used by
// the import stack to drive external tools (slangc today, gltf2ozz at D13).
namespace Proc {
    // Runs a command line, blocks until exit. Returns false if the process
    // could not be started. outOutput = merged stdout+stderr.
    bool Run(StringView svCmdLine, i32& outExitCode, String& outOutput);
}
