/* config.h for the CMake build. Generated from cmake/config.h.cmake by src/Unix/CMakeLists.txt. */

#define USE_SDL 1
#define USE_SDL3 1
#define USE_SDL_VIDEO 1
#define USE_SDL_AUDIO 1

#define SIZEOF_LONG_DOUBLE @SIZEOF_LONG_DOUBLE@
#define SIZEOF_VOID_P @SIZEOF_VOID_P@

#cmakedefine ENABLE_TUNTAP 1
#cmakedefine HAVE_SIGSEGV_SKIP_INSTRUCTION 1
#cmakedefine HAVE_ASM_UCONTEXT 1
#cmakedefine HAVE_SIGINFO_T 1
#cmakedefine HAVE_SLIRP 1
#cmakedefine HAVE_SANE 1
#cmakedefine HAVE_MMAP_VM 1
#cmakedefine HAVE_MMAP_ANON 1
#cmakedefine HAVE_MMAP_ANONYMOUS 1
#cmakedefine HAVE_LOFF_T 1
#cmakedefine HAVE_CADDR_T 1

#cmakedefine HAVE_LINUX_IF_H 1
#cmakedefine HAVE_LINUX_IF_TUN_H 1

#ifndef _GNU_SOURCE
# define _GNU_SOURCE 1
#endif
