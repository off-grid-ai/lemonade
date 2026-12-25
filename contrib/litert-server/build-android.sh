#!/bin/bash
# Build litert-server for Android arm64 against LiteRT-LM's prebuilt C library (release litert_lm_c_api-1.2.0).
# Usage: build-android.sh <capi_dir> <deps_dir with httplib/ and json/> <out_dir>
set -e; C=$1; D=$2; O=$3; mkdir -p $O
N=${ANDROID_NDK_ROOT:-$HOME/Android/Sdk/ndk/29.0.14206865}
CXX=$N/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android30-clang++
$CXX -std=c++17 -O2 -fPIE -pie "$(dirname "$0")/litert_server.cpp" -I$C/include -I$D/httplib -I$D/json/include \
  -L$C/lib/android_arm64 -llitert-lm -Wl,-rpath,'$ORIGIN' -static-libstdc++ -o $O/litert-server
cp $C/lib/android_arm64/liblitert-lm.so $O/
$N/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip $O/litert-server
ls -la $O
