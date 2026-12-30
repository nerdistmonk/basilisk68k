/*
 * libc-backed implementations of the glib subset used by the vendored
 * libslirp. See compat/glib.h.
 */
#include "glib.h"

#include <ctype.h>
#include <stdint.h>
#include <sys/random.h>
#include <time.h>
#include <unistd.h>

static void log_message(const char *level, const char *format, va_list ap)
{
    fprintf(stderr, "Slirp-%s: ", level);
    vfprintf(stderr, format, ap);
    fputc('\n', stderr);
}

void g_debug(const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    log_message("DEBUG", format, ap);
    va_end(ap);
}

void g_warning(const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    log_message("WARNING", format, ap);
    va_end(ap);
}

void g_critical(const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    log_message("CRITICAL", format, ap);
    va_end(ap);
}

void g_error(const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    log_message("ERROR", format, ap);
    va_end(ap);
    abort();
}

void g_assert_abort(const char *file, int line, const char *expr)
{
    fprintf(stderr, "Slirp-ERROR: %s:%d: assertion '%s' failed\n",
            file, line, expr);
    abort();
}

gpointer g_malloc(gsize n_bytes)
{
    gpointer p;
    if (!n_bytes) {
        return NULL;
    }
    p = malloc(n_bytes);
    if (!p) {
        g_error("failed to allocate %zu bytes", n_bytes);
    }
    return p;
}

gpointer g_malloc0(gsize n_bytes)
{
    gpointer p;
    if (!n_bytes) {
        return NULL;
    }
    p = calloc(1, n_bytes);
    if (!p) {
        g_error("failed to allocate %zu bytes", n_bytes);
    }
    return p;
}

gpointer g_realloc(gpointer mem, gsize n_bytes)
{
    gpointer p;
    if (!n_bytes) {
        free(mem);
        return NULL;
    }
    p = realloc(mem, n_bytes);
    if (!p) {
        g_error("failed to reallocate %zu bytes", n_bytes);
    }
    return p;
}

gpointer g_malloc_n(gsize n_blocks, gsize n_block_bytes)
{
    if (n_block_bytes && n_blocks > SIZE_MAX / n_block_bytes) {
        g_error("overflow allocating %zu*%zu bytes", n_blocks, n_block_bytes);
    }
    return g_malloc(n_blocks * n_block_bytes);
}

gpointer g_malloc0_n(gsize n_blocks, gsize n_block_bytes)
{
    if (n_block_bytes && n_blocks > SIZE_MAX / n_block_bytes) {
        g_error("overflow allocating %zu*%zu bytes", n_blocks, n_block_bytes);
    }
    return g_malloc0(n_blocks * n_block_bytes);
}

gchar *g_strdup(const gchar *str)
{
    gsize n;
    gchar *copy;
    if (!str) {
        return NULL;
    }
    n = strlen(str) + 1;
    copy = g_malloc(n);
    if (!copy) {
        return NULL;
    }
    memcpy(copy, str, n);
    return copy;
}

gsize g_strlcpy(gchar *dest, const gchar *src, gsize dest_size)
{
    gsize src_len = strlen(src);
    if (dest_size) {
        gsize n = src_len < dest_size - 1 ? src_len : dest_size - 1;
        memcpy(dest, src, n);
        dest[n] = '\0';
    }
    return src_len;
}

gchar *g_strstr_len(const gchar *haystack, gssize haystack_len,
                    const gchar *needle)
{
    gsize hlen = haystack_len < 0 ? strlen(haystack) : (gsize)haystack_len;
    gsize nlen = strlen(needle);
    gsize i;

    if (!nlen) {
        return (gchar *)haystack;
    }
    if (nlen > hlen) {
        return NULL;
    }
    for (i = 0; i + nlen <= hlen; i++) {
        if (haystack[i] == needle[0] && !memcmp(haystack + i, needle, nlen)) {
            return (gchar *)haystack + i;
        }
    }
    return NULL;
}

gboolean g_str_has_prefix(const gchar *str, const gchar *prefix)
{
    return strncmp(str, prefix, strlen(prefix)) == 0;
}

static int ascii_lower(int c)
{
    return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
}

gint g_ascii_strcasecmp(const gchar *s1, const gchar *s2)
{
    const unsigned char *a = (const unsigned char *)s1;
    const unsigned char *b = (const unsigned char *)s2;
    int c1, c2;

    for (;;) {
        c1 = ascii_lower(*a);
        c2 = ascii_lower(*b);
        if (c1 != c2 || c1 == 0) {
            break;
        }
        a++;
        b++;
    }
    return c1 - c2;
}

guint g_strv_length(gchar **str)
{
    guint n = 0;
    if (!str) {
        return 0;
    }
    while (str[n]) {
        n++;
    }
    return n;
}

void g_strfreev(gchar **str)
{
    gchar **p;
    if (!str) {
        return;
    }
    for (p = str; *p; p++) {
        free(*p);
    }
    free(str);
}

void g_error_free(GError *error)
{
    if (!error) {
        return;
    }
    free(error->message);
    free(error);
}

