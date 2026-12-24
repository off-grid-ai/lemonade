# One key for every engine

With `LLAMA_API_KEY` in lemond's environment, each engine it starts asks for that key and lemond sends it. On a phone
every app can reach the loopback address, so `LEMONADE_API_KEY` alone leaves the engines' own ports open.

The whisper.cpp patch also makes `WHISPER_REQUIRE_GPU=1` (set by lemond for GPU backends) stop the engine when the GPU is
missing, where it used to go on quietly on the CPU.

llama-server reads the variable by itself. Apply these patches to stable-diffusion.cpp (43c763e) and whisper.cpp
(v1.9.5) for `sd-server` and `whisper-server`.
