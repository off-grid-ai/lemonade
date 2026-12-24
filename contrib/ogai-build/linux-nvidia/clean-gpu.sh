#!/usr/bin/env bash
# All seven types on the graphics card, inside a plain Ubuntu 24.04 with no network that sees only the portable
# engines, the portable API, the app's own cuda-runtime (NVIDIA build only) and the models. Fails on any wrong answer.
# clean-gpu.sh [cuda|vulkan]
set -uo pipefail; G=${1:-cuda}; FF=${FFMPEG_DIR:-$HOME/.cache/ffmpeg-dl/ffmpeg-7.0.2-amd64-static}
R=${OGAI_HOME:?folder that holds the source trees}; P=$R/portable; M=${OGAI_MODELS:?folder that holds the models}; W=${OUT:-$P/clean-run-$G}; mkdir -p "$W/run"; chmod 700 "$W/run"
RT="$HOME/.config/Off Grid AI Desktop/engines/linux-llama-cuda-b13598/cuda-runtime"
if [ $G = vulkan ]; then E=$P/out-vk/engine/bin; one=llama; eng=(-v "$E:/e:ro"); else
  E=$P/out/shared/bin; one=llama-cuda; eng=(-v "$RT:/e/cuda-runtime:ro"); for e in llama sd whisper core; do eng+=(-v "$E/$e-cuda:/e/$e-cuda:ro"); done; fi
[ -x "$E/$one/llama-server" ] && [ -x "$P/out-lemond/app/lemond" ] || { echo "build first"; exit 1; }
mounts=(); for l in $(find $M -maxdepth 1 -type l); do t=$(readlink -f "$l"); [ -f "$t" ] && mounts+=(-v "$t:$(readlink "$l"):ro"); done
timeout 900 docker run --rm --name ogai-clean-gpu --device nvidia.com/gpu=all --network none --memory=14g --memory-swap=14g --oom-score-adj=1000 \
  -u "$(id -u):$(id -g)" -e HOME=/work -e XDG_RUNTIME_DIR=/work/run -e OGAI_HOME="$R" -e LEMOND_APP=/lemond -e NVIDIA_DRIVER_CAPABILITIES=all -v "$W:/work" -v "$(cd "$(dirname "$0")" && pwd)/clean-api.py:/clean-api.py:ro" \
  "${eng[@]}" -v "$FF/ffmpeg:/usr/local/bin/ffmpeg:ro" -v "$FF/ffprobe:/usr/local/bin/ffprobe:ro" \
  -v "$P/out-lemond/app:/lemond:ro" -v "$M:$M:ro" "${mounts[@]}" \
  -v "$R/one-core/embed:$R/one-core/embed:ro" -v "$R/kokoro/out:$R/kokoro/out:ro" -v "$R/lingbot-rewriter/out:$R/lingbot-rewriter/out:ro" \
  -v "$R/one-core/lemon/config:$R/one-core/lemon/config:ro" -v "$R/one-core/lemon-cuda/config:$R/one-core/lemon-cuda/config:ro" \
  ogai-noble-test python3 -I /clean-api.py /e $G
rc=$?; echo "clean system rc=$rc"; exit $rc
