# How the Off Grid AI engines are built

One ggml core (off-grid-ai/llama.cpp, branch `ogai`), with llama.cpp, stable-diffusion.cpp and whisper.cpp built on
top of it, and lemond as the one API in front. Set `OGAI_HOME` to a folder holding `fork-ogai` (our llama.cpp),
`whisper-one` (whisper.cpp), `stable-diffusion.cpp` and `lemonade-src`. The commits and patches for the middle two
are in `../engine-key`. Set `OGAI_MODELS` to the folder with the test models.

- `one-core.sh`: the core and the three engines. `ONE_CORE_TARGET` picks Windows (llvm-mingw) or Android (NDK).
- `linux-nvidia/`: engines and API for any Ubuntu 24.04-class Linux, CUDA 12, every card family.
  `clean-check.sh` loads them on a plain Ubuntu; `clean-gpu.sh` runs all seven types there, on the card, offline.
- `linux-any-gpu/`: the same three engines through Vulkan, for AMD, Intel and NVIDIA, with one processor file per CPU
  type. Needs LunarG's SDK (`VULKAN_SDK`). Test it with `linux-nvidia/clean-gpu.sh vulkan`.
- `windows/build-engines.sh`: the three Windows engines for any graphics card (Vulkan) plus one processor file per CPU type, built on Linux.
- `windows/`, `android/`: the API for each. `windows/check.ps1` is the seven-type check, and expects our test host.
- `check-clip.sh`: a video has the right size, moves, and has no garbled frame.

These are the scripts as used. They have run on one build machine only.
