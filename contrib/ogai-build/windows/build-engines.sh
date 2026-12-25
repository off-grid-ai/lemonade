#!/usr/bin/env bash
# The three engines on one core for Windows x64: any graphics card through Vulkan, and one processor file per CPU type.
# Cross-built on Linux with llvm-mingw, about 3 minutes. Result: $OUT/pkg (programs, libraries, ggml-vulkan.dll).
# OGAI_HOME: the source trees. VULKAN_SDK: the x86_64 folder of LunarG's Linux SDK (headers, glslc, the loader's list of functions).
set -euo pipefail; HERE=$(cd "$(dirname "$0")" && pwd); R=${OGAI_HOME:?folder that holds the source trees}; V=${VULKAN_SDK:?the x86_64 folder of the Vulkan SDK}
O=${OUT:-$R/one-core-win-vulkan}; W=$O/vulkan; T=${TMP_DIR:-$O/tmp}; mkdir -p "$W" "$T"; rm -rf "$W/include"; cp -r "$V/include" "$W/"
# Whisper's setup writes into its own source folder, so it gets a copy of that part.
rm -rf "$O/wjs"; cp -r "$R/whisper-one/bindings/javascript" "$O/wjs"
{ echo "LIBRARY vulkan-1.dll"; echo EXPORTS; nm -D --defined-only "$V/lib/libvulkan.so.1" | awk '$3 ~ /^vk[A-Z]/{sub(/@.*/,"",$3); print "  " $3}' | sort -u; } > "$W/vulkan-1.def"
nice -n 10 docker run --rm --memory="${MEM:-10g}" --memory-swap="${MEM:-10g}" --oom-score-adj=1000 -u "$(id -u):$(id -g)" -e HOME=/tmp -e OGAI_HOME="$R" -v "$T:/tmp" \
  -v "$R:$R:ro" -v "$HERE/..:/recipe:ro" -v "$O:$O" -v "$O/wjs:$R/whisper-one/bindings/javascript" mstorsjo/llvm-mingw:latest bash -c "
  set -e; export PATH=\$PATH:$V/bin WIN_VULKAN=$W; x86_64-w64-mingw32-dlltool -m i386:x86-64 -d $W/vulkan-1.def -D vulkan-1.dll -l $W/libvulkan-1.a
  CPUS=${CPUS:-0-7} JOBS=${JOBS:-8} ONE_CORE_TARGET=x86_64-w64-mingw32 ONE_CORE_OUT=$O bash /recipe/one-core.sh
  rm -rf $O/pkg; mkdir $O/pkg; cd $O; cp prefix/bin/*.dll sd/bin/*.dll whisper/bin/*.dll llama/bin/*.dll llama/bin/llama-server.exe sd/bin/sd-server.exe sd/bin/sd-cli.exe whisper/bin/whisper-server.exe whisper/bin/whisper-cli.exe pkg/
  for f in libc++ libunwind libwinpthread-1; do cp /opt/llvm-mingw/x86_64-w64-mingw32/bin/\$f.dll pkg/; done; llvm-strip --strip-unneeded pkg/*.dll pkg/*.exe"
ls "$O/pkg" | wc -l; du -sh "$O/pkg"
