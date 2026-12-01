/* config.h for the CMake build. Generated from cmake/config.h.cmake by src/Unix/CMakeLists.txt. */

#define PACKAGE_NAME "Basilisk II"
#define PACKAGE_TARNAME "BasiliskII"
#define PACKAGE_VERSION "@PROJECT_VERSION@"
#define PACKAGE_STRING "Basilisk II @PROJECT_VERSION@"
#define PACKAGE_BUGREPORT "Christian.Bauer@uni-mainz.de"
#define PACKAGE_URL ""
#define PACKAGE "Basilisk II"
#define VERSION "@PROJECT_VERSION@"

#define USE_SDL 1
#define USE_SDL3 1
#define USE_SDL_VIDEO 1
#define USE_SDL_AUDIO 1
#define STDC_HEADERS 1
#define HOST_FLOAT_FORMAT IEEE_FLOAT_FORMAT
@BII_LINE_HOST_FLOAT_FORMAT@
#cmakedefine HOST_FLOAT_WORDS_BIG_ENDIAN 1
#cmakedefine WORDS_BIGENDIAN 1
/* #undef TM_IN_SYS_TIME */
/* #undef NO_MINUS_C_MINUS_O */
/* #undef const */
/* #undef inline */
/* #undef off_t */
/* #undef size_t */
/* #undef _FILE_OFFSET_BITS */
/* #undef _LARGE_FILES */
@BII_LINE_SOCKLEN_T@

#define SIZEOF_SHORT @SIZEOF_SHORT@
#define SIZEOF_INT @SIZEOF_INT@
#define SIZEOF_LONG @SIZEOF_LONG@
#define SIZEOF_LONG_LONG @SIZEOF_LONG_LONG@
#define SIZEOF_FLOAT @SIZEOF_FLOAT@
#define SIZEOF_DOUBLE @SIZEOF_DOUBLE@
#define SIZEOF_LONG_DOUBLE @SIZEOF_LONG_DOUBLE@
#define SIZEOF_VOID_P @SIZEOF_VOID_P@

#cmakedefine ENABLE_TUNTAP 1
@BII_LINE_ENABLE_VOSF@
#cmakedefine HAVE_SIGSEGV_SKIP_INSTRUCTION 1
#cmakedefine HAVE_ASM_UCONTEXT 1
#cmakedefine HAVE_SIGINFO_T 1
#cmakedefine HAVE_SLIRP 1
#cmakedefine HAVE_MMAP_VM 1
#cmakedefine HAVE_MMAP_ANON 1
#cmakedefine HAVE_MMAP_ANONYMOUS 1
#cmakedefine HAVE_MMAP 1
#cmakedefine HAVE_MUNMAP 1
#cmakedefine HAVE_MPROTECT 1
#cmakedefine SIGNAL_NEED_REINSTALL 1
#cmakedefine SIGACTION_NEED_REINSTALL 1
#cmakedefine HAVE_SIGACTION 1
#cmakedefine HAVE_SIGNAL 1
#cmakedefine HAVE_LOFF_T 1
#cmakedefine HAVE_CADDR_T 1
#cmakedefine HAVE_DEV_PTS_AND_PTC 1
#cmakedefine HAVE_LIBM 1
#cmakedefine HAVE_LIBPOSIX4 1
#cmakedefine HAVE_LIBVHD 1

#cmakedefine HAVE_ACOSHL 1
#cmakedefine HAVE_ACOSL 1
#cmakedefine HAVE_ASINHL 1
#cmakedefine HAVE_ASINL 1
#cmakedefine HAVE_ATANH 1
#cmakedefine HAVE_ATANHL 1
#cmakedefine HAVE_ATANL 1
#cmakedefine HAVE_CEILL 1
#cmakedefine HAVE_COSHL 1
#cmakedefine HAVE_COSL 1
#cmakedefine HAVE_EXPL 1
#cmakedefine HAVE_FABSL 1
#cmakedefine HAVE_FLOORL 1
#cmakedefine HAVE_ISINFL 1
#cmakedefine HAVE_ISNANL 1
#cmakedefine HAVE_LOG10L 1
#cmakedefine HAVE_LOGL 1
#cmakedefine HAVE_POWL 1
#cmakedefine HAVE_SINHL 1
#cmakedefine HAVE_SINL 1
#cmakedefine HAVE_SQRTL 1
#cmakedefine HAVE_TANHL 1
#cmakedefine HAVE_TANL 1
#cmakedefine HAVE_FINITE 1
#cmakedefine HAVE_ISINF 1
#cmakedefine HAVE_ISNAN 1
#cmakedefine HAVE_ISNORMAL 1
#cmakedefine HAVE_SIGNBIT 1

