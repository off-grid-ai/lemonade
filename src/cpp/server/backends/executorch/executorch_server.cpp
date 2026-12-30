#include "lemon/backends/executorch/executorch_server.h"

#include <filesystem>
#include <stdexcept>

#include "lemon/backends/backend_ops.h"
#include "lemon/backends/executorch/executorch.h"
#include "lemon/backends/hf_cache_util.h"
#include "lemon/error_types.h"
#include "lemon/model_manager.h"
#include "lemon/model_types.h"
#include "lemon/models/artifact_ref.h"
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
#elif defined(__APPLE__) && defined(__x86_64__)
    return "macos-x64";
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
    params.filename = version + "-" + platform_tag() + ".zip";  // the release tag, "executorch-speech-v0.2.0"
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
    // An app may ship some voices and download the rest: "bundled" is the folder it shipped.
    if (const std::string bundled = model_info.resolved_path("bundled"); !bundled.empty()) {
        command.args.insert(command.args.end(), {"--bundled-dir", bundled});
    }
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

namespace {
// The voice repository renames its files between releases. executorch-speech's voice list names
// those of v0.9.0, so that is the revision to download.
constexpr const char* kVoiceRepository = "software-mansion/Kokoro-82M-ExecuTorch";
constexpr const char* kVoiceRevision = "15fc12c735c13240c0498c7dcda9e9f423a1510f";

class ExecuTorchOps : public BackendOps {
public:
    std::string checkpoint_revision(const ModelInfo& info, const std::string& type) const override {
        return models::repo_id_from_checkpoint(info.checkpoint(type)) == kVoiceRepository ? kVoiceRevision : "";
    }

    // The program wants the folder ("main"); every other checkpoint is one file in it.
    std::string resolve_checkpoint_path(const ModelInfo&, const CheckpointResolveContext& ctx) const override {
        const fs::path active = hf_cache::active_snapshot_path(path_from_utf8(ctx.model_cache_path));
        if (active.empty()) return "";
        const fs::path file = active / path_from_utf8(ctx.variant);
        if (ctx.type != "main") return path_to_utf8(file);
        // Answering with the folder must not hide that the file "main" names is missing.
        return fs::exists(file) ? path_to_utf8(active) : "";
    }
};
}  // namespace

const BackendOps* ops() { return single_ops<ExecuTorchOps>(); }

}  // namespace executorch
}  // namespace backends
}  // namespace lemon
