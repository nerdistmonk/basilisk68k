/*
 * Minimal glib replacement for the vendored libslirp. It provides only the
 * glib API that libslirp 4.9.7 uses, implemented on libc, so libslirp needs
 * no glib at build or run time. Found through -I for libslirp sources only.
 */
#ifndef BASILISK_LIBSLIRP_GLIB_COMPAT_H
#define BASILISK_LIBSLIRP_GLIB_COMPAT_H

#include <errno.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

typedef char gchar;
typedef int gint;
typedef unsigned int guint;
typedef int gboolean;
typedef void *gpointer;
typedef const void *gconstpointer;
typedef size_t gsize;
typedef ssize_t gssize;
typedef int16_t gint16;
typedef uint16_t guint16;
typedef int32_t gint32;
typedef uint32_t guint32;
typedef gchar **GStrv;

#define TRUE 1
#define FALSE 0

#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#define MIN(a, b) (((a) < (b)) ? (a) : (b))

#define G_LITTLE_ENDIAN 1234
#define G_BIG_ENDIAN 4321
#define G_BYTE_ORDER __BYTE_ORDER__
#define GLIB_SIZEOF_VOID_P __SIZEOF_POINTER__
#define G_OS_UNIX 1

/* libslirp only checks for glib >= 2.58 APIs; report them all as present. */
#define GLIB_CHECK_VERSION(major, minor, micro) 1

#if G_BYTE_ORDER == G_BIG_ENDIAN
#define GUINT16_TO_BE(v) ((guint16)(v))
#define GUINT32_TO_BE(v) ((guint32)(v))
#else
#define GUINT16_TO_BE(v) ((guint16)__builtin_bswap16((guint16)(v)))
#define GUINT32_TO_BE(v) ((guint32)__builtin_bswap32((guint32)(v)))
#endif
#define GUINT16_FROM_BE(v) GUINT16_TO_BE(v)
#define GUINT32_FROM_BE(v) GUINT32_TO_BE(v)
#define GINT16_TO_BE(v) ((gint16)GUINT16_TO_BE(v))
#define GINT16_FROM_BE(v) GINT16_TO_BE(v)
#define GINT32_TO_BE(v) ((gint32)GUINT32_TO_BE(v))
#define GINT32_FROM_BE(v) GINT32_TO_BE(v)

#define G_UNLIKELY(expr) __builtin_expect(!!(expr), 0)
#define G_N_ELEMENTS(arr) (sizeof(arr) / sizeof((arr)[0]))
#define G_SIZEOF_MEMBER(type, member) sizeof(((type *)0)->member)
#define G_STATIC_ASSERT(expr) _Static_assert((expr), #expr)
#define G_GNUC_PRINTF(fmt_idx, arg_idx) \
    __attribute__((format(printf, fmt_idx, arg_idx)))

void g_debug(const char *format, ...) G_GNUC_PRINTF(1, 2);
void g_warning(const char *format, ...) G_GNUC_PRINTF(1, 2);
void g_critical(const char *format, ...) G_GNUC_PRINTF(1, 2);
void g_error(const char *format, ...) G_GNUC_PRINTF(1, 2)
    __attribute__((noreturn));
void g_assert_abort(const char *file, int line, const char *expr)
    __attribute__((noreturn));

#define g_assert(expr) \
    do { \
        if (G_UNLIKELY(!(expr))) { \
            g_assert_abort(__FILE__, __LINE__, #expr); \
        } \
    } while (0)
#define g_assert_not_reached() \
    g_assert_abort(__FILE__, __LINE__, "code should not be reached")
#define g_warn_if_fail(expr) \
    do { \
        if (G_UNLIKELY(!(expr))) { \
            g_warning("%s: assertion '%s' failed", __func__, #expr); \
        } \
    } while (0)
#define g_warn_if_reached() \
    g_warning("%s: code should not be reached", __func__)
#define g_return_if_fail(expr) \
    do { \
        if (G_UNLIKELY(!(expr))) { \
            g_critical("%s: assertion '%s' failed", __func__, #expr); \
            return; \
        } \
    } while (0)
#define g_return_val_if_fail(expr, val) \
    do { \
        if (G_UNLIKELY(!(expr))) { \
            g_critical("%s: assertion '%s' failed", __func__, #expr); \
            return (val); \
        } \
    } while (0)

gpointer g_malloc(gsize n_bytes);
gpointer g_malloc0(gsize n_bytes);
gpointer g_realloc(gpointer mem, gsize n_bytes);
gpointer g_malloc_n(gsize n_blocks, gsize n_block_bytes);
gpointer g_malloc0_n(gsize n_blocks, gsize n_block_bytes);
gchar *g_strdup(const gchar *str);
#define g_new(type, n) ((type *)g_malloc_n((n), sizeof(type)))
#define g_new0(type, n) ((type *)g_malloc0_n((n), sizeof(type)))
#define g_free(mem) free(mem)

#define g_strerror strerror
#define g_snprintf snprintf
#define g_vsnprintf vsnprintf
#define g_getenv getenv
gsize g_strlcpy(gchar *dest, const gchar *src, gsize dest_size);
gchar *g_strstr_len(const gchar *haystack, gssize haystack_len,
                    const gchar *needle);
gboolean g_str_has_prefix(const gchar *str, const gchar *prefix);
gint g_ascii_strcasecmp(const gchar *s1, const gchar *s2);
guint g_strv_length(gchar **str);
void g_strfreev(gchar **str);

typedef struct {
    gint code;
    gchar *message;
} GError;

void g_error_free(GError *error);

typedef int GPid;

typedef enum {
    G_SPAWN_SEARCH_PATH = 1 << 2,
} GSpawnFlags;

typedef void (*GSpawnChildSetupFunc)(gpointer user_data);

gboolean g_spawn_async_with_fds(const gchar *working_directory, gchar **argv,
                                gchar **envp, GSpawnFlags flags,
                                GSpawnChildSetupFunc child_setup,
                                gpointer user_data, GPid *child_pid,
                                gint stdin_fd, gint stdout_fd, gint stderr_fd,
                                GError **error);
gboolean g_shell_parse_argv(const gchar *command_line, gint *argcp,
                            gchar ***argvp, GError **error);

typedef struct {
    const gchar *key;
    guint value;
} GDebugKey;

guint g_parse_debug_string(const gchar *string, const GDebugKey *keys,
                           guint nkeys);

typedef struct _GString GString;

GString *g_string_new(const gchar *init);
void g_string_append_printf(GString *string, const gchar *format, ...)
    G_GNUC_PRINTF(2, 3);
gchar *g_string_free(GString *string, gboolean free_segment);

typedef struct _GRand GRand;

GRand *g_rand_new(void);
void g_rand_free(GRand *rnd);
gint32 g_rand_int_range(GRand *rnd, gint32 begin, gint32 end);

#endif
