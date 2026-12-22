#!/bin/sh
# Builds the static dependencies for the Pandory DX (Linaro GCC 6.3.1, Cortex-A7 NEON). Output: $DEPS (default ./deps-prefix).
# usage: SDK=/path/to/pandorydx-toolchain sh pandory/build_deps.sh
set -e
SDK=${SDK:?set SDK to the pandorydx-toolchain checkout}
DEPS=${DEPS:-$PWD/deps-prefix}; W=${W:-$PWD/deps-work}
TC=$SDK/existing_toolchain_gcc_6.3.1_linaro; export PATH=$TC/bin:$PATH
SR=$TC/arm-linux-gnueabihf/libc
ARCH="-mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard"; CFL="$ARCH -O3 -fPIC"
mkdir -p "$DEPS" "$W"; cd "$W"
clone() { [ -d "$3" ] || git clone -q --depth 1 -b "$2" "https://github.com/$1" "$3"; }
clone openssl/openssl OpenSSL_1_1_1w openssl     # e04bd3433fd8
clone xiph/opus main opus; git -C opus fetch -q --depth 1 origin c9db67d656eb && git -C opus checkout -q c9db67d656eb
clone curl/curl curl-8_4_0 curl                  # d755a5f7c009 (curl 8.5+ needs OpenSSL 3)
clone FFmpeg/FFmpeg n4.4.5 FFmpeg                # 9bcede27c26b
( cd openssl && ./Configure linux-armv4 no-shared no-asm no-tests no-dso no-engine no-comp no-ssl3 no-idea no-md2 no-rc5 no-hw \
    --prefix="$DEPS" --cross-compile-prefix=arm-linux-gnueabihf- $CFL && make -j8 build_libs && make install_dev )
mkdir -p opus-b && ( cd opus-b && cmake -S ../opus -B . -G Ninja -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=arm \
    -DCMAKE_C_COMPILER=$TC/bin/arm-linux-gnueabihf-gcc -DCMAKE_C_FLAGS="$ARCH" -DCMAKE_C_FLAGS_RELEASE="-O3 -DNDEBUG" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DBUILD_SHARED_LIBS=OFF -DOPUS_BUILD_PROGRAMS=OFF \
    -DOPUS_BUILD_TESTING=OFF -DCMAKE_INSTALL_PREFIX="$DEPS" && ninja install )
( cd curl && autoreconf -fi >/dev/null && mkdir -p ../curl-b && cd ../curl-b && ../curl/configure --host=arm-linux-gnueabihf \
    --prefix="$DEPS" --disable-shared --enable-static --with-openssl="$DEPS" --without-libpsl --without-brotli --without-zstd \
    --without-libidn2 --without-nghttp2 --without-librtmp --without-ssh --disable-ldap --disable-ldaps --disable-rtsp --disable-dict \
    --disable-telnet --disable-tftp --disable-pop3 --disable-imap --disable-smtp --disable-gopher --disable-mqtt --disable-manual \
    --disable-docs --disable-ipv6 --disable-threaded-resolver --disable-ares --disable-ntlm --disable-unix-sockets \
    CFLAGS="$CFL" CPPFLAGS="-I$DEPS/include" LDFLAGS="-L$DEPS/lib" && make -j8 && make -C lib install && make -C include install )
mkdir -p ffmpeg-b && ( cd ffmpeg-b && ../FFmpeg/configure --prefix="$DEPS" --enable-cross-compile --cross-prefix=arm-linux-gnueabihf- \
    --arch=arm --cpu=cortex-a7 --target-os=linux --sysroot="$SR" --disable-everything --enable-decoder=h264 --enable-parser=h264 \
    --disable-programs --disable-doc --disable-avdevice --disable-avformat --disable-swscale --disable-swresample --disable-avfilter \
    --disable-postproc --disable-network --disable-debug --disable-shared --enable-static --enable-pic --enable-neon --enable-pthreads \
    --extra-cflags="$ARCH -O3" --extra-ldflags="-mfloat-abi=hard" && make -j8 && make install )
echo "deps built in $DEPS"
