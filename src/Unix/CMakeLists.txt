# basilisk68k (68k Macintosh emulator) build for Linux with GCC and SDL3.
#
# Replaces configure.ac and Makefile.in. It keeps the autotools options
# (ENABLE_*, WITH_*, FPE, ADDRESSING), the same runtime probes and the same
# config.h macros. Build with:
#   cmake -S src/Unix -B build && cmake --build build -j
# Set PKG_CONFIG_PATH if SDL3 is not in the default pkg-config path.

cmake_minimum_required(VERSION 3.16)
project(basilisk68k VERSION 2.0 LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Linux is the only supported platform (CMAKE_SYSTEM_NAME is ${CMAKE_SYSTEM_NAME}).")
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/config.h")
  message(FATAL_ERROR "${CMAKE_CURRENT_SOURCE_DIR}/config.h is left over from an autotools build and would shadow the CMake config.h. Delete it and configure again.")
endif()

# Same default flags as configure (-g -O2) unless CFLAGS or CXXFLAGS are set.
# Release skips this so it gets CMake's -O3 -DNDEBUG with no debug info.
foreach(lang C CXX)
  if(NOT CMAKE_${lang}_FLAGS AND NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    set(CMAKE_${lang}_FLAGS "-g -O2" CACHE STRING "Flags for ${lang} builds" FORCE)
  endif()
endforeach()

option(ENABLE_STANDALONE_GUI "Build basilisk68kGUI, a standalone settings window" OFF)
option(ENABLE_VOSF "Enable video on SEGV signals" OFF)
option(ENABLE_JIT_COMPILER "Enable the JIT compiler" ON)
option(WITH_BINCUE "Allow CD-ROM images in bin/cue mode" OFF)
option(ENABLE_WERROR "Treat compiler warnings in the project's own code as errors" OFF)
set(FPE "auto" CACHE STRING "FPU emulation core: auto, ieee or uae")
set(ADDRESSING "fastest" CACHE STRING "Addressing mode: fastest, real, direct or banks")
set_property(CACHE FPE PROPERTY STRINGS auto ieee uae)
set_property(CACHE ADDRESSING PROPERTY STRINGS fastest real direct banks)
if(NOT FPE MATCHES "^(auto|ieee|uae)$")
  message(FATAL_ERROR "FPE must be auto, ieee or uae (got '${FPE}').")
endif()
if(NOT ADDRESSING MATCHES "^(fastest|real|direct|banks)$")
  message(FATAL_ERROR "ADDRESSING must be fastest, real, direct or banks (got '${ADDRESSING}').")
endif()

include(CheckIncludeFile)
include(CheckFunctionExists)
include(CheckLibraryExists)
include(CheckCSourceCompiles)
include(CheckCCompilerFlag)
include(CheckCXXCompilerFlag)
include(CheckTypeSize)
include(TestBigEndian)
include(GNUInstallDirs)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3>=3.0)
find_package(Threads REQUIRED)

get_filename_component(BII_SRC "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(BII_DATADIR "${CMAKE_INSTALL_FULL_DATADIR}/basilisk68k")

# Maps a name such as sys/mman.h or sqrtl to its config macro (HAVE_SYS_MMAN_H, HAVE_SQRTL).
function(bii_have_macro name out)
  string(TOUPPER "${name}" upper)
  string(REGEX REPLACE "[^A-Z0-9]" "_" upper "${upper}")
  set(${out} "HAVE_${upper}" PARENT_SCOPE)
endfunction()

# Builds cmake/tests/<source> with the NAME[=VALUE] macros given after it, and runs it.
# <var> gets the exit status.
function(bii_run_probe var source)
  set(defines)
  foreach(d IN LISTS ARGN)
    list(APPEND defines "-D${d}")
  endforeach()
  try_run(BII_RUN_${var} BII_BUILT_${var}
    "${CMAKE_CURRENT_BINARY_DIR}/probes/${var}"
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/tests/${source}"
    COMPILE_DEFINITIONS ${defines}
    CMAKE_FLAGS "-DINCLUDE_DIRECTORIES=${BII_SRC}/CrossPlatform"
    COMPILE_OUTPUT_VARIABLE build_log)
  if(NOT BII_BUILT_${var})
    message(FATAL_ERROR "Probe ${var} does not build:\n${build_log}")
  endif()
  set(${var} "${BII_RUN_${var}}" PARENT_SCOPE)
endfunction()

# Macros for the probes: the HAVE_* values that configure.ac had defined before each run test.
function(bii_confdefs out)
  set(defs)
  foreach(m HAVE_UNISTD_H HAVE_FCNTL_H HAVE_SYS_MMAN_H HAVE_MMAP HAVE_MUNMAP HAVE_MPROTECT
            HAVE_MMAP_VM HAVE_MMAP_ANON HAVE_MMAP_ANONYMOUS HAVE_SIGACTION HAVE_SIGNAL
            HAVE_SIGINFO_T HAVE_ASM_UCONTEXT)
    if(${m})
      list(APPEND defs "${m}=1")
    endif()
  endforeach()
  set(${out} "${defs}" PARENT_SCOPE)
endfunction()

# Config lines whose value cannot be a plain #cmakedefine.
function(bii_define_line name value out)
  if(NOT "${value}" STREQUAL "")
    set(${out} "#define ${name} ${value}" PARENT_SCOPE)
  else()
    set(${out} "/* #undef ${name} */" PARENT_SCOPE)
  endif()
endfunction()

# Headers (AC_CHECK_HEADERS).
set(BII_HEADERS
  stdio.h stdlib.h stdint.h string.h strings.h wchar.h inttypes.h
  unistd.h fcntl.h sys/types.h sys/time.h sys/mman.h
  readline.h history.h readline/readline.h readline/history.h
  sys/socket.h sys/ioctl.h sys/filio.h sys/bitypes.h sys/wait.h
  sys/poll.h sys/select.h arpa/inet.h
  sys/stropts.h stropts.h login.h sys/bsdtty.h sys/stat.h util.h pty.h
  minix/config.h ieee754.h ieeefp.h floatingpoint.h nan.h)
foreach(header IN LISTS BII_HEADERS)
  bii_have_macro("${header}" have_var)
  check_include_file("${header}" ${have_var})
endforeach()

set(CMAKE_EXTRA_INCLUDE_FILES sys/types.h sys/socket.h)
check_include_file(linux/if.h HAVE_LINUX_IF_H)
check_include_file(linux/if_tun.h HAVE_LINUX_IF_TUN_H)
check_include_file(net/if.h HAVE_NET_IF_H)
check_include_file(net/if_tun.h HAVE_NET_IF_TUN_H)
unset(CMAKE_EXTRA_INCLUDE_FILES)

# Functions (AC_CHECK_FUNCS). The libm functions are checked against -lm, as configure does.
set(CMAKE_REQUIRED_LIBRARIES m)
set(BII_FUNCTIONS
  pthread_cond_init pthread_cancel pthread_testcancel pthread_mutexattr_setprotocol
  pthread_mutexattr_settype pthread_mutexattr_setpshared sem_init strdup strerror cfmakeraw
  clock_gettime clock_nanosleep sigaction signal mmap mprotect munmap poll inet_aton
  openpty _getpty vhangup strlcpy atanh isnan isinf finite isnormal signbit)
foreach(fn IN LISTS BII_FUNCTIONS)
  bii_have_macro("${fn}" have_var)
  check_function_exists("${fn}" ${have_var})
endforeach()
unset(CMAKE_REQUIRED_LIBRARIES)

check_library_exists(m cos "" HAVE_LIBM)
check_library_exists(posix4 sem_init "" HAVE_LIBPOSIX4)
set(BII_LINK_LIBS PkgConfig::SDL3 Threads::Threads)
if(HAVE_LIBM)
  list(APPEND BII_LINK_LIBS m)
endif()
if(HAVE_LIBPOSIX4)
  list(APPEND BII_LINK_LIBS posix4)
endif()
if(NOT HAVE_OPENPTY)
  check_library_exists(util openpty "" BII_OPENPTY_IN_UTIL)
  if(BII_OPENPTY_IN_UTIL)
    set(HAVE_OPENPTY ON)
    list(APPEND BII_LINK_LIBS util)
  endif()
endif()

if(EXISTS "/dev/ptc")
  set(HAVE_DEV_PTS_AND_PTC ON)
endif()

if(NOT HAVE_SEM_INIT)
  set(BII_SEM_SOURCES posix_sem.cpp)
endif()

# Sizes and types (AC_CHECK_SIZEOF, AC_CHECK_TYPES).
check_type_size(short SIZEOF_SHORT)
check_type_size(int SIZEOF_INT)
check_type_size(long SIZEOF_LONG)
check_type_size("long long" SIZEOF_LONG_LONG)
check_type_size(float SIZEOF_FLOAT)
check_type_size(double SIZEOF_DOUBLE)
check_type_size("long double" SIZEOF_LONG_DOUBLE)
check_type_size("void*" SIZEOF_VOID_P)

set(CMAKE_EXTRA_INCLUDE_FILES sys/types.h)
check_type_size(loff_t LOFF_T)
check_type_size(caddr_t CADDR_T)
unset(CMAKE_EXTRA_INCLUDE_FILES)

check_c_source_compiles("
#include <sys/types.h>
#include <sys/socket.h>
int main(void) { socklen_t len = 42; (void)len; return 0; }" HAVE_SOCKLEN_T)
if(HAVE_SOCKLEN_T)
  set(BII_LINE_SOCKLEN_T "/* #undef socklen_t */")
else()
  set(BII_LINE_SOCKLEN_T "#define socklen_t int")
endif()

test_big_endian(WORDS_BIGENDIAN)

# TUN/TAP (Linux only).
check_c_source_compiles("
#include <sys/socket.h>
#include <linux/if.h>
#include <linux/if_tun.h>
#include <string.h>
int main(void) { struct ifreq ifr; memset(&ifr, 0, sizeof(ifr)); ifr.ifr_flags = IFF_TAP | IFF_NO_PI; return 0; }" ENABLE_TUNTAP)

# Compiler and linker capabilities.
set(CMAKE_REQUIRED_LINK_OPTIONS "-no-pie")
check_c_source_compiles("int main(void) { return 0; }" BII_HAVE_NO_PIE)
unset(CMAKE_REQUIRED_LINK_OPTIONS)

check_c_source_compiles("
#if !(__GNUC__ >= 3)
# error gcc < 3
#endif
int main(void) { return 0; }" HAVE_GCC30)

check_c_source_compiles("__asm__(\".p2align 5\");
int main(void) { return 0; }" HAVE_GAS)

check_cxx_compiler_flag(-fno-merge-constants BII_HAVE_NO_MERGE_CONSTANTS)
check_cxx_compiler_flag(-fno-gcse-sm BII_HAVE_NO_GCSE_SM)
check_c_compiler_flag(-fno-strict-aliasing BII_HAVE_NO_STRICT_ALIASING)

if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
  set(HAVE_X86_64 ON)
else()
  set(HAVE_X86_64 OFF)
endif()

# Run probes (AC_RUN_IFELSE). cmake/tests holds the programs; the CrossPlatform sources are included from there.
set(HAVE_MMAP_VM OFF)
if(HAVE_MMAP AND HAVE_MUNMAP AND HAVE_MPROTECT)
  set(HAVE_MMAP_VM ON)
endif()

if(HAVE_MMAP_VM)
  bii_confdefs(defs)
  bii_run_probe(BII_PROBE_MMAP_ANON vm_probe.cpp ${defs} CONFIGURE_TEST_VM_MAP TEST_VM_MMAP_ANON HAVE_MMAP_ANON=1)
  if(BII_PROBE_MMAP_ANON STREQUAL "0")
    set(HAVE_MMAP_ANON ON)
  endif()

  bii_confdefs(defs)
  bii_run_probe(BII_PROBE_MMAP_ANONYMOUS vm_probe.cpp ${defs} CONFIGURE_TEST_VM_MAP TEST_VM_MMAP_ANON HAVE_MMAP_ANONYMOUS=1)
  if(BII_PROBE_MMAP_ANONYMOUS STREQUAL "0")
    set(HAVE_MMAP_ANONYMOUS ON)
  endif()

  set(BII_MPROTECT_WORKS ON)
  bii_confdefs(defs)
  foreach(mode NONE_READ NONE_WRITE READ_WRITE)
    bii_run_probe(BII_PROBE_MPROT_${mode} vm_probe.cpp ${defs} CONFIGURE_TEST_VM_MAP TEST_VM_PROT_${mode})
    if(BII_PROBE_MPROT_${mode} STREQUAL "0")
      set(BII_MPROTECT_WORKS OFF)
    endif()
  endforeach()
  bii_run_probe(BII_PROBE_MPROT_RDWR_WRITE vm_probe.cpp ${defs} CONFIGURE_TEST_VM_MAP TEST_VM_PROT_RDWR_WRITE)
  if(NOT BII_PROBE_MPROT_RDWR_WRITE STREQUAL "0")
    set(BII_MPROTECT_WORKS OFF)
  endif()
  set(HAVE_MMAP_VM ${BII_MPROTECT_WORKS})
endif()

bii_confdefs(defs)
bii_run_probe(BII_PROBE_SIGNAL signal_probe.cpp ${defs})
if(BII_PROBE_SIGNAL STREQUAL "0")
  set(SIGNAL_NEED_REINSTALL ON)
endif()
bii_run_probe(BII_PROBE_SIGACTION signal_probe.cpp ${defs} BII_USE_SIGACTION=1)
if(BII_PROBE_SIGACTION STREQUAL "0")
  set(SIGACTION_NEED_REINSTALL ON)
endif()

bii_confdefs(defs)
bii_run_probe(BII_PROBE_ASM_SIGINFO sigsegv_probe.cpp ${defs} HAVE_ASM_UCONTEXT=1 HAVE_SIGINFO_T=1 CONFIGURE_TEST_SIGSEGV_RECOVERY)
set(BII_ASM_SIGINFO OFF)
if(BII_PROBE_ASM_SIGINFO STREQUAL "0")
  set(BII_ASM_SIGINFO ON)
  set(HAVE_ASM_UCONTEXT ON)
  set(HAVE_SIGINFO_T ON)
endif()

bii_confdefs(defs)
bii_run_probe(BII_PROBE_SIGINFO sigsegv_probe.cpp ${defs} HAVE_SIGINFO_T=1 CONFIGURE_TEST_SIGSEGV_RECOVERY)
if(BII_PROBE_SIGINFO STREQUAL "0")
  set(HAVE_SIGINFO_T ON)
endif()

set(CAN_VOSF OFF)
if(BII_ASM_SIGINFO OR BII_PROBE_SIGINFO STREQUAL "0")
  set(CAN_VOSF ON)
endif()

bii_confdefs(defs)
bii_run_probe(BII_PROBE_SKIP_INSTRUCTION sigsegv_probe.cpp ${defs} HAVE_SIGSEGV_SKIP_INSTRUCTION=1 CONFIGURE_TEST_SIGSEGV_RECOVERY)
if(BII_PROBE_SKIP_INSTRUCTION STREQUAL "0")
  set(HAVE_SIGSEGV_SKIP_INSTRUCTION ON)
endif()

bii_run_probe(BII_PROBE_BYTE_BITFIELDS byte_bitfields.cpp)
set(CAN_SLIRP OFF)
if(BII_PROBE_BYTE_BITFIELDS STREQUAL "0")
  set(CAN_SLIRP ON)
endif()
set(HAVE_SLIRP ${CAN_SLIRP})

# Float format (IEEE 754 little-endian or big-endian). The probe exits 2 for any other format.
bii_run_probe(BII_PROBE_FLOAT_FORMAT float_format.c)
if(BII_PROBE_FLOAT_FORMAT STREQUAL "0")
  set(FLOAT_IS_IEEE ON)
elseif(BII_PROBE_FLOAT_FORMAT STREQUAL "1")
  set(FLOAT_IS_IEEE ON)
  set(FLOAT_BIG_ENDIAN ON)
else()
  message(FATAL_ERROR "Only IEEE 754 floating point hosts are supported.")
endif()
if(FLOAT_BIG_ENDIAN AND NOT WORDS_BIGENDIAN)
  set(HOST_FLOAT_WORDS_BIG_ENDIAN ON)
endif()

# Addressing mode (ADDRESSING_TEST_ORDER in configure.ac).
if(ADDRESSING STREQUAL "fastest")
  set(addressing_order direct banks)
else()
  set(addressing_order ${ADDRESSING})
endif()
set(ADDRESSING_MODE "")
foreach(am IN LISTS addressing_order)
  if(am STREQUAL "real" AND CAN_VOSF)
    set(ADDRESSING_MODE "real")
    break()
  elseif(am STREQUAL "direct" AND CAN_VOSF)
    set(ADDRESSING_MODE "direct")
    break()
  elseif(am STREQUAL "banks")
    set(ADDRESSING_MODE "memory banks")
    break()
  endif()
endforeach()
if(ADDRESSING_MODE STREQUAL "")
  message(WARNING "No suitable addressing mode in ${addressing_order}, using memory banks")
  set(ADDRESSING_MODE "memory banks")
endif()

set(ENABLE_VOSF_ACTIVE OFF)
if(ENABLE_VOSF AND CAN_VOSF)
  set(ENABLE_VOSF_ACTIVE ON)
endif()

# JIT compiler: x86-64 with GCC and GAS, banked memory is not supported.
set(CAN_JIT OFF)
if(HAVE_X86_64 AND HAVE_GCC30 AND HAVE_GAS)
  set(CAN_JIT ON)
endif()
set(WANT_JIT ${ENABLE_JIT_COMPILER})
if(WANT_JIT AND ADDRESSING_MODE STREQUAL "memory banks")
  message(WARNING "The JIT Compiler requires Direct Addressing, disabling")
  set(WANT_JIT OFF)
endif()
if(WANT_JIT AND NOT CAN_JIT)
  set(WANT_JIT OFF)
endif()

# FPU core (the JIT supports only the IEEE core).
if(FPE STREQUAL "auto")
  set(fpe_order ieee uae)
else()
  set(fpe_order ${FPE})
endif()
if(WANT_JIT)
  if(NOT FPE MATCHES "^(auto|ieee)$")
    message(WARNING "Forcing use of the IEEE FPU core, as the JIT compiler supports only this one.")
  endif()
  set(fpe_order ieee)
endif()

set(FPE_CORE "")
foreach(core IN LISTS fpe_order)
  if(core STREQUAL "ieee" AND FLOAT_IS_IEEE)
    set(FPE_CORE "ieee")
    break()
  elseif(core STREQUAL "uae")
    set(FPE_CORE "uae")
    break()
  endif()
endforeach()
if(FPE_CORE STREQUAL "")
  message(FATAL_ERROR "Sorry, no suitable FPU core found in ${FPE}")
endif()

if(FPE_CORE STREQUAL "ieee")
  set(FPU_SOURCE ../uae_cpu/fpu/fpu_ieee.cpp)
  set(FPU_DEFINE FPU_IEEE)
  set(CMAKE_REQUIRED_LIBRARIES m)
  foreach(fn isnanl isinfl logl log10l expl powl fabsl sqrtl sinl cosl tanl sinhl coshl tanhl
             asinl acosl atanl asinhl acoshl atanhl floorl ceill)
    bii_have_macro("${fn}" have_var)
    check_function_exists("${fn}" ${have_var})
  endforeach()
  unset(CMAKE_REQUIRED_LIBRARIES)
else()
  set(FPU_SOURCE ../uae_cpu/fpu/fpu_uae.cpp)
  set(FPU_DEFINE FPU_UAE)
endif()

if(WANT_JIT)
  set(JIT_SOURCES ../uae_cpu/compiler/compemu_support.cpp ../uae_cpu/compiler/compemu_fpp.cpp)
endif()

# Compile flags and definitions shared by every target in this directory.
include_directories(BEFORE
  "${CMAKE_CURRENT_BINARY_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${BII_SRC}/include"
  "${BII_SRC}/CrossPlatform"
  "${BII_SRC}/imgui"
  "${BII_SRC}/imgui/backends"
  "${BII_SRC}/uae_cpu")
include_directories(${SDL3_INCLUDE_DIRS})

add_compile_definitions(HAVE_CONFIG_H OS_linux _REENTRANT ${FPU_DEFINE} "DATADIR=\"${BII_DATADIR}\"")
add_compile_options(-fwrapv)
if(BII_HAVE_NO_MERGE_CONSTANTS)
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fno-merge-constants>)
endif()
if(BII_HAVE_NO_GCSE_SM)
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fno-gcse-sm>)
endif()
if(HAVE_X86_64 AND HAVE_GCC30)
  add_compile_definitions(UNALIGNED_PROFITABLE)
endif()
if(HAVE_X86_64 AND HAVE_GCC30 AND HAVE_GAS)
  add_compile_definitions(X86_64_ASSEMBLY OPTIMIZED_FLAGS)
endif()
if(ADDRESSING_MODE STREQUAL "direct")
  add_compile_definitions(DIRECT_ADDRESSING)
elseif(ADDRESSING_MODE STREQUAL "real")
  add_compile_definitions(REAL_ADDRESSING)
endif()
if(WANT_JIT)
  add_compile_definitions(USE_JIT USE_JIT_FPU)
endif()
if(WITH_BINCUE)
  add_compile_definitions(BINCUE)
endif()
if(BII_HAVE_NO_PIE)
  add_link_options(-no-pie)
endif()

if(ENABLE_VOSF_ACTIVE)
  set(BII_LINE_ENABLE_VOSF "#define ENABLE_VOSF 1")
else()
  set(BII_LINE_ENABLE_VOSF "/* #undef ENABLE_VOSF */")
endif()
bii_define_line(HOST_FLOAT_FORMAT IEEE_FLOAT_FORMAT BII_LINE_HOST_FLOAT_FORMAT)

configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/config.h.cmake" "${CMAKE_CURRENT_BINARY_DIR}/config.h" @ONLY)

# Sources.
set(BII_UAE_SOURCES
  ../uae_cpu/basilisk_glue.cpp ../uae_cpu/memory.cpp ../uae_cpu/newcpu.cpp ../uae_cpu/readcpu.cpp
  ${FPU_SOURCE})
set(BII_GEN_CPUDEFS "${CMAKE_CURRENT_BINARY_DIR}/cpudefs.cpp")
set(BII_GEN_CPUEMU "${CMAKE_CURRENT_BINARY_DIR}/cpuemu.cpp")
set(BII_GEN_CPUSTBL "${CMAKE_CURRENT_BINARY_DIR}/cpustbl.cpp")
set(BII_GEN_COMPEMU "${CMAKE_CURRENT_BINARY_DIR}/compemu.cpp")
set(BII_GEN_COMPSTBL "${CMAKE_CURRENT_BINARY_DIR}/compstbl.cpp")

set(BII_MAIN_SOURCES
  ../main.cpp ../prefs.cpp ../prefs_items.cpp sys_unix.cpp ../rom_patches.cpp ../slot_rom.cpp
  ../rsrc_patches.cpp ../emul_op.cpp ../macos_util.cpp ../xpram.cpp xpram_unix.cpp ../timer.cpp ../cpu_speed.cpp
  timer_unix.cpp ../adb.cpp ../serial.cpp ../ether.cpp ../sony.cpp ../disk.cpp ../cdrom.cpp
  ../scsi.cpp ../video.cpp ../audio.cpp ../extfs.cpp disk_sparsebundle.cpp tinyxml2.cpp
  ../user_strings.cpp user_strings_unix.cpp sshpty.c strlcpy.c rpc_unix.cpp gdb_stub.cpp
  ../CrossPlatform/vm_alloc.cpp ../CrossPlatform/sigsegv.cpp ../CrossPlatform/video_blit.cpp
  ../SDL/video_sdl3.cpp extfs_unix.cpp serial_unix.cpp ether_unix.cpp Linux/scsi_linux.cpp
  ../SDL/audio_sdl3.cpp ../SDL/gamepad_sdl3.cpp gamepad_unix.cpp prefs_editor_imgui.cpp imgui_app.cpp
  ../imgui/imgui.cpp ../imgui/imgui_draw.cpp ../imgui/imgui_tables.cpp ../imgui/imgui_widgets.cpp
  ../imgui/backends/imgui_impl_sdl3.cpp ../imgui/backends/imgui_impl_sdlrenderer3.cpp
  main_unix.cpp prefs_unix.cpp ../dummy/clip_dummy.cpp
  ${BII_UAE_SOURCES}
  ${BII_GEN_CPUDEFS} ${BII_GEN_CPUSTBL}
  ${BII_SEM_SOURCES})
if(CAN_SLIRP)
  list(APPEND BII_MAIN_SOURCES slirp_glue.cpp)
endif()
if(WITH_BINCUE)
  list(APPEND BII_MAIN_SOURCES ../bincue.cpp)
endif()
if(WANT_JIT)
  list(APPEND BII_MAIN_SOURCES ${BII_GEN_COMPSTBL} ${JIT_SOURCES})
endif()

set(BII_GUI_SOURCES
  ../prefs.cpp prefs_unix.cpp prefs_editor_imgui.cpp imgui_app.cpp gamepad_unix.cpp
  ../imgui/imgui.cpp ../imgui/imgui_draw.cpp ../imgui/imgui_tables.cpp ../imgui/imgui_widgets.cpp
  ../imgui/backends/imgui_impl_sdl3.cpp ../imgui/backends/imgui_impl_sdlrenderer3.cpp
  ../prefs_items.cpp ../user_strings.cpp user_strings_unix.cpp xpram_unix.cpp sys_unix.cpp rpc_unix.cpp)
if(WITH_BINCUE)
  list(APPEND BII_GUI_SOURCES ../bincue.cpp)
endif()

if(CAN_SLIRP)
  set(BII_SLIRP_SOURCES
    ../libslirp/src/arp_table.c ../libslirp/src/bootp.c ../libslirp/src/cksum.c ../libslirp/src/dhcpv6.c
    ../libslirp/src/dnssearch.c ../libslirp/src/if.c ../libslirp/src/ip6_icmp.c ../libslirp/src/ip6_input.c
    ../libslirp/src/ip6_output.c ../libslirp/src/ip_icmp.c ../libslirp/src/ip_input.c ../libslirp/src/ip_output.c
    ../libslirp/src/mbuf.c ../libslirp/src/misc.c ../libslirp/src/ncsi.c ../libslirp/src/ndp_table.c
    ../libslirp/src/sbuf.c ../libslirp/src/slirp.c ../libslirp/src/socket.c ../libslirp/src/state.c
    ../libslirp/src/stream.c ../libslirp/src/tcp_input.c ../libslirp/src/tcp_output.c ../libslirp/src/tcp_subr.c
    ../libslirp/src/tcp_timer.c ../libslirp/src/tftp.c ../libslirp/src/udp.c ../libslirp/src/udp6.c
    ../libslirp/src/util.c ../libslirp/src/version.c ../libslirp/src/vmstate.c
    ../libslirp/compat/glib-compat.c)
  add_library(bii_slirp OBJECT ${BII_SLIRP_SOURCES})
  target_compile_definitions(bii_slirp PRIVATE BUILDING_LIBSLIRP)
  target_include_directories(bii_slirp PRIVATE "${BII_SRC}/libslirp/compat")
  if(BII_HAVE_NO_STRICT_ALIASING)
    target_compile_options(bii_slirp PRIVATE -fno-strict-aliasing)
  endif()
endif()

# Generators. Their outputs are written to the build directory, as configure's make did in src/Unix.
add_executable(build68k ../uae_cpu/build68k.c)
add_executable(gencpu ../uae_cpu/gencpu.c ../uae_cpu/readcpu.cpp ${BII_GEN_CPUDEFS})
add_custom_command(OUTPUT ${BII_GEN_CPUDEFS}
  COMMAND build68k < "${BII_SRC}/uae_cpu/table68k" > "${BII_GEN_CPUDEFS}"
  DEPENDS build68k "${BII_SRC}/uae_cpu/table68k"
  WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
add_custom_command(OUTPUT ${BII_GEN_CPUEMU} ${BII_GEN_CPUSTBL} "${CMAKE_CURRENT_BINARY_DIR}/cputbl.h"
  COMMAND gencpu
  DEPENDS gencpu
  WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
if(WANT_JIT)
  add_executable(gencomp ../uae_cpu/compiler/gencomp.c ../uae_cpu/readcpu.cpp ${BII_GEN_CPUDEFS})
  add_custom_command(OUTPUT ${BII_GEN_COMPEMU} ${BII_GEN_COMPSTBL} "${CMAKE_CURRENT_BINARY_DIR}/comptbl.h"
    COMMAND gencomp
    DEPENDS gencomp
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
endif()

# CPU variants. The same generated source is built once per PART_N, with NOFLAGS for the JIT variants.
set(BII_CPU_OBJECT_LIBS)
foreach(part RANGE 1 8)
  add_library(bii_cpuemu_${part} OBJECT "${BII_GEN_CPUEMU}")
  target_compile_definitions(bii_cpuemu_${part} PRIVATE PART_${part})
  list(APPEND BII_CPU_OBJECT_LIBS bii_cpuemu_${part})
  if(WANT_JIT)
    add_library(bii_cpuemu_nf_${part} OBJECT "${BII_GEN_CPUEMU}")
    target_compile_definitions(bii_cpuemu_nf_${part} PRIVATE PART_${part} NOFLAGS)
    add_library(bii_compemu_${part} OBJECT "${BII_GEN_COMPEMU}")
    target_compile_definitions(bii_compemu_${part} PRIVATE PART_${part})
    list(APPEND BII_CPU_OBJECT_LIBS bii_cpuemu_nf_${part} bii_compemu_${part})
  endif()
endforeach()
if(WANT_JIT)
  add_library(bii_cpustbl_nf OBJECT "${BII_GEN_CPUSTBL}")
  target_compile_definitions(bii_cpustbl_nf PRIVATE NOFLAGS)
  list(APPEND BII_CPU_OBJECT_LIBS bii_cpustbl_nf)
endif()

add_executable(basilisk68k ${BII_MAIN_SOURCES})
target_link_libraries(basilisk68k PRIVATE ${BII_CPU_OBJECT_LIBS} ${BII_LINK_LIBS})
if(CAN_SLIRP)
  target_link_libraries(basilisk68k PRIVATE bii_slirp)
endif()

if(ENABLE_STANDALONE_GUI)
  add_executable(basilisk68kGUI ${BII_GUI_SOURCES})
  target_compile_definitions(basilisk68kGUI PRIVATE STANDALONE_GUI)
  target_link_libraries(basilisk68kGUI PRIVATE ${BII_LINK_LIBS})
endif()

# Warnings for the project's own targets. Vendored libslirp (bii_slirp) keeps its upstream defaults.
set(BII_WARNING_FLAGS -Wall -Wextra)
if(ENABLE_WERROR)
  list(APPEND BII_WARNING_FLAGS -Werror)
endif()
set(BII_WARNING_TARGETS build68k gencpu basilisk68k ${BII_CPU_OBJECT_LIBS})
if(WANT_JIT)
  list(APPEND BII_WARNING_TARGETS gencomp)
endif()
if(ENABLE_STANDALONE_GUI)
  list(APPEND BII_WARNING_TARGETS basilisk68kGUI)
endif()
foreach(target IN LISTS BII_WARNING_TARGETS)
  target_compile_options(${target} PRIVATE ${BII_WARNING_FLAGS})
endforeach()

# Install and uninstall (make install and make uninstall in configure's Makefile).
install(TARGETS basilisk68k RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(ENABLE_STANDALONE_GUI)
  install(TARGETS basilisk68kGUI RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
install(FILES ../SDL/keycodes gamecontrollerdb.txt tunconfig DESTINATION ${CMAKE_INSTALL_DATADIR}/basilisk68k)
# Copied beside the built executables, where gamepad_load_database() looks first
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/gamecontrollerdb.txt" "${CMAKE_CURRENT_BINARY_DIR}/gamecontrollerdb.txt" COPYONLY)

configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/cmake_uninstall.cmake.in"
  "${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake" @ONLY)
add_custom_target(uninstall COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake")
