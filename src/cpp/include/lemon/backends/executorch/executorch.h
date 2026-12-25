#pragma once

#include "lemon/backends/backend_descriptor.h"

namespace lemon {
namespace backends {
namespace executorch {

// ExecuTorch through executorch-speech, which serves the Kokoro voices of React Native ExecuTorch.
inline const BackendDescriptor descriptor = {
    /*recipe*/          "executorch",
    /*display_name*/    "ExecuTorch",
#ifdef _WIN32
    /*binary*/          "executorch-speech.exe",
#else
    /*binary*/          "executorch-speech",
#endif
    /*config_section*/  "",
    /*default_device*/  DEVICE_CPU,
    /*slot_policy*/     SlotPolicy::Standard,
    /*selectable_backend*/ false,
    /*uses_ctx_size*/   false,
    /*dynamic_models*/  false,
    /*options*/ {},
    /*support*/ {
        {"cpu", BackendTier::Experimental, BackendFormat::Native, {"linux", "macos", "windows"},
         {{"cpu", {"arm64", "x86_64"}}}, "ARM64 and x86_64 CPUs (XNNPACK)"},
    },
    /*about*/ {
        {"cpu", {"ExecuTorch, PyTorch's on-device runtime, speaking with the Kokoro voices.",
                 "Meta (pytorch), Software Mansion", "off-grid-ai", "BSD-3-Clause and MIT", "https://github.com/pytorch/executorch"}},
    },
    /*supported_modes*/ {"tts"},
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
    /*bin_variants*/    {"cpu"},
    /*config_extra*/    nlohmann::json::object(),
};

}  // namespace executorch
}  // namespace backends
}  // namespace lemon
