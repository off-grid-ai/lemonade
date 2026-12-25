#pragma once

#include "lemon/backends/backend_descriptor.h"

namespace lemon {
namespace backends {
namespace litert {

// Google's LiteRT-LM through litert-server, an OpenAI server over LiteRT-LM's prebuilt C library
// (contrib/litert-server). LiteRT-LM's own `litert-lm serve` is Python-only, which phones cannot run.
inline const BackendDescriptor descriptor = {
    /*recipe*/          "litert",
    /*display_name*/    "LiteRT-LM",
#ifdef _WIN32
    /*binary*/          "litert-server.exe",
#else
    /*binary*/          "litert-server",
#endif
    /*config_section*/  "",
    /*default_device*/  DEVICE_GPU,
    /*slot_policy*/     SlotPolicy::Standard,
    /*selectable_backend*/ true,
    /*uses_ctx_size*/   true,
    /*dynamic_models*/  false,
    /*options*/ {
        {"litert_backend", "--litert", "", "BACKEND", "LiteRT-LM accelerator: cpu, gpu or npu", "LiteRT-LM Options"},
    },
    /*support*/ {
        {"gpu", BackendTier::Experimental, BackendFormat::Native, {"linux", "macos", "windows"},
         {{"cpu", {"arm64", "x86_64"}}}, "Phone and desktop GPUs (OpenCL, Metal, WebGPU)"},
        {"npu", BackendTier::Experimental, BackendFormat::Native, {"linux"}, {{"cpu", {"arm64"}}},
         "Qualcomm, MediaTek and Google Tensor NPUs (Android)"},
        {"cpu", BackendTier::Experimental, BackendFormat::Native, {"linux", "macos", "windows"},
         {{"cpu", {"arm64", "x86_64"}}}, "ARM64 and x86_64 CPUs (XNNPACK)"},
    },
    /*about*/ {
        {"gpu", {"LiteRT-LM, Google's on-device runtime for language models, on the GPU.",
                 "Google (google-ai-edge)", "off-grid-ai", "Apache-2.0", "https://github.com/google-ai-edge/LiteRT-LM"}},
        {"npu", {"LiteRT-LM on the phone's NPU, with a model compiled for that chip.",
                 "Google (google-ai-edge)", "off-grid-ai", "Apache-2.0", "https://github.com/google-ai-edge/LiteRT-LM"}},
        {"cpu", {"LiteRT-LM on the CPU through XNNPACK.",
                 "Google (google-ai-edge)", "off-grid-ai", "Apache-2.0", "https://github.com/google-ai-edge/LiteRT-LM"}},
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
    /*bin_variants*/    {"cpu", "gpu", "npu"},
    /*config_extra*/    nlohmann::json::object(),
};

}  // namespace litert
}  // namespace backends
}  // namespace lemon
