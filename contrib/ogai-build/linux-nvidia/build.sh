#!/usr/bin/env bash
# Our three engines on one core for NVIDIA cards on any Ubuntu 24.04-class Linux: CUDA 12 (the libraries the app
# already ships in cuda-runtime), every card family, nothing from this workstation. Result: out/engine/bin/*-cuda.
set -uo pipefail
P=${OGAI_HOME:?folder that holds the source trees}/portable; cd $P
docker build -q -t ogai-noble-cuda img > /dev/null || exit 1
nice -n 10 docker run --rm --memory=12g --memory-swap=12g --oom-score-adj=1000 --cpuset-cpus=8-31 -u "$(id -u):$(id -g)" -e HOME=/tmp -v $P/tmp:/tmp --name ogai-portable \
  -v ${OGAI_HOME:?folder that holds the source trees}:${OGAI_HOME:?folder that holds the source trees}:ro -v $P/out:$P/out -v $P/wjs:${OGAI_HOME:?folder that holds the source trees}/whisper-one/bindings/javascript ogai-noble-cuda bash -c "
  mkdir -p /tmp/stubs; ln -sf /usr/local/cuda/lib64/stubs/libcuda.so /tmp/stubs/libcuda.so.1
  LD_LIBRARY_PATH=/tmp/stubs CPUS=8-31 JOBS=\${JOBS:-2} ONE_CORE_GPU=cuda CORE_EXT=1 CUDA_HOME=/usr/local/cuda ONE_CORE_OUT=$P/out \
  CUDA_ARCH='50-virtual;61-virtual;70-virtual;75-virtual;80-virtual;86-real;89-real;90-virtual;120-real' bash $P/one-core.sh || exit 1
  E=$P/out/engine/bin; rm -rf $P/out/engine
  pack(){ mkdir -p \$E/\$1-cuda; cp -L \$2 /usr/lib/x86_64-linux-gnu/libgomp.so.1 \$E/\$1-cuda/; cp -P $P/out/prefix/lib/libggml*.so* \$E/\$1-cuda/; cp -P \$3 \$E/\$1-cuda/ 2>/dev/null
    for f in \$E/\$1-cuda/*; do [ -L \$f ] || { strip --strip-unneeded \$f; patchelf --set-rpath '\$ORIGIN:\$ORIGIN/../cuda-runtime' \$f; }; done; }
  pack llama $P/out/llama/bin/llama-server '$P/out/llama/bin/*.so*'
  pack whisper '$P/out/whisper/bin/whisper-server $P/out/whisper/bin/whisper-cli' '$P/out/whisper/bin/*.so* $P/out/whisper/src/*.so*'
  pack sd '$P/out/sd/bin/sd-server $P/out/sd/bin/sd-cli' '$P/out/sd/bin/*.so*'
" 2>&1 | grep -vE "^(CUDA|Container|All rights|This container|By pulling|https|A copy|WARNING|   |=|$)"
rc=${PIPESTATUS[0]}; [ $rc = 0 ] || { echo "build FAILED rc=$rc"; exit 1; }
# one shared copy of the core instead of three
cd $P/out; rm -rf shared; mkdir -p shared/bin/core-cuda; cp -a engine/bin/*-cuda shared/bin/; mv shared/bin/llama-cuda/{libggml*,libgomp.so.1} shared/bin/core-cuda/
rm shared/bin/{sd,whisper}-cuda/{libggml*,libgomp.so.1}
docker run --rm -u "$(id -u):$(id -g)" -v $P/out/shared/bin:/e ogai-noble-cuda bash -c 'for f in /e/*/*; do [ -L $f ] || [ "${f##*/}" = libgomp.so.1 ] || patchelf --set-rpath "\$ORIGIN:\$ORIGIN/../core-cuda:\$ORIGIN/../cuda-runtime" $f || exit 1; done' > /dev/null || exit 1
exec bash $P/clean-check.sh
