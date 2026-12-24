#!/usr/bin/env bash
# Our three engines on one core for any graphics card through Vulkan, on any Ubuntu 24.04-class Linux, with one
# processor file per CPU type. VULKAN_SDK: LunarG's SDK (glslc, headers, loader). Result: out-vk/engine/bin/{llama,sd,whisper}.
set -uo pipefail
P=${OGAI_HOME:?folder that holds the source trees}/portable; V=${VULKAN_SDK:?the x86_64 folder of the Vulkan SDK}; cd $P; mkdir -p tmp-vk out-vk
nice -n 10 docker run --rm --memory=${MEM:-8g} --memory-swap=${MEM:-8g} --oom-score-adj=1000 --cpuset-cpus=8-31 -u "$(id -u):$(id -g)" -e HOME=/tmp -v $P/tmp-vk:/tmp --name ogai-portable-vk \
  -v ${OGAI_HOME:?folder that holds the source trees}:${OGAI_HOME:?folder that holds the source trees}:ro -v $P/out-vk:$P/out-vk -v $P/wjs:${OGAI_HOME:?folder that holds the source trees}/whisper-one/bindings/javascript ogai-noble-lemond bash -c "
  export VULKAN_SDK=$V PATH=$V/bin:\$PATH CMAKE_PREFIX_PATH=$V
  CPUS=8-31 JOBS=\${JOBS:-${JOBS:-6}} ONE_CORE_DL=1 ONE_CORE_OUT=$P/out-vk bash $P/one-core.sh || exit 1
  E=$P/out-vk/engine/bin; rm -rf $P/out-vk/engine
  pack(){ mkdir -p \$E/\$1; cp -L \$2 /usr/lib/x86_64-linux-gnu/libgomp.so.1 \$E/\$1/; for d in lib bin; do cp -P $P/out-vk/prefix/\$d/libggml*.so* \$E/\$1/ 2>/dev/null; done; cp -P \$3 \$E/\$1/ 2>/dev/null; cp -L $V/lib/libvulkan.so.1 \$E/\$1/
    for f in \$E/\$1/*; do [ -L \$f ] || { strip --strip-unneeded \$f; patchelf --set-rpath '\$ORIGIN' \$f; }; done; }
  pack llama $P/out-vk/llama/bin/llama-server '$P/out-vk/llama/bin/*.so*'
  pack whisper '$P/out-vk/whisper/bin/whisper-server $P/out-vk/whisper/bin/whisper-cli' '$P/out-vk/whisper/bin/*.so* $P/out-vk/whisper/src/*.so*'
  pack sd '$P/out-vk/sd/bin/sd-server $P/out-vk/sd/bin/sd-cli' '$P/out-vk/sd/bin/*.so*'
" 2>&1 | grep -vE "^(CUDA|Container|All rights|This container|By pulling|https|A copy|WARNING|   |=|$)"
rc=${PIPESTATUS[0]}; [ $rc = 0 ] || { echo "build FAILED rc=$rc"; exit 1; }
ls $P/out-vk/engine/bin/llama; du -sh $P/out-vk/engine/bin/*
