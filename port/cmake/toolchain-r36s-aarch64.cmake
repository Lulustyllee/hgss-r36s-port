# Cross-compile toolchain: Linux aarch64 (R36S / arkos4clone / dArkOS).
#
# For devices with an OLD glibc (arkos4clone: Ubuntu 19.10 base, glibc 2.30) use a Debian 10
# "buster" arm64 sysroot (glibc 2.28): debootstrap --foreign buster + dpkg-deb -x of libc6-dev,
# libgcc-8-dev, linux-libc-dev, libsdl2-dev (2.32.x headers); replace libSDL2.so by symlinks to the
# device libSDL2-2.0.so.0.3200.10. Make absolute symlinks in the sysroot relative/rooted in it.
# Newer devices (glibc 2.36) can use a Debian 12 bookworm sysroot.
#   export PHG_R36S_SYSROOT=$HOME/sysroot-bookworm      # Debian 12 arm64 root with libsdl2-dev
#   cmake -S . -B build-r36s -G Ninja \
#       -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-r36s-aarch64.cmake \
#       -DPHG_PREBUILT_HOSTTOOLS=<native build>/hosttools \
#       -DPython3_EXECUTABLE=/usr/bin/python3 -DPHG_FETCH_SDL2=OFF
#   (hosttools = msgenc jsonproc csv2bin phg_gen_fx_consts from a native build)
#
# Needs clang >= 18 (the PC_PTR32 fields use __ptr32 on aarch64) and the GNU
# cross linker (ld.bfd): the executable is linked at 0x10000000 with
# -Ttext-segment, which lld rejects.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

if(NOT DEFINED PHG_R36S_SYSROOT AND DEFINED ENV{PHG_R36S_SYSROOT})
    set(PHG_R36S_SYSROOT "$ENV{PHG_R36S_SYSROOT}")
endif()
if(NOT PHG_R36S_SYSROOT)
    message(FATAL_ERROR "Set PHG_R36S_SYSROOT (arm64 Debian sysroot with libsdl2-dev)")
endif()

set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_C_COMPILER_TARGET aarch64-linux-gnu)
set(CMAKE_CXX_COMPILER_TARGET aarch64-linux-gnu)
set(CMAKE_SYSROOT "${PHG_R36S_SYSROOT}")
set(_phg_ld aarch64-linux-gnu-ld.bfd)
set(CMAKE_EXE_LINKER_FLAGS_INIT "--ld-path=${_phg_ld}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "--ld-path=${_phg_ld}")

# Target ARM Cortex-A35 (ARMv8.0-A): no extensions beyond the baseline.
set(CMAKE_C_FLAGS_INIT "-mcpu=cortex-a35")
set(CMAKE_CXX_FLAGS_INIT "-mcpu=cortex-a35")

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_FIND_ROOT_PATH "${PHG_R36S_SYSROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Debian multiarch layout inside the sysroot (find_package(SDL2 CONFIG) looks here).
set(CMAKE_LIBRARY_ARCHITECTURE aarch64-linux-gnu)
set(CMAKE_PREFIX_PATH "${PHG_R36S_SYSROOT}/usr")
