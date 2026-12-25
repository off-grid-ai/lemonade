// OpenAI-compatible server over LiteRT-LM's C library. LiteRT-LM's own `litert-lm serve` is Python-only,
// which phones cannot run. The requested backend is the one used: if it cannot start, the server exits.

#include <atomic>
#include <chrono>
#include <ctime>
#include <memory>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <condition_variable>
#include <deque>

#include "httplib.h"
#include "nlohmann/json.hpp"

extern "C" {
#include "engine.h"
#include "conversation.h"
}

using json = nlohmann::json;

namespace {

struct Options {
    std::string model, backend = "cpu", host = "127.0.0.1", dispatch_dir, cache_dir;
    int port = 9379, max_tokens = 4096, threads = 0;
    bool verbose = false;
} opt;

LiteRtLmEngine* g_engine = nullptr;
std::mutex g_gen_mutex;  // the engine runs one conversation turn at a time
std::atomic<uint64_t> g_requests{0}, g_tokens{0};
std::string g_model_id;

[[noreturn]] void die(const std::string& why) {
    std::fprintf(stderr, "litert-server: %s\n", why.c_str());
    std::exit(1);
}

std::string basename_of(const std::string& p) {
    auto s = p.find_last_of("/\\");
    return s == std::string::npos ? p : p.substr(s + 1);
}

json to_litert_message(const json& m) {
    json out = {{"role", m.value("role", "user")}};
    const json& c = m.contains("content") ? m["content"] : json("");
    if (c.is_string()) {
        out["content"] = c;
    } else if (c.is_array()) {
        std::string text;
        for (const auto& part : c) {
            if (part.is_string()) text += part.get<std::string>();
            else if (part.value("type", "") == "text") text += part.value("text", "");
        }
        out["content"] = text;
    } else {
        out["content"] = "";
    }
    return out;
}

std::string text_of(const json& msg) {
    const json* c = msg.contains("content") ? &msg["content"] : nullptr;
    if (!c) return msg.is_string() ? msg.get<std::string>() : "";
    if (c->is_string()) return c->get<std::string>();
    std::string t;
    if (c->is_array())
        for (const auto& p : *c)
            if (p.is_object() && p.value("type", "text") == "text") t += p.value("text", "");
    return t;
}

struct Turn {
    LiteRtLmConversation* conv = nullptr;
    LiteRtLmConversationOptionalArgs* args = nullptr;
    std::string last_message;
    ~Turn() {
        if (args) litert_lm_conversation_optional_args_delete(args);
        if (conv) litert_lm_conversation_delete(conv);
    }
};

bool make_turn(const json& req, Turn& t, std::string& err) {
    const json& msgs = req.value("messages", json::array());
    if (!msgs.is_array() || msgs.empty()) { err = "messages must be a non-empty array"; return false; }
    json history = json::array();
    std::string system;
    for (size_t i = 0; i + 1 < msgs.size(); ++i) {
        if (msgs[i].value("role", "") == "system") system += text_of(to_litert_message(msgs[i]));
        else history.push_back(to_litert_message(msgs[i]));
    }
    t.last_message = to_litert_message(msgs.back()).dump();

    LiteRtLmConversationConfig* cfg = nullptr;
    if (litert_lm_conversation_config_create(&cfg) != kLiteRtLmStatusOk) { err = "config"; return false; }
    if (!system.empty()) litert_lm_conversation_config_set_system_message(cfg, system.c_str());
    if (!history.empty()) litert_lm_conversation_config_set_messages(cfg, history.dump().c_str());
    LiteRtLmSessionConfig* sc = nullptr;
    LiteRtLmSamplerParams* sp = nullptr;
    if (litert_lm_session_config_create(&sc) == kLiteRtLmStatusOk) {
        const bool sampling = req.contains("temperature") || req.contains("top_p") || req.contains("top_k");
        const float temperature = req.value("temperature", 1.0f);
        const auto type = temperature <= 0.0f ? kLiteRtLmSamplerTypeGreedy : kLiteRtLmSamplerTypeTopP;
        if (sampling && litert_lm_sampler_params_create(type, &sp) == kLiteRtLmStatusOk) {
            if (type == kLiteRtLmSamplerTypeTopP) {
                litert_lm_sampler_params_set_top_k(sp, req.value("top_k", 40));
                litert_lm_sampler_params_set_top_p(sp, req.value("top_p", 0.95f));
                litert_lm_sampler_params_set_temperature(sp, temperature);
            }
            if (req.contains("seed")) litert_lm_sampler_params_set_seed(sp, req["seed"].get<int>());
            litert_lm_session_config_set_sampler_params(sc, sp);
        }
        litert_lm_conversation_config_set_session_config(cfg, sc);
    }
    const auto st = litert_lm_conversation_create(g_engine, cfg, &t.conv);
    if (sp) litert_lm_sampler_params_delete(sp);
    if (sc) litert_lm_session_config_delete(sc);
    litert_lm_conversation_config_delete(cfg);
    if (st != kLiteRtLmStatusOk) { err = "conversation create failed: " + std::to_string((int)st); return false; }

    int max_out = req.value("max_completion_tokens", req.value("max_tokens", 0));
    if (max_out > 0 && litert_lm_conversation_optional_args_create(&t.args) == kLiteRtLmStatusOk)
        litert_lm_conversation_optional_args_set_max_output_tokens(t.args, max_out);
    return true;
}

json usage_from(const json& stats, size_t completion_chars) {
    json u = {{"completion_tokens_estimate", (completion_chars + 3) / 4}};
    if (!stats.is_null()) u["executor_stats"] = stats;
    return u;
}

json base_reply(const std::string& id, const char* object) {
    return {{"id", id}, {"object", object}, {"created", (long)std::time(nullptr)}, {"model", g_model_id},
            {"engine", "litert"}, {"accelerator", opt.backend}};
}

void handle_chat(const httplib::Request& hreq, httplib::Response& res) {
    json req;
    try { req = json::parse(hreq.body); } catch (...) {
        res.status = 400; res.set_content(R"({"error":{"message":"invalid JSON"}})", "application/json"); return;
    }
    auto turn = std::make_shared<Turn>();
    std::unique_lock<std::mutex> lock(g_gen_mutex);
    std::string err;
    if (!make_turn(req, *turn, err)) {
        res.status = 400; res.set_content(json{{"error", {{"message", err}}}}.dump(), "application/json"); return;
    }
    const std::string id = "chatcmpl-litert-" + std::to_string(++g_requests);
    res.set_header("X-Engine", "litert");
    res.set_header("X-Accelerator", opt.backend);

    if (!req.value("stream", false)) {
        LiteRtLmJsonResponse* r = nullptr;
        const auto st = litert_lm_conversation_send_message(turn->conv, turn->last_message.c_str(), nullptr,
                                                            turn->args, &r);
        if (st != kLiteRtLmStatusOk || !r) {
            res.status = 500;
            res.set_content(json{{"error", {{"message", "generation failed: " + std::to_string((int)st)}}}}.dump(),
                            "application/json");
            return;
        }
        const char* s = nullptr;
        litert_lm_json_response_get_string(r, &s);
        json rj = json::parse(s ? s : "{}", nullptr, false);
        litert_lm_json_response_delete(r);
        const std::string text = text_of(rj);
        g_tokens += (text.size() + 3) / 4;
        json out = base_reply(id, "chat.completion");
        out["choices"] = json::array({{{"index", 0},
                                       {"message", {{"role", "assistant"}, {"content", text}}},
                                       {"finish_reason", rj.value("finish_reason", "stop")}}});
        out["usage"] = usage_from(rj.contains("executor_stats") ? rj["executor_stats"] : json(), text.size());
        res.set_content(out.dump(), "application/json");
        return;
    }

    // Streaming: LiteRT-LM calls back from its own thread; chunks are queued and written as SSE.
    struct Stream {
        std::mutex m; std::condition_variable cv; std::deque<std::string> q; bool done = false;
        std::string finish = "stop"; json stats; size_t chars = 0;
    };
    auto stream = std::make_shared<Stream>();
    auto cb = [](void* data, const LiteRtLmStreamChunk* chunk) {
        auto* s = static_cast<Stream*>(data);
        const char* text = nullptr; const char* error = nullptr;
        litert_lm_stream_chunk_get_text(chunk, &text);
        litert_lm_stream_chunk_get_error(chunk, &error);
        std::lock_guard<std::mutex> g(s->m);
        if (text && *text) {
            json mj = json::parse(text, nullptr, false);
            std::string piece = mj.is_discarded() ? std::string(text) : text_of(mj);
            s->chars += piece.size();
            s->q.push_back(piece);
        } else {
            const char* fr = nullptr; const char* st = nullptr;
            litert_lm_stream_chunk_get_finish_reason(chunk, &fr);
            litert_lm_stream_chunk_get_executor_stats_json(chunk, &st);
            if (fr) s->finish = fr;
            if (st) s->stats = json::parse(st, nullptr, false);
            if (error && *error) s->finish = std::string("error: ") + error;
            s->done = true;
        }
        s->cv.notify_all();
    };
    const auto st = litert_lm_conversation_send_message_stream(turn->conv, turn->last_message.c_str(), nullptr,
                                                               turn->args, cb, stream.get());
    if (st != kLiteRtLmStatusOk) {
        res.status = 500;
        res.set_content(json{{"error", {{"message", "stream failed: " + std::to_string((int)st)}}}}.dump(),
                        "application/json");
        return;
    }
    lock.release();  // held until the stream ends, inside the provider below
    res.set_chunked_content_provider("text/event-stream",
        [turn, stream, id](size_t, httplib::DataSink& sink) {
            std::unique_lock<std::mutex> g(stream->m);
            stream->cv.wait(g, [&] { return !stream->q.empty() || stream->done; });
            while (!stream->q.empty()) {
                json c = base_reply(id, "chat.completion.chunk");
                c["choices"] = json::array({{{"index", 0}, {"delta", {{"content", stream->q.front()}}},
                                             {"finish_reason", nullptr}}});
                stream->q.pop_front();
                const std::string line = "data: " + c.dump() + "\n\n";
                if (!sink.write(line.data(), line.size())) return false;
            }
            if (stream->done) {
                json c = base_reply(id, "chat.completion.chunk");
                c["choices"] = json::array({{{"index", 0}, {"delta", json::object()},
                                             {"finish_reason", stream->finish}}});
                c["usage"] = usage_from(stream->stats, stream->chars);
                g_tokens += (stream->chars + 3) / 4;
                const std::string line = "data: " + c.dump() + "\n\ndata: [DONE]\n\n";
                sink.write(line.data(), line.size());
                sink.done();
            }
            return true;
        },
        [](bool) { g_gen_mutex.unlock(); });
}

void parse_args(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { if (i + 1 >= argc) die("missing value for " + a); return argv[++i]; };
        if (a == "--model" || a == "-m") opt.model = next();
        else if (a == "--backend") opt.backend = next();
        else if (a == "--host") opt.host = next();
        else if (a == "--port") opt.port = std::stoi(next());
        else if (a == "--dispatch-dir") opt.dispatch_dir = next();
        else if (a == "--cache-dir") opt.cache_dir = next();
        else if (a == "--max-tokens") opt.max_tokens = std::stoi(next());
        else if (a == "--threads") opt.threads = std::stoi(next());
        else if (a == "--verbose") opt.verbose = true;
        else die("unknown option " + a);
    }
    if (opt.model.empty()) die("--model is required");
    if (opt.backend != "cpu" && opt.backend != "gpu" && opt.backend != "npu") die("--backend must be cpu, gpu or npu");
}

}  // namespace

