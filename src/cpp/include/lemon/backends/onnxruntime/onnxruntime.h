#pragma once

#include "lemon/backends/backend_descriptor.h"

namespace lemon {
namespace backends {
namespace onnxruntime {

// The ONNX Runtime backend descriptor (plain data). A generic ORT model server
// (see lemonade-sdk/ort-server) on the CPU EP: text classification for the router's
// `classifier` condition type (issue #2592), search vectors and re-ranking. The subprocess is a
// self-contained ort-server bundle, like moonshine-server.
inline const BackendDescriptor descriptor = {
    /*recipe*/          "onnxruntime",
    /*display_name*/    "ONNX Runtime",
    /*binary*/          "ort-server",
    /*config_section*/  "",  // defaults to recipe
    /*default_device*/  DEVICE_CPU,
    /*slot_policy*/     SlotPolicy::Standard,
    /*selectable_backend*/ true,
    /*uses_ctx_size*/   false,
    /*dynamic_models*/  false,
    /*options*/ {
        {"onnxruntime_backend", "--onnxruntime", "", "BACKEND",
         "Chip to run on: cuda, directml, webgpu, ane, hexagon or cpu", "ONNX Runtime Options"},
        {"onnxruntime_args", "--onnxruntime-args", "", "ARGS",
         "Custom arguments to pass to ort-server", "ONNX Runtime Options"},
    },
    /*support*/ {
        // Best first. One ort-server serves them all; which it can use depends on the ONNX Runtime
        // library beside it, so a chip counts as installed only when its *_bin names a program.
        {"cuda", BackendTier::Experimental, BackendFormat::Native, {"linux", "windows"}, {{"nvidia_gpu", {}}}, "NVIDIA GPUs"},
        {"directml", BackendTier::Experimental, BackendFormat::Native, {"windows"}, {{"cpu", {"x86_64", "arm64"}}}, "DirectX 12 GPUs"},
        {"cpu", BackendTier::Experimental, BackendFormat::Native, {"windows"}, {{"cpu", {"x86_64", "arm64"}}}, "x86_64/arm64 CPU"},
        {"cpu", BackendTier::Experimental, BackendFormat::Native, {"linux"}, {{"cpu", {"x86_64", "arm64"}}}, "x86_64/arm64 CPU"},
        {"cpu", BackendTier::Experimental, BackendFormat::Native, {"macos"}, {{"cpu", {"arm64", "x86_64"}}}, "arm64/x86_64 CPU"},
        // Below the CPU: used when asked for.
        {"webgpu", BackendTier::Experimental, BackendFormat::Native, {"linux", "windows", "macos"}, {{"cpu", {"x86_64", "arm64"}}}, "Any GPU, through WebGPU"},
        {"ane", BackendTier::Experimental, BackendFormat::Native, {"macos"}, {{"cpu", {"arm64"}}}, "Apple Neural Engine (Core ML)"},
        {"hexagon", BackendTier::Experimental, BackendFormat::Native, {"windows"}, {{"cpu", {"arm64"}}}, "Snapdragon X NPU"},
    },
    /*about*/ {
        {"cuda", {"Microsoft's ONNX Runtime on NVIDIA GPUs through CUDA.",
                 "Microsoft", "off-grid-ai", "MIT", "https://github.com/microsoft/onnxruntime"}},
        {"directml", {"Microsoft's ONNX Runtime on any DirectX 12 GPU.",
                 "Microsoft", "off-grid-ai", "MIT", "https://github.com/microsoft/onnxruntime"}},
        {"webgpu", {"Microsoft's ONNX Runtime on the GPU through WebGPU.",
                 "Microsoft", "off-grid-ai", "MIT", "https://github.com/microsoft/onnxruntime"}},
        {"ane", {"Microsoft's ONNX Runtime on Apple's Neural Engine through Core ML.",
                 "Microsoft", "off-grid-ai", "MIT", "https://github.com/microsoft/onnxruntime"}},
        {"hexagon", {"Microsoft's ONNX Runtime on a Snapdragon X NPU, with a model compiled for that chip.",
                 "Microsoft", "off-grid-ai", "MIT", "https://github.com/microsoft/onnxruntime"}},
        {"cpu", {"Microsoft's ONNX Runtime on the CPU, serving small classifiers, search vectors and re-ranking.",
                 "Microsoft", "lemonade-sdk", "MIT", "https://github.com/microsoft/onnxruntime"}},
    },
    /*supported_modes*/ {"classification", "embeddings", "reranking"},
    /*required_checkpoints*/ {"main"},
    /*optional_checkpoints*/ {"config", "tokenizer", "tokenizer_config"},
    /*default_capabilities*/ {},
    /*web_display_name*/ "",
    /*rocm_channels*/   {},
    /*exposes_prometheus_metrics*/ false,
    /*rocm_requires_cwsr_fix*/ false,
    /*version_policy*/  VersionPolicy::Exact,
    /*self_manages_downloads*/ false,
    /*takes_args*/      true,
    /*arg_variants*/    {"cuda", "directml", "webgpu", "ane", "hexagon", "cpu"},
    /*bin_variants*/    {"cuda", "directml", "webgpu", "ane", "hexagon", "cpu"},
    /*config_extra*/    nlohmann::json::object(),
};

}  // namespace onnxruntime
}  // namespace backends
}  // namespace lemon
