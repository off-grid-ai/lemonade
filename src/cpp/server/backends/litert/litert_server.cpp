#include "lemon/backends/litert/litert_server.h"

#include <filesystem>
#include <stdexcept>

#include "lemon/backends/litert/litert.h"
#include "lemon/error_types.h"
#include "lemon/model_types.h"
#include "lemon/runtime_config.h"
#include "lemon/server_process.h"
#include "lemon/utils/path_utils.h"
#include <lemon/utils/aixlog.hpp>

namespace fs = std::filesystem;
using namespace lemon::utils;

namespace lemon {
namespace backends {

namespace {

constexpr const char* kTag = "LiteRT";
// GPU and NPU compile or load their programs on the first start; later starts read the cache.
constexpr long kStartupTimeoutSeconds = 600;

std::string resolve_backend(std::string backend) {
    if (backend.empty() || backend == "auto") backend = "gpu";
    if (backend != "cpu" && backend != "gpu" && backend != "npu") {
        throw std::runtime_error("LiteRT-LM backend '" + backend + "' is not supported. Supported: cpu, gpu, npu");
    }
    return backend;
}

std::string platform_tag() {
#if defined(__ANDROID__)
    return "android-arm64";
#elif defined(__APPLE__)
    return "macos-arm64";
#elif defined(_WIN32)
    return "windows-x64";
#elif defined(__aarch64__)
    return "linux-arm64";
#else
    return "linux-x64";
#endif
}

}  // namespace

InstallParams LiteRtServer::get_install_params(const std::string& backend, const std::string& version) {
    resolve_backend(backend);
#if !defined(__ANDROID__)
    if (backend == "npu") throw std::runtime_error("LiteRT-LM NPU runs on Android phones only");
#endif
    InstallParams params;
    params.repo = "off-grid-ai/lemonade";
    params.filename = "litert-server-" + version + "-" + platform_tag() + ".zip";
    return params;
}

LiteRtServer::LiteRtServer(const std::string& log_level, ModelManager* model_manager, BackendManager* backend_manager)
    : OpenAIProxyServer("litert-server", log_level, model_manager, backend_manager) {}

LiteRtServer::~LiteRtServer() { unload(); }

void LiteRtServer::load(const std::string& model_name, const ModelInfo& model_info,
                        const RecipeOptions& options, bool do_not_upgrade) {
    (void)do_not_upgrade;
    const std::string backend = resolve_backend(options.get_option("litert_backend"));
    RuntimeConfig::validate_backend_choice("litert", backend);
    device_type_ = backend == "npu" ? DEVICE_NPU : backend == "gpu" ? DEVICE_GPU : DEVICE_CPU;

    if (backend_manager_ == nullptr) throw std::runtime_error("Backend manager is unavailable while installing litert");
    backend_manager_->install_backend(litert::spec()->recipe, backend);

    const std::string model_path = model_info.resolved_path();
    if (model_path.empty() || !fs::exists(path_from_utf8(model_path))) {
        throw std::runtime_error("The LiteRT-LM model is not downloaded: " + model_name);
    }

    const std::string exe = BackendUtils::get_backend_binary_path(*litert::spec(), backend);
    const fs::path bin_dir = path_from_utf8(exe).parent_path();
    // Never beside the program: an app's own folder may be read-only or signed. This grows to twice the model's size.
    const fs::path cache_dir = path_from_utf8(get_cache_dir()) / "litert";
    fs::create_directories(cache_dir);

    ServerCommand command;
    command.program = exe;
    command.port = choose_port();
    command.args = {"--model", model_path, "--backend", backend, "--host", "127.0.0.1",
                    "--port", std::to_string(command.port), "--cache-dir", path_to_utf8(cache_dir)};
    const int ctx_size = options.get_option("ctx_size");
    if (ctx_size > 0) {
        command.args.push_back("--max-tokens");
        command.args.push_back(std::to_string(ctx_size));
    }
    // The NPU dispatch libraries for the phone's chip ship beside the server.
    if (backend == "npu") {
        command.args.push_back("--dispatch-dir");
        command.args.push_back(path_to_utf8(bin_dir));
    }
    if (is_debug()) command.args.push_back("--verbose");
#if !defined(_WIN32)
    command.env.push_back({"LD_LIBRARY_PATH", path_to_utf8(bin_dir)});
    command.env.push_back({"ADSP_LIBRARY_PATH", path_to_utf8(bin_dir)});
#endif
    command.ready_endpoint = "/health";
    LOG(INFO, kTag) << "Starting litert-server (" << backend << ") on port " << command.port << std::endl;
    const bool inherit_output = log_level_ == "info" || is_debug();
    start_server(std::make_unique<NativeProcess>(ProcessOutput{inherit_output, true}, path_to_utf8(bin_dir)),
                 command, kStartupTimeoutSeconds);
}

void LiteRtServer::unload() { stop_server(); }

namespace litert {

std::unique_ptr<WrappedServer> create(const BackendContext& ctx) { return make_server<LiteRtServer>(ctx); }

const BackendSpec* spec() {
    static const BackendSpec kSpec(descriptor.recipe, descriptor.binary, LiteRtServer::get_install_params);
    return &kSpec;
}

const BackendOps* ops() { return default_backend_ops(); }

}  // namespace litert
}  // namespace backends
}  // namespace lemon
