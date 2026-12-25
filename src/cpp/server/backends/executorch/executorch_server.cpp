#include "lemon/backends/executorch/executorch_server.h"

#include <filesystem>
#include <stdexcept>

#include "lemon/backends/executorch/executorch.h"
#include "lemon/error_types.h"
#include "lemon/model_types.h"
#include "lemon/server_process.h"
#include "lemon/utils/path_utils.h"
#include <lemon/utils/aixlog.hpp>

namespace fs = std::filesystem;
using namespace lemon::utils;

namespace lemon {
namespace backends {

namespace {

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

json text_unsupported() {
    return ErrorResponse::from_exception(
        UnsupportedOperationException("Text completion", "ExecuTorch voice models"));
}

}  // namespace

InstallParams ExecuTorchServer::get_install_params(const std::string& backend, const std::string& version) {
    if (backend != "cpu") throw std::runtime_error("Unknown ExecuTorch backend: " + backend);
    InstallParams params;
    params.repo = "off-grid-ai/lemonade";
    params.filename = "executorch-speech-" + version + "-" + platform_tag() + ".zip";
    return params;
}

ExecuTorchServer::ExecuTorchServer(const std::string& log_level, ModelManager* model_manager,
                                   BackendManager* backend_manager)
    : WrappedServer("executorch-speech", log_level, model_manager, backend_manager) {}

ExecuTorchServer::~ExecuTorchServer() { unload(); }

void ExecuTorchServer::load(const std::string& model_name, const ModelInfo& model_info,
                            const RecipeOptions& options, bool do_not_upgrade) {
    (void)options;
    (void)do_not_upgrade;
    if (backend_manager_ == nullptr) throw std::runtime_error("Backend manager is unavailable while installing executorch");
    backend_manager_->install_backend(executorch::spec()->recipe, "cpu");

    const std::string model_dir = model_info.resolved_path();
    if (model_dir.empty() || !fs::is_directory(path_from_utf8(model_dir))) {
        throw std::runtime_error("The ExecuTorch voices are not downloaded: " + model_name);
    }

    const std::string exe = BackendUtils::get_backend_binary_path(*executorch::spec(), "cpu");
    ServerCommand command;
    command.program = exe;
    command.port = choose_port();
    command.args = {"--port", std::to_string(command.port), "--host", "127.0.0.1", "--model-dir", model_dir,
                    "--voices", path_to_utf8(path_from_utf8(exe).parent_path() / "voices.json")};
    command.ready_endpoint = "/health";
    LOG(INFO, "ExecuTorch") << "Starting executorch-speech on port " << command.port << std::endl;
    const bool inherit_output = log_level_ == "info" || is_debug();
    start_server(std::make_unique<NativeProcess>(ProcessOutput{inherit_output, true}), command);
}

json ExecuTorchServer::chat_completion(const json&) { return text_unsupported(); }
json ExecuTorchServer::completion(const json&) { return text_unsupported(); }
json ExecuTorchServer::responses(const json&) { return text_unsupported(); }

void ExecuTorchServer::audio_speech(const json& request, httplib::DataSink& sink) {
    forward_streaming_request("/v1/audio/speech", request.dump(), sink, false);
}

namespace executorch {

std::unique_ptr<WrappedServer> create(const BackendContext& ctx) { return make_server<ExecuTorchServer>(ctx); }

const BackendSpec* spec() {
    static const BackendSpec kSpec(descriptor.recipe, descriptor.binary, ExecuTorchServer::get_install_params);
    return &kSpec;
}

const BackendOps* ops() { return default_backend_ops(); }

}  // namespace executorch
}  // namespace backends
}  // namespace lemon
