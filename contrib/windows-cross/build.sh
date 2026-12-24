#!/bin/bash
# Builds lemond.exe for Windows x64 on Linux. Run from the repo root inside mstorsjo/llvm-mingw:
#   docker run --rm -u $(id -u):$(id -g) -e HOME=/w -v $PWD:/w -w /w mstorsjo/llvm-mingw:latest bash contrib/windows-cross/build.sh
# include/ holds what that toolkit lacks: Microsoft's d3dkmt headers (github.com/microsoft/libdxg, MIT) without the
# types Windows already defines, dxcore (github.com/microsoft/DirectX-Headers, MIT) with its interface IDs, and
# header names in the capitals the code uses. OpenSSL is built from its 3.5.9 tag.
set -e; W=$PWD; H=$W/contrib/windows-cross; O=${OUT:-$W/build-windows}; T=x86_64-w64-mingw32; mkdir -p $O
git config --global --add safe.directory '*'
if [ -z "$(ls $O/ossl/lib*/libssl.a 2>/dev/null)" ]; then
  [ -d $O/ossl-src ] || git clone -q --depth 1 -b openssl-3.5.9 https://github.com/openssl/openssl $O/ossl-src
  (cd $O/ossl-src; ./Configure mingw64 no-shared no-tests no-apps no-docs no-module --prefix=$O/ossl CC=$T-clang AR=$T-ar RANLIB=$T-ranlib RC=$T-windres; make -j8 build_libs; make install_dev)
fi
F="-isystem $H/include -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -DNTDDI_VERSION=0x0A00000C"
cmake -S $W -B $O/build -G Ninja -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=AMD64 -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=$T-clang -DCMAKE_CXX_COMPILER=$T-clang++ -DCMAKE_RC_COMPILER=$T-windres -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER \
  "-DCMAKE_C_FLAGS=$F" "-DCMAKE_CXX_FLAGS=$F" -DCMAKE_EXE_LINKER_FLAGS=-static \
  "-DCMAKE_CXX_STANDARD_LIBRARIES=-lsetupapi -lversion -lws2_32 -lcrypt32 -liphlpapi -lole32 -loleaut32 -luuid -lwbemuuid -ldxgi -ladvapi32 -lshell32 -luser32 -lbcrypt" \
  -DOPENSSL_ROOT_DIR=$O/ossl -DBUILD_WEB_APP=OFF -DBUILD_TAURI_APP=OFF
ninja -C $O/build lemond
