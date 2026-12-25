#!/bin/bash
# Build the litert-server release zips that lemond's litert backend downloads.
# Usage: build-release.sh <capi_dir> <deps_dir with httplib/ and json/> <out_dir> <tag> [targets...]
# Targets: android-arm64 linux-x64 linux-arm64 windows-x64 (in Docker, on Linux) and macos-arm64 (on a Mac).
set -e
mkdir -p "$3"
C=$(cd "$1" && pwd); D=$(cd "$2" && pwd); O=$(cd "$3" && pwd); TAG=$4; shift 4
S=$(cd "$(dirname "$0")" && pwd)
TARGETS=${*:-android-arm64 linux-x64 linux-arm64 windows-x64}

package() {  # <target> <stage dir>
    cp "$C/LICENSE" "$2/"
    cp -r "$C/licenses" "$2/"
    (cd "$2" && rm -f "$O/litert-server-$TAG-$1.zip" && zip -qr "$O/litert-server-$TAG-$1.zip" .)
}

in_docker() {  # <commands>
    docker run --rm -u "$(id -u):$(id -g)" -v "$S:/src:ro" -v "$C:/capi:ro" -v "$D:/deps:ro" -v "$O:/out" \
        litert-server-build bash -ec "$1"
}

needs_docker=0
for t in $TARGETS; do case $t in linux-*|windows-*) needs_docker=1;; esac; done
if [ $needs_docker = 1 ]; then
    docker build -q -t litert-server-build - >/dev/null <<'EOF'
FROM ubuntu:22.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    g++ g++-aarch64-linux-gnu g++-mingw-w64-x86-64-posix binutils-aarch64-linux-gnu && rm -rf /var/lib/apt/lists/*
EOF
fi

FLAGS="-std=c++17 -O2 -I/capi/include -I/deps/httplib -I/deps/json/include"
for t in $TARGETS; do
    st="$O/stage-$t"; rm -rf "$st"; mkdir -p "$st"
    case $t in
    android-arm64)
        ANDROID_NDK_ROOT=${ANDROID_NDK_ROOT:-$HOME/Android/Sdk/ndk/29.0.14206865} "$S/build-android.sh" "$C" "$D" "$st" >/dev/null ;;
    linux-x64)
        in_docker "g++ $FLAGS /src/litert_server.cpp -L/capi/lib/linux_x86_64 -llitert-lm -Wl,-rpath,'\$ORIGIN' \
            -static-libstdc++ -static-libgcc -pthread -s -o /out/stage-$t/litert-server
            cp /capi/lib/linux_x86_64/liblitert-lm.so /out/stage-$t/" ;;
    linux-arm64)
        in_docker "aarch64-linux-gnu-g++ $FLAGS /src/litert_server.cpp -L/capi/lib/linux_arm64 -llitert-lm \
            -Wl,-rpath,'\$ORIGIN' -static-libstdc++ -static-libgcc -pthread -s -o /out/stage-$t/litert-server
            cp /capi/lib/linux_arm64/liblitert-lm.so /out/stage-$t/" ;;
    windows-x64)
        in_docker "x86_64-w64-mingw32-g++-posix $FLAGS -D_WIN32_WINNT=0x0A00 /src/litert_server.cpp \
            /capi/lib/windows_x86_64/bin/litert-lm.dll -lws2_32 -static -s -o /out/stage-$t/litert-server.exe
            cp /capi/lib/windows_x86_64/bin/litert-lm.dll /out/stage-$t/" ;;
    macos-arm64)
        clang++ -std=c++17 -O2 -arch arm64 -mmacosx-version-min=13.0 -I"$C/include" -I"$D/httplib" -I"$D/json/include" \
            "$S/litert_server.cpp" -L"$C/lib/macos_arm64" -llitert-lm -Wl,-rpath,@loader_path -o "$st/litert-server"
        install_name_tool -change @rpath/liblitert-lm.so @rpath/liblitert-lm.dylib "$st/litert-server"
        strip "$st/litert-server"
        cp "$C/lib/macos_arm64/liblitert-lm.dylib" "$st/" ;;
    *) echo "unknown target $t"; exit 1 ;;
    esac
    package "$t" "$st"
    rm -rf "$st"
done
ls -la "$O"/*.zip
