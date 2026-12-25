#include "lemon/backends/mlx/mlx_server.h"

#include <filesystem>
#include <stdexcept>

#include "lemon/backends/hf_cache_util.h"
#include "lemon/backends/mlx/mlx.h"
#include "lemon/backends/python_env.h"
#include "lemon/error_types.h"
#include "lemon/model_manager.h"
#include "lemon/model_types.h"
#include "lemon/runtime_config.h"
#include "lemon/server_process.h"
#include "lemon/utils/path_utils.h"
#include "lemon/utils/process_manager.h"
#include <lemon/utils/aixlog.hpp>

namespace fs = std::filesystem;
using namespace lemon::utils;

namespace lemon {
namespace backends {

namespace {

constexpr const char* kTag = "MLX";
constexpr const char* kPython = "3.12";
constexpr int kInstallSteps = 4;
// The first load compiles Metal kernels and maps the weights.
constexpr long kStartupTimeoutSeconds = 600;

void require_metal_backend(const std::string& backend) {
    if (backend != "metal") {
        throw std::runtime_error("MLX backend '" + backend + "' is not supported. Supported: metal");
    }
#if !defined(__APPLE__) || !(defined(__aarch64__) || defined(__arm64__))
    throw std::runtime_error("mlx:metal runs on Apple Silicon Macs only");
#endif
}

python_env::Layout layout_for(const std::string& backend) {
    return {path_from_utf8(BackendUtils::get_install_directory(mlx::descriptor.recipe, backend))};
}

// The pin is "mlx-lm-<version>"; the package spec installed is "mlx-lm==<version>".
std::string package_spec(const std::string& pin) {
    const std::string prefix = "mlx-lm-";
    if (pin.compare(0, prefix.size(), prefix) != 0) {
        throw std::runtime_error("The mlx pin must read mlx-lm-<version>, not " + pin);
    }
    return "mlx-lm==" + pin.substr(prefix.size());
}

std::string registry_repo_id(const std::string& checkpoint) {
    const auto separator = checkpoint.find(':');
    return separator == std::string::npos ? checkpoint : checkpoint.substr(0, separator);
}

// The device MLX itself runs on, asked of this environment; null when it does not say.
json mlx_device(const fs::path& python) {
    json device;
    const char* ask = "import json, mlx.core as mx; d = mx.default_device(); gpu = d.type == mx.gpu; "
                      "print(json.dumps({'device': 'Metal' if gpu else 'CPU', 'type': 'gpu' if gpu else 'cpu', "
                      "'name': 'MLX ' + mx.__version__}))";
    ProcessManager::run_process_with_output(path_to_utf8(python), {"-I", "-c", ask}, [&device](const std::string& line) {
        const json said = json::parse(line, nullptr, false);
        if (said.is_object()) device = said;
        return true;
    }, "", 30, false);
    return device;
}

}  // namespace

InstallParams MlxServer::get_install_params(const std::string& backend, const std::string& version) {
    (void)version;
    require_metal_backend(backend);
    return {};
}

void MlxServer::install(const std::string& backend, bool force, DownloadProgressCallback progress_cb) {
    require_metal_backend(backend);
    const python_env::Layout layout = layout_for(backend);
    const std::string pin = BackendUtils::get_backend_version(mlx::descriptor.recipe, backend);
    const auto active = python_env::read_active_env(layout);

    if (auto* cfg = RuntimeConfig::global(); cfg && (cfg->offline() || cfg->no_fetch_executables())) {
        if (!force && active && active->id == pin) {
            python_env::InstallProgress(progress_cb, kInstallSteps, 0).complete("mlx:metal");
            return;
        }
        throw std::runtime_error(cfg->offline() ? "Cannot install mlx:metal: offline mode"
                                                : "Fetching executable artifacts is disabled for mlx:metal");
    }

    const python_env::SharedTools tools = python_env::shared_tools();
    python_env::InstallProgress progress(progress_cb, kInstallSteps, 0);
    fs::path uv;

    python_env::InstallSteps steps;
    steps.create_env = [&](const fs::path& env_dir) {
        uv = python_env::ensure_uv(tools, python_env::shipped_uv_pin(), progress, 1, kTag);
        progress.step(2, std::string("Python ") + kPython, 5);
        python_env::create_venv(uv, tools, env_dir, kPython, progress.heartbeat(2, "Python", 5), kTag);
    };
    steps.install_packages = [&](const fs::path& env_dir) {
        const std::string spec = package_spec(pin);
        progress.step(3, spec, 15);
        python_env::run_step(uv, {"pip", "install", "--python", path_to_utf8(python_env::env_python(env_dir)), spec},
                             python_env::uv_env(tools), env_dir, progress.heartbeat(3, spec, 15),
                             "Installing " + spec, kTag);
    };
    steps.validate = [&](const fs::path& env_dir) {
        const std::string what = "Checking MLX can reach the GPU";
        progress.step(4, what, 90);
        // A Mac without Metal must fail here, never quietly run on the CPU.
        python_env::run_step(python_env::env_python(env_dir),
                             {"-I", "-c", "import mlx.core as mx, mlx_lm; assert mx.metal.is_available(), 'no Metal GPU'"},
                             {}, env_dir, progress.heartbeat(4, what, 92), what, kTag, 300);
        return nlohmann::json{{"package", package_spec(pin)}};
    };

    const auto outcome = python_env::install_env(layout, pin, force, steps);
    LOG(INFO, kTag) << (outcome == python_env::InstallOutcome::Installed ? "Installed " : "Already installed: ")
                    << pin << std::endl;
    progress.complete("mlx:metal");
}

void MlxServer::uninstall(const std::string& backend) {
    require_metal_backend(backend);
    python_env::remove_store(layout_for(backend));
}

MlxServer::MlxServer(const std::string& log_level, ModelManager* model_manager, BackendManager* backend_manager)
    : OpenAIProxyServer("mlx-server", log_level, model_manager, backend_manager) {}

MlxServer::~MlxServer() { unload(); }

void MlxServer::load(const std::string& model_name, const ModelInfo& model_info,
                     const RecipeOptions& options, bool do_not_upgrade) {
    (void)options;
    (void)do_not_upgrade;
    const std::string backend = "metal";
    require_metal_backend(backend);
    if (backend_manager_ == nullptr) {
        throw std::runtime_error("Backend manager is unavailable while installing mlx:metal");
    }
    backend_manager_->install_backend(mlx::descriptor.recipe, backend, false, nullptr, load_cancel_flag());
    const auto active = python_env::read_active_env(layout_for(backend));
    if (!active) throw ConfigurationException("mlx:metal is not installed");

    const std::string checkpoint = model_info.checkpoint();
    if (checkpoint.empty()) throw std::runtime_error("Model checkpoint not found for: " + model_name);
    if (model_manager_ == nullptr) throw std::runtime_error("Model manager is unavailable");
    // A model given by path is that folder itself.
    const fs::path snapshot = model_info.source == local_origin::path
        ? path_from_utf8(checkpoint)
        : hf_cache::active_snapshot_path(path_from_utf8(model_manager_->get_hf_cache_dir()) /
              hf_cache::repo_id_to_cache_dir_name(registry_repo_id(checkpoint), model_info.registry_source));
    std::error_code ec;
    if (snapshot.empty() || !fs::exists(snapshot, ec)) {
        throw std::runtime_error("The MLX model is not downloaded: " + model_name);
    }
    model_path_ = path_to_utf8(snapshot);
    device_ = mlx_device(python_env::env_python(active->dir));

    ServerCommand command;
    command.program = path_to_utf8(python_env::env_python(active->dir));
    command.port = choose_port();
    command.args = {"-I", "-m", "mlx_lm.server", "--model", model_path_, "--host", "127.0.0.1",
                    "--port", std::to_string(command.port)};
    command.ready_endpoint = "/v1/models";
    LOG(INFO, kTag) << "Starting mlx_lm.server " << active->id << " on port " << command.port << std::endl;
    const bool inherit_output = log_level_ == "info" || is_debug();
    start_server(std::make_unique<NativeProcess>(ProcessOutput{inherit_output, false}, path_to_utf8(active->dir)),
                 command, kStartupTimeoutSeconds);
}

void MlxServer::unload() { stop_server(); }

// mlx_lm.server runs everything on MLX's default device and counts nothing, so there are no "ops" here.
json MlxServer::update_ran_on() {
    std::lock_guard<std::mutex> lock(ran_on_mutex_);
    ran_on_ = device_;
    return ran_on_;
}

json MlxServer::prepare_completion_request(const json& request) {
    json prepared = request;
    if (prepared.is_object()) prepared["model"] = model_path_;
    return prepared;
}

namespace mlx {

std::unique_ptr<WrappedServer> create(const BackendContext& ctx) { return make_server<MlxServer>(ctx); }

namespace {
class MlxOps : public BackendOps {
public:
    // Installed while the environment record exists; the binary is that record.
    InstallCheck check_install(const std::string& backend, bool binary_found) const override {
        (void)binary_found;
        return {python_env::read_active_env(layout_for(backend)).has_value(), ""};
    }
};
}  // namespace

const BackendSpec* spec() {
    static const BackendSpec kSpec = [] {
        BackendSpec spec(descriptor.recipe, descriptor.binary, MlxServer::get_install_params);
        spec.custom_install_fn = MlxServer::install;
        spec.custom_uninstall_fn = MlxServer::uninstall;
        return spec;
    }();
    return &kSpec;
}

const BackendOps* ops() { return single_ops<MlxOps>(); }

}  // namespace mlx
}  // namespace backends
}  // namespace lemon
