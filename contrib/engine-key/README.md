# One key for every engine

With `LLAMA_API_KEY` in lemond's environment, each engine it starts asks for that key and lemond sends it. On a phone
every app can reach the loopback address, so `LEMONADE_API_KEY` alone leaves the engines' own ports open.

The whisper.cpp patch also makes `WHISPER_REQUIRE_GPU=1` (set by lemond for GPU backends) stop the engine when the GPU is
missing, where it used to go on quietly on the CPU.

llama-server reads the variable by itself. Apply these patches to stable-diffusion.cpp (43c763e) and whisper.cpp
(v1.9.5) for `sd-server` and `whisper-server`.

Both patches also add `GET /ran_on`: the devices the engine has really computed on, counted by the shared ggml core
(`ggml_backend_ran_on`, in off-grid-ai/llama.cpp). lemond reads it after each request and reports it as `ran_on` in JSON
replies and per model in `/health`. They need that core to build.

The stable-diffusion.cpp patch adds `warnings` to that answer when a model file could not be memory-mapped and was read
instead; lemond passes it on inside `ran_on`.

The whisper.cpp patch lets one macOS build serve both the GPU and the Neural Engine: build with
`-DWHISPER_COREML=ON -DWHISPER_COREML_ALLOW_FALLBACK=ON`. lemond sets `WHISPER_COREML=0` for `metal` and `1` for `ane`,
where a missing Core ML encoder is then an error. `/ran_on` counts the encoder's operations per chip from Core ML's own
compute plan (macOS 14.4, iOS 17.4), and an encode that Core ML refuses fails the request.
