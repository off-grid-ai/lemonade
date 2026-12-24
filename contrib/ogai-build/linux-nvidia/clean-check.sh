#!/usr/bin/env bash
# Can the engines load on a plain Ubuntu 24.04 with only the app's own cuda-runtime beside them? Fails if not.
# usage: clean-check.sh [engine bin folder]
set -uo pipefail
B=${1:-${OGAI_HOME:?folder that holds the source trees}/portable/out/shared/bin}
RT=${CUDA_RUNTIME:-$HOME/.config/Off Grid AI Desktop/engines/linux-llama-cuda-b13598/cuda-runtime}
[ -e "$RT/libcublas.so.12" ] || { echo "no cuda-runtime found"; exit 1; }
bad=0; n=0
core=(); [ -d "$B/core-cuda" ] && core=(-v "$(realpath "$B/core-cuda"):/e/core-cuda:ro")
for d in "$B"/*-cuda; do for x in "$d"/*-server "$d"/*-cli; do [ -f "$x" ] || continue; n=$((n+1)); r=${x#$B/}
  o=$(docker run --rm --network none "${core[@]}" -v "$(realpath "$d"):/e/$(basename "$d"):ro" -v "$RT:/e/cuda-runtime:ro" ubuntu:24.04 ldd "/e/$r" 2>&1); rc=$?
  miss=$(echo "$o" | grep -E "not found|not a dynamic" | grep -v "libcuda.so.1 " | sort -u)  # libcuda comes with the NVIDIA driver
  [ $rc = 0 ] && echo "$o" | grep -q "libc.so.6 =>" || miss="${miss:-$o}"
  [ -n "$miss" ] && { bad=1; echo "FAIL $r"; echo "$miss"; } || echo "ok $r, $(echo "$o" | grep -c cuda-runtime) libraries from cuda-runtime"
done; done
for f in $(find -L "$B" -type f); do readelf -d "$f" 2>/dev/null | grep -E 'R(UN)?PATH' | grep -vE '\[\$ORIGIN[^/]*(:\$ORIGIN/../core-cuda)?(:\$ORIGIN/../cuda-runtime)?\]' && { echo "FAIL library path in $f"; bad=1; }; done
[ $n -ge 3 ] || { echo "only $n programs found"; bad=1; }
exit $bad