static void set_error(GError **error, const char *message)
{
    GError *e;
    if (!error) {
        return;
    }
    e = g_new0(GError, 1);
    e->message = g_strdup(message);
    *error = e;
}

#define GUESTFWD_EXEC_UNSUPPORTED \
    "guestfwd exec is not supported by the glib-free libslirp shim"

gboolean g_spawn_async_with_fds(const gchar *working_directory, gchar **argv,
                                gchar **envp, GSpawnFlags flags,
                                GSpawnChildSetupFunc child_setup,
                                gpointer user_data, GPid *child_pid,
                                gint stdin_fd, gint stdout_fd, gint stderr_fd,
                                GError **error)
{
    set_error(error, GUESTFWD_EXEC_UNSUPPORTED);
    return FALSE;
}

gboolean g_shell_parse_argv(const gchar *command_line, gint *argcp,
                            gchar ***argvp, GError **error)
{
    set_error(error, GUESTFWD_EXEC_UNSUPPORTED);
    return FALSE;
}

static gboolean token_equals(const char *tok, size_t len, const char *name)
{
    size_t i;
    if (strlen(name) != len) {
        return FALSE;
    }
    for (i = 0; i < len; i++) {
        if (ascii_lower((unsigned char)tok[i]) !=
            ascii_lower((unsigned char)name[i])) {
            return FALSE;
        }
    }
    return TRUE;
}

guint g_parse_debug_string(const gchar *string, const GDebugKey *keys,
                           guint nkeys)
{
    static const char delimiters[] = ":;, \t";
    const char *p = string;
    guint named = 0;
    guint mask = 0;
    gboolean all_seen = FALSE;
    guint i;

    if (!string) {
        return 0;
    }
    for (i = 0; i < nkeys; i++) {
        mask |= keys[i].value;
    }
    while (*p) {
        const char *start;
        size_t len;

        while (*p && strchr(delimiters, *p)) {
            p++;
        }
        if (!*p) {
            break;
        }
        start = p;
        while (*p && !strchr(delimiters, *p)) {
            p++;
        }
        len = (size_t)(p - start);

        if (token_equals(start, len, "all")) {
            all_seen = TRUE;
            continue;
        }
        for (i = 0; i < nkeys; i++) {
            if (token_equals(start, len, keys[i].key)) {
                named |= keys[i].value;
            }
        }
    }
    /* Matches glib 2.80: "all" selects every key not named explicitly. */
    return all_seen ? (mask & ~named) : named;
}

struct _GString {
    gchar *str;
    gsize len;
    gsize alloc;
};

static void string_reserve(GString *s, gsize extra)
{
    gsize need = s->len + extra + 1;
    if (need > s->alloc) {
        gsize newalloc = s->alloc ? s->alloc : 64;
        while (newalloc < need) {
            newalloc *= 2;
        }
        s->str = g_realloc(s->str, newalloc);
        s->alloc = newalloc;
    }
}

GString *g_string_new(const gchar *init)
{
    GString *s = g_new0(GString, 1);
    if (!s) {
        return NULL;
    }
    string_reserve(s, init ? strlen(init) : 0);
    if (!s->str) {
        g_free(s);
        return NULL;
    }
    s->str[0] = '\0';
    if (init) {
        gsize n = strlen(init);
        memcpy(s->str, init, n + 1);
        s->len = n;
    }
    return s;
}

void g_string_append_printf(GString *string, const gchar *format, ...)
{
    va_list ap, ap2;
    int n;

    va_start(ap, format);
    va_copy(ap2, ap);
    n = vsnprintf(NULL, 0, format, ap);
    va_end(ap);
    if (n < 0) {
        va_end(ap2);
        return;
    }
    string_reserve(string, (gsize)n);
    vsnprintf(string->str + string->len, (gsize)n + 1, format, ap2);
    string->len += (gsize)n;
    va_end(ap2);
}

gchar *g_string_free(GString *string, gboolean free_segment)
{
    gchar *str = string->str;
    free(string);
    if (free_segment) {
        free(str);
        return NULL;
    }
    return str;
}

struct _GRand {
    uint64_t state;
};

static uint64_t rand_seed(void)
{
    uint64_t seed = 0;
    if (getrandom(&seed, sizeof(seed), 0) != (ssize_t)sizeof(seed)) {
        seed = (uint64_t)time(NULL) ^ ((uint64_t)getpid() << 32);
    }
    return seed;
}

static uint64_t rand_next(GRand *rnd)
{
    uint64_t z = (rnd->state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

GRand *g_rand_new(void)
{
    GRand *rnd = g_new0(GRand, 1);
    rnd->state = rand_seed();
    return rnd;
}

void g_rand_free(GRand *rnd)
{
    free(rnd);
}

gint32 g_rand_int_range(GRand *rnd, gint32 begin, gint32 end)
{
    uint64_t span;
    g_return_val_if_fail(begin < end, begin);
    span = (uint64_t)((int64_t)end - (int64_t)begin);
    return (gint32)((int64_t)begin + (int64_t)(rand_next(rnd) % span));
}
