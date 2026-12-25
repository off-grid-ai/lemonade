#include <lemon/process_memory.h>

namespace lemon {

// iPhone: every engine runs inside the app, so there is no engine process to measure on its own.
std::optional<uint64_t> sample_process_memory_bytes(int /*pid*/) {
    return std::nullopt;
}

} // namespace lemon
