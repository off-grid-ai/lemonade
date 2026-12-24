#!/bin/bash
# Builds lemond for Android arm64 (API 28). Run from the repo root on Linux:  ANDROID_NDK=<ndk 28> contrib/android/build.sh
# The engines are separate programs: set llamacpp/sdcpp/whispercpp "backend": "opencl" and "opencl_bin" in config.json.
# On the phone set HOME, TMPDIR and XDG_RUNTIME_DIR to writable folders, LD_LIBRARY_PATH to the engines' folder plus
# /vendor/lib64, and turn on "auto_evict" so models are unloaded when memory runs low.
set -e; W=$PWD; O=${OUT:-$W/build-android}; N=${ANDROID_NDK:?set ANDROID_NDK}; export ANDROID_NDK_ROOT=$N PATH=$N/toolchains/llvm/prebuilt/linux-x86_64/bin:$PATH
mkdir -p $O; J=${JOBS:-8}; NINJA=${NINJA:-$(command -v ninja)}
if [ ! -f $O/ossl/lib/libssl.a ]; then
  [ -d $O/ossl-src ] || git clone -q --depth 1 -b openssl-3.5.9 https://github.com/openssl/openssl $O/ossl-src
  (cd $O/ossl-src; ./Configure android-arm64 -D__ANDROID_API__=28 no-shared no-tests no-apps no-docs no-module --prefix=$O/ossl; make -j$J build_libs; make install_dev)
fi
cmake -S $W -B $O/build -G Ninja -DCMAKE_MAKE_PROGRAM=$NINJA -DCMAKE_TOOLCHAIN_FILE=$N/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release \
  -DOPENSSL_ROOT_DIR=$O/ossl -DOPENSSL_USE_STATIC_LIBS=TRUE -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=BOTH -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=BOTH -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=BOTH \
  -DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=TRUE -DHTTPLIB_USE_BROTLI_IF_AVAILABLE=OFF -DBUILD_WEB_APP=OFF -DBUILD_TAURI_APP=OFF
$NINJA -C $O/build -j$J lemond
$N/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip -o $O/lemond $O/build/lemond
