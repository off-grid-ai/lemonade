#include "lemon/backends/anemll/anemll_server.h"

#include <filesystem>
#include <stdexcept>

#include "lemon/backends/anemll/anemll.h"
#include "lemon/backends/hf_cache_util.h"
#include "lemon/model_manager.h"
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

constexpr const char* kTag = "ANEMLL";
// Core ML compiles the model for the Neural Engine on its first load; later loads read the cache.
constexpr long kStartupTimeoutSeconds = 600;

void require_neural_engine(const std::string& backend) {
    if (!backend.empty() && backend != "auto" && backend != "ane") {
        throw std::runtime_error("ANEMLL backend '" + backend + "' is not supported. Supported: ane");
    }
#if !(defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__)))
    throw std::runtime_error("ANEMLL runs on Apple Silicon only (the Neural Engine)");
#endif
}

std::string repo_of(const std::string& checkpoint) {
    const auto separator = checkpoint.find(':');
    return separator == std::string::npos ? checkpoint : checkpoint.substr(0, separator);
}

}  // namespace

InstallParams AnemllServer::get_install_params(const std::string& backend, const std::string& version) {
    require_neural_engine(backend);
    InstallParams params;
    params.repo = "off-grid-ai/lemonade";
    params.filename = "anemll-server-" + version + "-macos-arm64.zip";
    return params;
}

AnemllServer::AnemllServer(const std::string& log_level, ModelManager* model_manager, BackendManager* backend_manager)
    : OpenAIProxyServer("anemll-server", log_level, model_manager, backend_manager) {}

AnemllServer::~AnemllServer() { unload(); }

void AnemllServer::load(const std::string& model_name, const ModelInfo& model_info,
                        const RecipeOptions& options, bool do_not_upgrade) {
    (void)do_not_upgrade;
    (void)options;
    require_neural_engine("ane");
    RuntimeConfig::validate_backend_choice("anemll", "ane");
    device_type_ = DEVICE_NPU;

    if (backend_manager_ == nullptr) throw std::runtime_error("Backend manager is unavailable while installing anemll");
    backend_manager_->install_backend(anemll::spec()->recipe, "ane");

    // An ANEMLL model is a folder of Core ML parts with meta.yaml at its top.
    const std::string checkpoint = model_info.checkpoint();
    if (checkpoint.empty()) throw std::runtime_error("Model checkpoint not found for: " + model_name);
    // A model given by path is that folder itself.
    const fs::path snapshot = model_info.source == local_origin::path
        ? path_from_utf8(checkpoint)
        : hf_cache::active_snapshot_path(path_from_utf8(model_manager_->get_hf_cache_dir()) /
              hf_cache::repo_id_to_cache_dir_name(repo_of(checkpoint), model_info.registry_source));
    std::error_code ec;
    const fs::path meta = snapshot / "meta.yaml";
    if (snapshot.empty() || !fs::exists(meta, ec)) {
        throw std::runtime_error("The ANEMLL model is not downloaded (no meta.yaml): " + model_name);
    }

    const std::string exe = BackendUtils::get_backend_binary_path(*anemll::spec(), "ane");
    ServerCommand command;
    command.program = exe;
    command.port = choose_port();
    command.args = {"--meta", path_to_utf8(meta), "--host", "127.0.0.1",
                    "--port", std::to_string(command.port), "--name", model_name};
    command.ready_endpoint = "/health";
    LOG(INFO, kTag) << "Starting anemll-server on port " << command.port << std::endl;
    const bool inherit_output = log_level_ == "info" || is_debug();
    start_server(std::make_unique<NativeProcess>(ProcessOutput{inherit_output, true},
                                                 path_to_utf8(path_from_utf8(exe).parent_path())),
                 command, kStartupTimeoutSeconds);
}

void AnemllServer::unload() { stop_server(); }

namespace anemll {

std::unique_ptr<WrappedServer> create(const BackendContext& ctx) { return make_server<AnemllServer>(ctx); }

const BackendSpec* spec() {
    static const BackendSpec kSpec(descriptor.recipe, descriptor.binary, AnemllServer::get_install_params);
    return &kSpec;
}

const BackendOps* ops() { return default_backend_ops(); }

}  // namespace anemll
}  // namespace backends
}  // namespace lemon