#cmakedefine HAVE_CFMAKERAW 1
#cmakedefine HAVE_CLOCK_GETTIME 1
#cmakedefine HAVE_CLOCK_NANOSLEEP 1
#cmakedefine HAVE_INET_ATON 1
#cmakedefine HAVE_OPENPTY 1
#cmakedefine HAVE_POLL 1
#cmakedefine HAVE_PTHREAD_CANCEL 1
#cmakedefine HAVE_PTHREAD_COND_INIT 1
#cmakedefine HAVE_PTHREAD_MUTEXATTR_SETPROTOCOL 1
#cmakedefine HAVE_PTHREAD_MUTEXATTR_SETPSHARED 1
#cmakedefine HAVE_PTHREAD_MUTEXATTR_SETTYPE 1
#cmakedefine HAVE_PTHREAD_TESTCANCEL 1
#cmakedefine HAVE_SEM_INIT 1
#cmakedefine HAVE_STRDUP 1
#cmakedefine HAVE_STRERROR 1
#cmakedefine HAVE_STRLCPY 1
#cmakedefine HAVE_VHANGUP 1
#cmakedefine HAVE__GETPTY 1

#cmakedefine HAVE_ARPA_INET_H 1
#cmakedefine HAVE_FCNTL_H 1
#cmakedefine HAVE_INTTYPES_H 1
#cmakedefine HAVE_LINUX_IF_H 1
#cmakedefine HAVE_LINUX_IF_TUN_H 1
#cmakedefine HAVE_NET_IF_H 1
#cmakedefine HAVE_NET_IF_TUN_H 1
#cmakedefine HAVE_PTY_H 1
#cmakedefine HAVE_STDINT_H 1
#cmakedefine HAVE_STDIO_H 1
#cmakedefine HAVE_STDLIB_H 1
#cmakedefine HAVE_STRINGS_H 1
#cmakedefine HAVE_STRING_H 1
#cmakedefine HAVE_SYS_BITYPES_H 1
#cmakedefine HAVE_SYS_BSDTTY_H 1
#cmakedefine HAVE_SYS_FILIO_H 1
#cmakedefine HAVE_SYS_IOCTL_H 1
#cmakedefine HAVE_SYS_MMAN_H 1
#cmakedefine HAVE_SYS_POLL_H 1
#cmakedefine HAVE_SYS_SELECT_H 1
#cmakedefine HAVE_SYS_SOCKET_H 1
#cmakedefine HAVE_SYS_STAT_H 1
#cmakedefine HAVE_SYS_STROPTS_H 1
#cmakedefine HAVE_SYS_TIME_H 1
#cmakedefine HAVE_SYS_TYPES_H 1
#cmakedefine HAVE_SYS_WAIT_H 1
#cmakedefine HAVE_UNISTD_H 1
#cmakedefine HAVE_UTIL_H 1
#cmakedefine HAVE_WCHAR_H 1
#cmakedefine HAVE_IEEE754_H 1
#cmakedefine HAVE_IEEEFP_H 1
#cmakedefine HAVE_FLOATINGPOINT_H 1
#cmakedefine HAVE_NAN_H 1
#cmakedefine HAVE_LOGIN_H 1
#cmakedefine HAVE_MINIX_CONFIG_H 1
#cmakedefine HAVE_STROPTS_H 1
#cmakedefine HAVE_READLINE_H 1
#cmakedefine HAVE_READLINE_HISTORY_H 1
#cmakedefine HAVE_READLINE_READLINE_H 1
#cmakedefine HAVE_HISTORY_H 1

#ifndef _ALL_SOURCE
# define _ALL_SOURCE 1
#endif
#ifndef _DARWIN_C_SOURCE
# define _DARWIN_C_SOURCE 1
#endif
#ifndef __EXTENSIONS__
# define __EXTENSIONS__ 1
#endif
#ifndef _GNU_SOURCE
# define _GNU_SOURCE 1
#endif
#ifndef _HPUX_ALT_XOPEN_SOCKET_API
# define _HPUX_ALT_XOPEN_SOCKET_API 1
#endif
#ifndef _NETBSD_SOURCE
# define _NETBSD_SOURCE 1
#endif
#ifndef _OPENBSD_SOURCE
# define _OPENBSD_SOURCE 1
#endif
#ifndef _POSIX_PTHREAD_SEMANTICS
# define _POSIX_PTHREAD_SEMANTICS 1
#endif
#ifndef __STDC_WANT_IEC_60559_ATTRIBS_EXT__
# define __STDC_WANT_IEC_60559_ATTRIBS_EXT__ 1
#endif
#ifndef __STDC_WANT_IEC_60559_BFP_EXT__
# define __STDC_WANT_IEC_60559_BFP_EXT__ 1
#endif
#ifndef __STDC_WANT_IEC_60559_DFP_EXT__
# define __STDC_WANT_IEC_60559_DFP_EXT__ 1
#endif
#ifndef __STDC_WANT_IEC_60559_FUNCS_EXT__
# define __STDC_WANT_IEC_60559_FUNCS_EXT__ 1
#endif
#ifndef __STDC_WANT_IEC_60559_TYPES_EXT__
# define __STDC_WANT_IEC_60559_TYPES_EXT__ 1
#endif
#ifndef __STDC_WANT_LIB_EXT2__
# define __STDC_WANT_LIB_EXT2__ 1
#endif
#ifndef __STDC_WANT_MATH_SPEC_FUNCS__
# define __STDC_WANT_MATH_SPEC_FUNCS__ 1
#endif
#ifndef _TANDEM_SOURCE
# define _TANDEM_SOURCE 1
#endif
