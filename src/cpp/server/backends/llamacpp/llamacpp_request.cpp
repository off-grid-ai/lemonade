#include "lemon/backends/llamacpp/llamacpp_request.h"

#include <cmath>
#include <cstdint>
#include <string>

namespace lemon {
namespace backends {
namespace llamacpp {
namespace {

constexpr std::uint64_t GRAMMAR_REPETITION_LIMIT = 2000;

template <typename Json>
bool has_integer_value_at_least(const Json& value, std::uint64_t threshold) {
    if (value.is_number_unsigned()) {
        return value.template get<std::uint64_t>() >= threshold;
    }
    if (value.is_number_integer()) {
        return value.template get<std::int64_t>() >= static_cast<std::int64_t>(threshold);
    }
    if (!value.is_number_float()) return false;

    const double number = value.template get<double>();
    return std::isfinite(number) && number >= 0.0 && std::floor(number) == number &&
           number >= static_cast<double>(threshold);
}

template <typename Json>
void sanitize_schema(Json& schema) {
    if (schema.is_array()) {
        for (auto& value : schema) {
            sanitize_schema(value);
        }
        return;
    }
    if (!schema.is_object()) return;

    // llama.cpp rejects grammar repetitions at this threshold. Remove oversized
    // bounds instead of clamping them, which would reject valid tool arguments.
    // Remove this workaround once ggml-org/llama.cpp#17473 is fixed in pinned builds.
    for (const std::string key : {"minLength", "maxLength"}) {
        auto limit = schema.find(key);
        if (limit != schema.end() && has_integer_value_at_least(*limit, GRAMMAR_REPETITION_LIMIT)) {
            schema.erase(limit);
        }
    }

    // Array grammars emit the first item separately, so an item bound of N
    // produces a repetition bound of N - 1.
    for (const std::string key : {"minItems", "maxItems"}) {
        auto limit = schema.find(key);
        if (limit != schema.end() && has_integer_value_at_least(*limit, GRAMMAR_REPETITION_LIMIT + 1)) {
            schema.erase(limit);
        }
    }

    for (const std::string key : {
             "additionalItems",
             "additionalProperties",
             "allOf",
             "anyOf",
             "contains",
             "contentSchema",
             "else",
             "if",
             "items",
             "not",
             "oneOf",
             "prefixItems",
             "propertyNames",
             "then",
             "unevaluatedItems",
             "unevaluatedProperties",
         }) {
        auto subschema = schema.find(key);
        if (subschema != schema.end()) {
            sanitize_schema(*subschema);
        }
    }

    for (const std::string key : {
             "$defs",
             "definitions",
             "dependencies",
             "dependentSchemas",
             "patternProperties",
             "properties",
         }) {
        auto subschemas = schema.find(key);
        if (subschemas == schema.end() || !subschemas->is_object()) continue;
        for (auto& item : subschemas->items()) {
            sanitize_schema(item.value());
        }
    }
}

template <typename Json>
void sanitize_tools(Json& request) {
    auto tools = request.find("tools");
    if (tools == request.end() || !tools->is_array()) return;

    for (auto& tool : *tools) {
        if (!tool.is_object()) continue;

        auto parameters = tool.find("parameters");
        if (parameters != tool.end()) {
            sanitize_schema(*parameters);
        }

        auto function = tool.find("function");
        if (function == tool.end() || !function->is_object()) continue;

        parameters = function->find("parameters");
        if (parameters != function->end()) {
            sanitize_schema(*parameters);
        }
    }
}

// The ordered values, or an empty object when they are not the request's own.
nlohmann::ordered_json sent_order(const nlohmann::json& text, const nlohmann::json& request) {
    const auto none = nlohmann::ordered_json::object();
    if (!text.is_string()) return none;
    const auto sent = nlohmann::ordered_json::parse(text.get_ref<const std::string&>(), nullptr, false);
    if (!sent.is_object()) return none;

    std::size_t matched = 0;
    for (const std::string key : {"tools", "response_format"}) {
        const auto own = request.find(key);
        const auto ordered = sent.find(key);
        const bool has_own = own != request.end() && !own->is_null();
        if (has_own != (ordered != sent.end())) return none;
        if (!has_own) continue;
        if (nlohmann::json(*ordered) != *own) return none;
        ++matched;
    }
    return matched == sent.size() ? sent : none;
}

}  // namespace

nlohmann::json sanitize_tool_schema_limits(nlohmann::json request) {
    sanitize_tools(request);
    return request;
}

nlohmann::ordered_json request_for_llama_server(nlohmann::json request) {
    if (!request.is_object()) return request;
    nlohmann::ordered_json ordered = nlohmann::ordered_json::object();
    if (const auto field = request.find(SENT_ORDER_FIELD); field != request.end()) {
        ordered = sent_order(*field, request);
        request.erase(field);
    }
    nlohmann::ordered_json out(request);
    for (const auto& item : ordered.items()) {
        out[item.key()] = item.value();
    }
    sanitize_tools(out);
    return out;
}

}  // namespace llamacpp
}  // namespace backends
}  // namespace lemon
