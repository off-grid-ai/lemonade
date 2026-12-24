# Engines inside the app

With `LEMONADE_ENGINES_IN_APP=1`, lemond loads each engine server as a library and runs it on a thread, instead of
starting it as a program. iPhone apps cannot start other programs. An engine that crashes takes the app down with it.

- llama.cpp: branch `feature/engines-in-app` of off-grid-ai/llama.cpp.
- whisper.cpp v1.9.5 and stable-diffusion.cpp 43c763e: the two patches here (they include the ones in `engine-key`).
- Link the server programs as libraries: `-DCMAKE_EXE_LINKER_FLAGS=-dynamiclib` on Apple; on Linux
  `-shared -Wl,-Bsymbolic`, with everything compiled as `-fPIC`.
