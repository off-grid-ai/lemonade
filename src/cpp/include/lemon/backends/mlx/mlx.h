#pragma once

#include "lemon/backends/backend_descriptor.h"

namespace lemon {
namespace backends {
namespace mlx {

// MLX (Apple's array framework) through mlx-lm's own OpenAI server. Adopted as it is: lemond
// installs mlx-lm into its own Python environment and forwards the API to mlx_lm.server.
inline const BackendDescriptor descriptor = {
    /*recipe*/          "mlx",
    /*display_name*/    "MLX",
    // The active-environment record python_env writes; the server is the environment's Python.
    /*binary*/          "active.json",
    /*config_section*/  "",
    /*default_device*/  DEVICE_GPU,
    /*slot_policy*/     SlotPolicy::Standard,
    /*selectable_backend*/ false,
    /*uses_ctx_size*/   false,
    /*dynamic_models*/  false,
    /*options*/ {},
    /*support*/ {
        {"metal", BackendTier::Experimental, BackendFormat::Python, {"macos"}, {{"metal", {}}}, "Apple Silicon GPU"},
    },
    /*about*/ {
        {"metal", {"mlx-lm, Apple's MLX runtime for language models, on the Apple Silicon GPU.",
                   "Apple (ml-explore)", "off-grid-ai", "MIT", "https://github.com/ml-explore/mlx-lm"}},
    },
    /*supported_modes*/ {"chat"},
    /*required_checkpoints*/ {"main"},
    /*optional_checkpoints*/ {},
    /*default_capabilities*/ {},
    /*web_display_name*/ "",
    /*rocm_channels*/   {},
    /*exposes_prometheus_metrics*/ false,
    /*rocm_requires_cwsr_fix*/ false,
    /*version_policy*/  VersionPolicy::Exact,
    /*self_manages_downloads*/ false,
    /*takes_args*/      false,
    /*arg_variants*/    {},
    /*bin_variants*/    {},
    /*config_extra*/    nlohmann::json::object(),
};

}  // namespace mlx
}  // namespace backends
}  // namespace lemon
