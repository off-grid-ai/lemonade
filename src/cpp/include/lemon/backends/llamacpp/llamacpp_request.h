#pragma once

#include <nlohmann/json.hpp>

namespace lemon {
namespace backends {
namespace llamacpp {

nlohmann::json sanitize_tool_schema_limits(nlohmann::json request);

// Text OGAI-E adds to a chat: {"tools":...,"response_format":...} as the caller
// wrote them, before any JSON library sorted their keys.
inline constexpr const char* SENT_ORDER_FIELD = "ogai_sent_order";

// The request llama-server gets: tool schemas within its limits, and the two in
// the order of SENT_ORDER_FIELD when that holds the very same values. The field
// itself is always removed.
nlohmann::ordered_json request_for_llama_server(nlohmann::json request);

}  // namespace llamacpp
}  // namespace backends
}  // namespace lemon
