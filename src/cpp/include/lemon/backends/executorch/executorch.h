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
        {"cpu", BackendTier::Experimental, BackendFormat::Native, {"linux", "macos"},
         {{"cpu", {"arm64", "x86_64"}}}, "ARM64 and x86_64 CPUs (XNNPACK)"},
    },
    /*about*/ {
        {"cpu", {"ExecuTorch, PyTorch's on-device runtime, speaking with the Kokoro voices.",
                 "Meta (pytorch), Software Mansion", "off-grid-ai", "BSD-3-Clause and MIT", "https://github.com/pytorch/executorch"}},
    },
    /*supported_modes*/ {"tts"},
    /*required_checkpoints*/ {"main"},
    // One role a file, named after its path in the voice repository; "bundled" is a second folder of voices.
    /*optional_checkpoints*/ {
        "bundled",
        "config", "phonemizer_de_phonemizer_de", "phonemizer_en_gb_lexicon",
        "phonemizer_en_gb_phonemizer_en_gb", "phonemizer_en_gb_tags", "phonemizer_en_us_lexicon",
        "phonemizer_en_us_phonemizer_en_us", "phonemizer_en_us_tags", "phonemizer_es_phonemizer_es",
        "phonemizer_fr_phonemizer_fr", "phonemizer_hi_phonemizer_hi", "phonemizer_it_phonemizer_it",
        "phonemizer_pl_phonemizer_pl", "phonemizer_pt_phonemizer_pt", "voices_af_heart", "voices_af_river",
        "voices_af_sarah", "voices_am_adam", "voices_am_michael", "voices_am_santa", "voices_bf_emma",
        "voices_bm_daniel", "voices_df_anna", "voices_ef_dora", "voices_em_alex", "voices_ff_siwis",
        "voices_hf_alpha", "voices_hm_omega", "voices_hm_psi", "voices_if_sara", "voices_im_nicola",
        "voices_jm_kumo", "voices_pf_dora", "voices_pm_mateusz", "voices_pm_santa",
        "xnnpack_german_duration_predictor_de", "xnnpack_german_synthesizer_de",
        "xnnpack_polish_duration_predictor_pl", "xnnpack_polish_synthesizer_pl",
        "xnnpack_standard_duration_predictor_std",
    },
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
