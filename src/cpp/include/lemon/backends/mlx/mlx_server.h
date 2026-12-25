#pragma once

#include <string>

#include "lemon/backends/backend_registry.h"
#include "lemon/backends/backend_utils.h"
#include "lemon/backends/openai_proxy_server.h"

namespace lemon {
namespace backends {

class MlxServer : public OpenAIProxyServer {
public:
    static InstallParams get_install_params(const std::string& backend, const std::string& version);
    static void install(const std::string& backend, bool force, DownloadProgressCallback progress_cb);
    static void uninstall(const std::string& backend);

    MlxServer(const std::string& log_level, ModelManager* model_manager, BackendManager* backend_manager);
    ~MlxServer() override;

    void load(const std::string& model_name,
              const ModelInfo& model_info,
              const RecipeOptions& options,
              bool do_not_upgrade = false) override;
    void unload() override;
    json update_ran_on() override;

protected:
    // mlx_lm.server loads whatever repo a request names, so every request names the snapshot it runs.
    json prepare_completion_request(const json& request) override;

private:
    std::string model_path_;
    json device_;
};

namespace mlx {
std::unique_ptr<WrappedServer> create(const BackendContext& ctx);
const BackendSpec* spec();
const BackendOps* ops();
constexpr uint32_t capabilities() { return capability_mask_of<MlxServer>(); }
}  // namespace mlx
}  // namespace backends
}  // namespace lemon
