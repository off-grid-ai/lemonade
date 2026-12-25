#pragma once

#include "lemon/backends/backend_descriptor.h"

namespace lemon {
namespace backends {
namespace anemll {

// ANEMLL (Core ML language models on the Apple Neural Engine) through anemll-server, an OpenAI server over
// ANEMLL's own Swift library (off-grid-ai/anemll, AnemllServer). ANEMLL ships no server of its own.
inline const BackendDescriptor descriptor = {
    /*recipe*/          "anemll",
    /*display_name*/    "ANEMLL",
    /*binary*/          "anemll-server",
    /*config_section*/  "",
    /*default_device*/  DEVICE_NPU,
    /*slot_policy*/     SlotPolicy::Standard,
    /*selectable_backend*/ true,
    /*uses_ctx_size*/   false,
    /*dynamic_models*/  false,
    /*options*/ {},
    /*support*/ {
        {"ane", BackendTier::Experimental, BackendFormat::Native, {"macos"}, {{"cpu", {"arm64"}}},
         "Apple Neural Engine (Core ML)"},
    },
    /*about*/ {
        {"ane", {"ANEMLL runs language models converted to Core ML on the Apple Neural Engine.",
                 "ANEMLL (anemll)", "off-grid-ai", "MIT", "https://github.com/Anemll/Anemll"}},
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
    /*bin_variants*/    {"ane"},
    /*config_extra*/    nlohmann::json::object(),
};

}  // namespace anemll
}  // namespace backends
}  // namespace lemon
