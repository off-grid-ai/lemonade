#pragma once

#include <string>

#include "lemon/backends/backend_registry.h"
#include "lemon/backends/backend_utils.h"
#include "lemon/backends/openai_proxy_server.h"

namespace lemon {
namespace backends {

class AnemllServer : public OpenAIProxyServer {
public:
    static InstallParams get_install_params(const std::string& backend, const std::string& version);

    AnemllServer(const std::string& log_level, ModelManager* model_manager, BackendManager* backend_manager);
    ~AnemllServer() override;

    void load(const std::string& model_name,
              const ModelInfo& model_info,
              const RecipeOptions& options,
              bool do_not_upgrade = false) override;
    void unload() override;
};

namespace anemll {
std::unique_ptr<WrappedServer> create(const BackendContext& ctx);
const BackendSpec* spec();
const BackendOps* ops();
constexpr uint32_t capabilities() { return capability_mask_of<AnemllServer>(); }
}  // namespace anemll
}  // namespace backends
}  // namespace lemon