int main(int argc, char** argv) {
    parse_args(argc, argv);
    litert_lm_set_min_log_level(opt.verbose ? kLiteRtLmLogSeverityInfo : kLiteRtLmLogSeverityWarning);
    g_model_id = basename_of(opt.model);

    LiteRtLmEngineSettings* settings = nullptr;
    if (litert_lm_engine_settings_create(opt.model.c_str(), opt.backend.c_str(), nullptr, nullptr, &settings) !=
        kLiteRtLmStatusOk)
        die("cannot read model settings for " + opt.model + " on " + opt.backend);
    litert_lm_engine_settings_set_max_num_tokens(settings, opt.max_tokens);
    if (opt.threads > 0) litert_lm_engine_settings_set_num_threads(settings, opt.threads);
    if (!opt.cache_dir.empty()) litert_lm_engine_settings_set_cache_dir(settings, opt.cache_dir.c_str());
    if (!opt.dispatch_dir.empty()) litert_lm_engine_settings_set_litert_dispatch_lib_dir(settings, opt.dispatch_dir.c_str());

    const auto t0 = std::chrono::steady_clock::now();
    const auto st = litert_lm_engine_create(settings, &g_engine);
    litert_lm_engine_settings_delete(settings);
    if (st != kLiteRtLmStatusOk || !g_engine)
        die("the " + opt.backend + " backend did not start (status " + std::to_string((int)st) + "); not falling back");
    const double load_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::fprintf(stderr, "litert-server: engine=litert accelerator=%s model=%s loaded in %.1fs\n",
                 opt.backend.c_str(), g_model_id.c_str(), load_s);

    httplib::Server svr;
    svr.Get("/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(json{{"status", "ok"}, {"engine", "litert"}, {"accelerator", opt.backend}}.dump(),
                        "application/json");
    });
    svr.Get("/v1/models", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(json{{"object", "list"},
                             {"data", json::array({{{"id", g_model_id}, {"object", "model"}, {"owned_by", "litert"}}})}}
                            .dump(), "application/json");
    });
    svr.Get("/ran_on", [](const httplib::Request&, httplib::Response& res) {
        const std::string dev = "LiteRT-" + opt.backend;
        res.set_content(json{{dev, {{"ops", g_tokens.load()}, {"type", opt.backend},
                                    {"description", "LiteRT-LM " + opt.backend}}}}.dump(), "application/json");
    });
    svr.Post("/v1/chat/completions", handle_chat);
    svr.Post("/chat/completions", handle_chat);
    std::fprintf(stderr, "litert-server: listening on %s:%d\n", opt.host.c_str(), opt.port);
    if (!svr.listen(opt.host, opt.port)) die("cannot listen on " + opt.host + ":" + std::to_string(opt.port));
    litert_lm_engine_delete(g_engine);
    return 0;
}
