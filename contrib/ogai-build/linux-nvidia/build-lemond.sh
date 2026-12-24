#!/usr/bin/env bash
# The API program for any Ubuntu 24.04-class Linux. Fails unless it starts and answers on a plain ubuntu:24.04
# that has no network. Result: portable/out-lemond/app/{lemond,resources}.
set -uo pipefail
P=${OGAI_HOME:?folder that holds the source trees}/portable; S=${OGAI_HOME:?folder that holds the source trees}/lemonade-src; O=$P/out-lemond; mkdir -p "$O" "$P/tmp-lemond"
nice -n 10 docker run --rm --name ogai-portable-lemond --memory=5g --memory-swap=5g --oom-score-adj=1000 --cpuset-cpus=24-31 \
  -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$P/tmp-lemond:/tmp" -v "$S:$S:ro" -v "$O:$O" ogai-noble-lemond bash -c "
  git config --global --add safe.directory '*'
  cmake -S $S -B $O/build -DCMAKE_BUILD_TYPE=Release -DBUILD_TAURI_APP=OFF -DOPENSSL_USE_STATIC_LIBS=ON > $O/cfg.log 2>&1 || { tail -n 15 $O/cfg.log; exit 1; }
  cmake --build $O/build -j 3 --target lemond > $O/build.log 2>&1 || { grep -m 8 -iE 'error|No rule' $O/build.log; exit 1; }
  mkdir -p $O/app; cp \$(find $O/build -maxdepth 2 -type f -name lemond | head -n 1) $O/app/ || exit 1
  # small system libraries a minimal Ubuntu may lack travel beside the program
  for l in libdrm_amdgpu.so.1 libdrm.so.2 libcap.so.2; do cp -L /usr/lib/x86_64-linux-gnu/\$l $O/app/; done
  strip --strip-unneeded $O/app/lemond; patchelf --set-rpath '\$ORIGIN' $O/app/lemond $O/app/libdrm_amdgpu.so.1
" 2>&1 | grep -E "rror|No rule|CMake|not found"
rc=${PIPESTATUS[0]}; [ "$rc" = 0 ] || { echo "API build FAILED rc=$rc"; exit 1; }
X=$(find "$O/build" -maxdepth 2 -type f -name lemond | head -n 1); [ -n "$X" ] || { echo "no lemond made"; exit 1; }
cp -rL "$(dirname "$X")/resources" "$O/app/"
echo "size $(du -sh "$O/app" | cut -f1), needs $(objdump -T "$O/app/lemond" | grep -oE 'GLIBC_2\.[0-9]+' | sort -uV | tail -n 1): $(objdump -p "$O/app/lemond" | awk '/NEEDED/{print $2}' | tr '\n' ' ')"
docker run --rm --network none -v "$O/app:/app:ro" ubuntu:24.04 bash -c '
  ldd /app/lemond | grep "not found" && exit 1
  mkdir -p /tmp/c; /app/lemond /tmp/c --port 13999 --host 127.0.0.1 > /tmp/log 2>&1 & p=$!
  for i in $(seq 1 40); do
    if exec 3<>/dev/tcp/127.0.0.1/13999; then
      printf "GET /api/v1/health HTTP/1.0\r\nHost: x\r\n\r\n" >&3; r=$(timeout 5 cat <&3); echo "$r" | head -n 1
      echo "$r" | grep -q " 200 " && { echo "API answers on a plain Ubuntu 24.04"; exit 0; }
    fi 2>/dev/null; kill -0 $p 2>/dev/null || break; sleep 0.5
  done; echo "API did NOT answer"; tail -n 12 /tmp/log; exit 1'
rc=$?; date; exit $rc
