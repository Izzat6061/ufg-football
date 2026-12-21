// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <atomic>
namespace ufg {
// Callback-side gate bypasses deferred resource deletion and audio command queues.
inline std::atomic<bool> matchLoopsAudible{true};
}
