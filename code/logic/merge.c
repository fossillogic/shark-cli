/*
 * -----------------------------------------------------------------------------
 * Project: Fossil Logic
 *
 * This file is part of the Fossil Logic project, which aims to develop high-
 * performance, cross-platform applications and libraries. The code contained
 * herein is subject to the terms and conditions defined in the project license.
 *
 * Author: Michael Gene Brockus (Dreamer)
 *
 * Copyright (C) 2024 Fossil Logic. All rights reserved.
 * -----------------------------------------------------------------------------
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "fossil/code/merge.h"

/* FI's deprecated terminal adapter is used for command-line progress output. */
void fossil_fi_widget_show_progress(int progress);

#ifndef _WIN32
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
#ifndef O_DIRECTORY
#define O_DIRECTORY 0
#endif
#endif

/*
 * -----------------------------------------------------------------------------
 * Project: Fossil Logic
 *
 * This file is part of the Fossil Logic project, which aims to develop high-
 * performance, cross-platform applications and libraries. The code contained
 * herein is subject to the terms and conditions defined in the project license.
 *
 * Author: Michael Gene Brockus (Dreamer)
 *
 * Copyright (C) 2024 Fossil Logic. All rights reserved.
 * -----------------------------------------------------------------------------
 */
#include "fossil/code/merge.h"

#ifdef _WIN32
#define FOSSIL_MERGE_PATHSEP '\\'
#include <windows.h>
#include <shellapi.h>
#else
#define FOSSIL_MERGE_PATHSEP '/'
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static void fossil_merge_subhelp_output(int is_test)
{
    static const char usage[] =
        "{blue,bold}Usage:{reset} shark merge [options] <source>... <destination>\n"
        "  {cyan}-h, --help{reset}              Show this help\n"
        "  {cyan}-f, --force{reset}             Resolve conflicts automatically\n"
        "  {cyan}-i, --interactive{reset}       Resolve conflicts interactively\n"
        "  {cyan}-b, --backup{reset}            Preserve existing destination data\n"
        "  {cyan}-s, --strategy NAME{reset}     Merge strategy (ours, theirs, union, skip, recursive)\n"
        "  {cyan}-P, --progress{reset}          Report merge progress\n"
        "  {cyan}-x, --exclude PATTERN{reset}   Filter excluded paths\n"
        "\n"
        "{blue,bold}Strategies:{reset}\n"
        "  {white}ours{reset}       Keep destination on conflict (default)\n"
        "  {white}theirs{reset}     Overwrite destination with source on conflict\n"
        "  {white}union{reset}      Keep destination; copy source as <name>.theirs\n"
        "  {white}skip{reset}       Leave conflicting paths untouched\n"
        "  {white}recursive{reset}  Deep directory merge (file conflicts use ours)\n";

    if (!is_test)
        fossil_io_puts(usage);
}

typedef enum {
    FOSSIL_MERGE_OURS = 0,
    FOSSIL_MERGE_THEIRS,
    FOSSIL_MERGE_UNION,
    FOSSIL_MERGE_SKIP,
    FOSSIL_MERGE_RECURSIVE
} fossil_merge_strategy_t;

typedef struct {
    fossil_merge_strategy_t strategy;
    int force;
    int interactive;
    int backup;
    int progress;
    int quiet;
    const char *exclude;
    int failed;
    int merged_count;
    int skipped_count;
    int conflict_count;
} fossil_merge_ctx_t;

#define FOSSIL_MERGE_PRINTF(ctx, ...) \
    do { if (!(ctx)->quiet) fossil_io_printf(__VA_ARGS__); } while (0)

static int fossil_merge_streq_ci(const char *left, const char *right)
{
    return left != NULL && right != NULL &&
           fossil_io_cstring_iequals(left, right);
}

static fossil_merge_strategy_t fossil_merge_parse_strategy(const char *name)
{
    if (fossil_merge_streq_ci(name, "theirs"))
        return FOSSIL_MERGE_THEIRS;
    if (fossil_merge_streq_ci(name, "union"))
        return FOSSIL_MERGE_UNION;
    if (fossil_merge_streq_ci(name, "skip"))
        return FOSSIL_MERGE_SKIP;
    if (fossil_merge_streq_ci(name, "recursive"))
        return FOSSIL_MERGE_RECURSIVE;
    return FOSSIL_MERGE_OURS;
}

static const char *fossil_merge_strategy_name(fossil_merge_strategy_t s)
{
    switch (s) {
    case FOSSIL_MERGE_THEIRS:    return "theirs";
    case FOSSIL_MERGE_UNION:     return "union";
    case FOSSIL_MERGE_SKIP:      return "skip";
    case FOSSIL_MERGE_RECURSIVE: return "recursive";
    case FOSSIL_MERGE_OURS:
    default:                     return "ours";
    }
}

static int fossil_merge_strategy_valid(const char *name)
{
    return fossil_merge_streq_ci(name, "ours") ||
           fossil_merge_streq_ci(name, "theirs") ||
           fossil_merge_streq_ci(name, "union") ||
           fossil_merge_streq_ci(name, "skip") ||
           fossil_merge_streq_ci(name, "recursive");
}

/* -------------------------------------------------------------------------- */
/* Helpers                                                                    */
/* -------------------------------------------------------------------------- */

static void fossil_merge_free(void *ptr)
{
    if (ptr)
        fossil_sys_memory_free(ptr);
}

static int fossil_merge_exists(const char *path)
{
    return fossil_io_filesys_exists(path) > 0;
}

static int fossil_merge_is_dir(const char *path)
{
    return fossil_io_filesys_dir_exists(path) > 0;
}

static int fossil_merge_match(const char *pattern, const char *text)
{
    static const char *options[] = { "icase", NULL };
    fossil_io_regex_t *regex;
    fossil_io_regex_match_t *match = NULL;
    char *error = NULL;
    int result;

    if (!pattern || !*pattern || !text)
        return 0;

    regex = fossil_io_regex_compile(pattern, options, &error);
    fossil_merge_free(error);
    if (!regex)
        return 0;

    result = fossil_io_regex_match(regex, text, &match);
    fossil_io_regex_match_free(match);
    fossil_io_regex_free(regex);
    return result > 0;
}

static char *fossil_merge_join(const char *left, const char *right)
{
    size_t a = fossil_io_cstring_length(left);
    size_t b = fossil_io_cstring_length(right);
    int need_sep = (a > 0 &&
                    left[a - 1] != FOSSIL_MERGE_PATHSEP &&
                    left[a - 1] != '/' &&
                    left[a - 1] != '\\');
    size_t n = a + (size_t)need_sep + b + 1;
    char *out = (char *)fossil_sys_memory_alloc(n);

    if (!out)
        return NULL;

    if (need_sep)
        snprintf(out, n, "%s%c%s", left, FOSSIL_MERGE_PATHSEP, right);
    else
        snprintf(out, n, "%s%s", left, right);
    return out;
}

static const char *fossil_merge_basename_ptr(const char *path)
{
    const char *slash = strrchr(path, '/');
    const char *bslash = strrchr(path, '\\');
    const char *base = path;

    if (slash && (!bslash || slash > bslash))
        base = slash + 1;
    else if (bslash)
        base = bslash + 1;
    return base;
}

#ifndef _WIN32
/* Resolve each parent from a pinned directory descriptor; never follow links. */
static int fossil_merge_open_parent(const char *path, char **storage,
                                    char **leaf)
{
    size_t len;
    char *copy;
    char *part;
    int dirfd;

    if (!path || !*path)
        return -1;
    len = fossil_io_cstring_length(path);
    copy = (char *)fossil_sys_memory_alloc(len + 1);
    if (!copy)
        return -1;
    memcpy(copy, path, len + 1);
    dirfd = copy[0] == '/' ? open("/", O_RDONLY | O_DIRECTORY) :
                            open(".", O_RDONLY | O_DIRECTORY);
    if (dirfd < 0) {
        fossil_merge_free(copy);
        return -1;
    }

    part = copy;
    if (*part == '/')
        ++part;
    for (;;) {
        char *end = part;
        int nextfd;
        while (*end && *end != '/')
            ++end;
        if (*end == '/') {
            *end = '\0';
            if (*part && strcmp(part, ".") != 0) {
                if (strcmp(part, "..") == 0)
                    nextfd = openat(dirfd, "..", O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
                else
                    nextfd = openat(dirfd, part,
                                    O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
                if (nextfd < 0) {
                    close(dirfd);
                    fossil_merge_free(copy);
                    return -1;
                }
                close(dirfd);
                dirfd = nextfd;
            }
            part = end + 1;
            while (*part == '/')
                ++part;
            continue;
        }
        if (!*part || strcmp(part, ".") == 0 || strcmp(part, "..") == 0) {
            close(dirfd);
            fossil_merge_free(copy);
            return -1;
        }
        *storage = copy;
        *leaf = part;
        return dirfd;
    }
}

static int fossil_merge_copy_nofollow(const char *src, const char *dst)
{
    char *src_storage = NULL;
    char *src_leaf = NULL;
    char *dst_storage = NULL;
    char *dst_leaf = NULL;
    struct stat src_stat;
    struct stat dst_stat;
    unsigned char buffer[16384];
    int src_parent = -1;
    int dst_parent = -1;
    int src_fd = -1;
    int dst_fd = -1;
    int rc = -1;

    src_parent = fossil_merge_open_parent(src, &src_storage, &src_leaf);
    dst_parent = fossil_merge_open_parent(dst, &dst_storage, &dst_leaf);
    if (src_parent >= 0 && dst_parent >= 0) {
        src_fd = openat(src_parent, src_leaf, O_RDONLY | O_NOFOLLOW);
        if (src_fd >= 0 && fstat(src_fd, &src_stat) == 0 &&
            S_ISREG(src_stat.st_mode)) {
            dst_fd = openat(dst_parent, dst_leaf,
                            O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW,
                            src_stat.st_mode & 0777);
            if (dst_fd >= 0 && fstat(dst_fd, &dst_stat) == 0 &&
                S_ISREG(dst_stat.st_mode) &&
                (src_stat.st_dev != dst_stat.st_dev ||
                 src_stat.st_ino != dst_stat.st_ino)) {
                int copying = 1;

                while (copying) {
                    ssize_t got = read(src_fd, buffer, sizeof(buffer));
                    if (got < 0) {
                        if (errno != EINTR)
                            copying = 0;
                    } else if (got == 0) {
                        rc = 0;
                        copying = 0;
                    } else {
                        size_t offset = 0;
                        while (copying && offset < (size_t)got) {
                            ssize_t put = write(dst_fd, buffer + offset,
                                                (size_t)got - offset);
                            if (put < 0) {
                                if (errno != EINTR)
                                    copying = 0;
                            } else if (put == 0) {
                                copying = 0;
                            } else {
                                offset += (size_t)put;
                            }
                        }
                    }
                }
            }
        }
    }

    if (src_fd >= 0)
        close(src_fd);
    if (dst_fd >= 0)
        close(dst_fd);
    if (src_parent >= 0)
        close(src_parent);
    if (dst_parent >= 0)
        close(dst_parent);
    fossil_merge_free(src_storage);
    fossil_merge_free(dst_storage);
    return rc;
}
#endif

static int fossil_merge_backup_path(const char *path)
{
    size_t n = fossil_io_cstring_length(path) + 5;
    char *bak = (char *)fossil_sys_memory_alloc(n);
    int rc;

    if (!bak)
        return -1;

    snprintf(bak, n, "%s.bak", path);
#ifdef _WIN32
    if (fossil_merge_exists(bak))
        (void)fossil_io_filesys_remove(bak, true);
    rc = fossil_io_filesys_copy(path, bak, true);
#else
    rc = fossil_merge_copy_nofollow(path, bak);
#endif
    fossil_merge_free(bak);
    return rc;
}

static int fossil_merge_same_file(const char *a, const char *b)
{
    unsigned char ha[32];
    unsigned char hb[32];

    if (fossil_io_filesys_file_hash(a, ha, sizeof(ha), "sha256") != 0 ||
        fossil_io_filesys_file_hash(b, hb, sizeof(hb), "sha256") != 0)
        return 0;
    return memcmp(ha, hb, sizeof(ha)) == 0;
}

static int fossil_merge_confirm(const char *src, const char *dst,
                                int force, int interactive)
{
    char answer[16];

    if (force)
        return 1;
    if (!interactive)
        return 0; /* default: do not overwrite without force/interactive */

    fossil_io_printf("merge: conflict %s <- %s — overwrite? [y/N] ", dst, src);
    if (!fgets(answer, sizeof(answer), stdin))
        return 0;
    return answer[0] == 'y' || answer[0] == 'Y';
}

static int fossil_merge_copy_into(const char *src, const char *dst,
                                  fossil_merge_ctx_t *ctx)
{
    if (ctx->progress)
        FOSSIL_MERGE_PRINTF(ctx, "{cyan}merge: copy %s -> %s{reset}\n", src, dst);
#ifdef _WIN32
    return fossil_io_filesys_copy(src, dst, true);
#else
    return fossil_merge_copy_nofollow(src, dst);
#endif
}

/* -------------------------------------------------------------------------- */
/* Operand collection (mirrors copy/move pattern)                             */
/* -------------------------------------------------------------------------- */

static int fossil_merge_is_flag(const char *arg)
{
    return arg && arg[0] == '-' && arg[1] != '\0';
}

static void fossil_merge_free_operands(char **items, int count)
{
#ifdef _WIN32
    int i;
    if (!items)
        return;
    for (i = 0; i < count; ++i)
        fossil_merge_free(items[i]);
    fossil_merge_free(items);
#else
    (void)items;
    (void)count;
#endif
}

static int fossil_merge_collect_operands(char ***out_items, int *out_count)
{
#ifdef _WIN32
    int argc = 0;
    int i;
    wchar_t **wargv = CommandLineToArgvW(GetCommandLineW(), &argc);
    char **items;

    if (!wargv || argc < 1)
        return -1;

    items = (char **)fossil_sys_memory_calloc((size_t)argc, sizeof(char *));
    if (!items) {
        LocalFree(wargv);
        return -1;
    }

    for (i = 0; i < argc; ++i) {
        int len = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, NULL, 0, NULL, NULL);
        items[i] = (char *)fossil_sys_memory_calloc((size_t)len + 1, 1);
        if (!items[i]) {
            fossil_merge_free_operands(items, i);
            LocalFree(wargv);
            return -1;
        }
        WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, items[i], len, NULL, NULL);
    }
    LocalFree(wargv);
    *out_items = items;
    *out_count = argc;
    return 0;
#else
    static char buffer[32768];
    static char *argv_items[256];
    fossil_io_filesys_file_t cmdline;
    size_t size;
    size_t i;
    int count = 0;

    if (fossil_io_filesys_file_open(&cmdline, "/proc/self/cmdline", "rb") != 0)
        return -1;

    size = fossil_io_filesys_file_read(&cmdline, buffer, 1, sizeof(buffer) - 1);
    fossil_io_filesys_file_close(&cmdline);
    if (size == 0)
        return -1;

    buffer[size] = '\0';
    for (i = 0; i < size && count < 255;) {
        argv_items[count++] = buffer + i;
        while (i < size && buffer[i] != '\0')
            ++i;
        if (i < size)
            buffer[i++] = '\0';
    }

    *out_items = argv_items;
    *out_count = count;
    return 0;
#endif
}

/* -------------------------------------------------------------------------- */
/* Conflict resolution for files                                              */
/* -------------------------------------------------------------------------- */

static int fossil_merge_resolve_file(const char *src, const char *dst,
                                    fossil_merge_ctx_t *ctx)
{
    fossil_merge_strategy_t strategy = ctx->strategy;

    /* recursive conflicts behave like ours at the file level */
    if (strategy == FOSSIL_MERGE_RECURSIVE)
        strategy = FOSSIL_MERGE_OURS;

    if (fossil_merge_same_file(src, dst)) {
        ctx->skipped_count++;
        if (ctx->progress)
            FOSSIL_MERGE_PRINTF(ctx, "{dim}merge: identical, skip %s{reset}\n", dst);
        return 0;
    }

    ctx->conflict_count++;

    switch (strategy) {
    case FOSSIL_MERGE_SKIP:
        ctx->skipped_count++;
        if (ctx->progress)
            FOSSIL_MERGE_PRINTF(ctx, "{dim}merge: skip conflict %s{reset}\n", dst);
        return 0;

    case FOSSIL_MERGE_OURS:
        if (ctx->backup)
            (void)fossil_merge_backup_path(dst);
        ctx->skipped_count++;
        if (ctx->progress)
            FOSSIL_MERGE_PRINTF(ctx, "{dim}merge: keep ours %s{reset}\n", dst);
        return 0;

    case FOSSIL_MERGE_THEIRS:
        if (!fossil_merge_confirm(src, dst, ctx->force, ctx->interactive)) {
            ctx->skipped_count++;
            return 0;
        }
        if (ctx->backup && fossil_merge_backup_path(dst) != 0) {
            FOSSIL_MERGE_PRINTF(ctx, "{red}merge: backup failed for %s{reset}\n", dst);
            ctx->failed = 1;
            return -1;
        }
        if (fossil_merge_copy_into(src, dst, ctx) != 0) {
            FOSSIL_MERGE_PRINTF(ctx, "{red}merge: failed to overwrite %s{reset}\n", dst);
            ctx->failed = 1;
            return -1;
        }
        ctx->merged_count++;
        return 0;

    case FOSSIL_MERGE_UNION: {
        size_t n = fossil_io_cstring_length(dst) + 8;
        char *alt = (char *)fossil_sys_memory_alloc(n);
        if (!alt) {
            ctx->failed = 1;
            return -1;
        }
        snprintf(alt, n, "%s.theirs", dst);
        if (fossil_merge_exists(alt)) {
            fossil_merge_free(alt);
            ctx->skipped_count++;
            return 0;
        }
        if (fossil_merge_copy_into(src, alt, ctx) != 0) {
            FOSSIL_MERGE_PRINTF(ctx, "{red}merge: union copy failed for %s{reset}\n", alt);
            fossil_merge_free(alt);
            ctx->failed = 1;
            return -1;
        }
        fossil_merge_free(alt);
        ctx->merged_count++;
        return 0;
    }

    default:
        ctx->skipped_count++;
        return 0;
    }
}

/* -------------------------------------------------------------------------- */
/* Path / directory merge                                                     */
/* -------------------------------------------------------------------------- */

static int fossil_merge_path(const char *src, const char *dst,
                             fossil_merge_ctx_t *ctx);

static int fossil_merge_dirs(const char *src, const char *dst,
                            fossil_merge_ctx_t *ctx)
{
    fossil_io_filesys_obj_t entries[256];
    size_t count = 0;
    size_t i;

    if (!fossil_merge_exists(dst)) {
        if (fossil_io_filesys_dir_create(dst, true) != 0) {
            FOSSIL_MERGE_PRINTF(ctx, "{red}merge: cannot create destination directory %s{reset}\n",
                                dst);
            ctx->failed = 1;
            return -1;
        }
    } else if (!fossil_merge_is_dir(dst)) {
        FOSSIL_MERGE_PRINTF(ctx, "{red}merge: destination exists and is not a directory: %s{reset}\n",
                    dst);
        ctx->failed = 1;
        return -1;
    }

    if (fossil_io_filesys_dir_list(src, entries,
                                   sizeof(entries) / sizeof(entries[0]),
                                   &count) != 0) {
        FOSSIL_MERGE_PRINTF(ctx, "{red}merge: cannot list source directory %s{reset}\n", src);
        ctx->failed = 1;
        return -1;
    }

    for (i = 0; i < count; ++i) {
        const char *entry_path = entries[i].path;
        const char *name;
        char *child_src = NULL;
        char *child_dst = NULL;
        int rc;

        if (!entry_path || !entry_path[0])
            continue;

        name = fossil_merge_basename_ptr(entry_path);
        if (name[0] == '.' &&
            (name[1] == '\0' || (name[1] == '.' && name[2] == '\0')))
            continue;

        if (ctx->exclude && fossil_merge_match(ctx->exclude, name)) {
            if (ctx->progress)
                FOSSIL_MERGE_PRINTF(ctx, "{dim}merge: exclude %s{reset}\n", name);
            ctx->skipped_count++;
            continue;
        }

        /* dir_list may return full paths or basenames depending on backend. */
        if (strchr(entry_path, '/') || strchr(entry_path, '\\'))
            child_src = fossil_sys_memory_strdup(entry_path);
        else
            child_src = fossil_merge_join(src, name);

        child_dst = fossil_merge_join(dst, name);
        if (!child_src || !child_dst) {
            fossil_merge_free(child_src);
            fossil_merge_free(child_dst);
            ctx->failed = 1;
            return -1;
        }

        rc = fossil_merge_path(child_src, child_dst, ctx);
        fossil_merge_free(child_src);
        fossil_merge_free(child_dst);
        if (rc != 0)
            return -1;
    }

    return 0;
}

static int fossil_merge_path(const char *src, const char *dst,
                             fossil_merge_ctx_t *ctx)
{
    int src_is_dir;
    int dst_exists;
    int dst_is_dir;

    if (!src || !dst || !src[0] || !dst[0]) {
        ctx->failed = 1;
        return -1;
    }

    if (!fossil_merge_exists(src)) {
        FOSSIL_MERGE_PRINTF(ctx, "{red}merge: source not found: %s{reset}\n", src);
        ctx->failed = 1;
        return -1;
    }

    src_is_dir = fossil_merge_is_dir(src);
    dst_exists = fossil_merge_exists(dst);
    dst_is_dir = dst_exists && fossil_merge_is_dir(dst);

    /* Directory sources always walk children when strategy is recursive,
       or when destination is/should become a directory. */
    if (src_is_dir) {
        if (ctx->strategy == FOSSIL_MERGE_RECURSIVE ||
            !dst_exists || dst_is_dir) {
            return fossil_merge_dirs(src, dst, ctx);
        }

        /* Source is a directory, destination is a file → conflict. */
        ctx->conflict_count++;
        if (ctx->strategy == FOSSIL_MERGE_THEIRS) {
            if (!fossil_merge_confirm(src, dst, ctx->force, ctx->interactive)) {
                ctx->skipped_count++;
                return 0;
            }
            if (ctx->backup)
                (void)fossil_merge_backup_path(dst);
            if (fossil_io_filesys_remove(dst, false) != 0 ||
                fossil_merge_dirs(src, dst, ctx) != 0) {
                ctx->failed = 1;
                return -1;
            }
            ctx->merged_count++;
            return 0;
        }
        ctx->skipped_count++;
        if (ctx->progress)
                FOSSIL_MERGE_PRINTF(ctx, "{dim}merge: skip dir/file conflict at %s{reset}\n", dst);
        return 0;
    }

    /* Source is a file. */
    if (!dst_exists) {
        /* Ensure parent directory exists when destination has a path. */
        char parent[FOSSIL_FILESYS_MAX_PATH];
        size_t len = fossil_io_cstring_length(dst);
        char *slash;

        if (len >= sizeof(parent)) {
            ctx->failed = 1;
            return -1;
        }
        memcpy(parent, dst, len + 1);
        slash = strrchr(parent, '/');
        {
            char *bslash = strrchr(parent, '\\');
            if (bslash && (!slash || bslash > slash))
                slash = bslash;
        }
        if (slash && slash != parent) {
            *slash = '\0';
            if (!fossil_merge_exists(parent)) {
                if (fossil_io_filesys_dir_create(parent, true) != 0) {
                    FOSSIL_MERGE_PRINTF(ctx, "{red}merge: cannot create parent %s{reset}\n",
                                        parent);
                    ctx->failed = 1;
                    return -1;
                }
            }
        }

        if (fossil_merge_copy_into(src, dst, ctx) != 0) {
            FOSSIL_MERGE_PRINTF(ctx, "{red}merge: failed to copy %s -> %s{reset}\n", src, dst);
            ctx->failed = 1;
            return -1;
        }
        ctx->merged_count++;
        return 0;
    }

    if (dst_is_dir) {
        /* File into existing directory → place under destination by basename. */
        char *nested = fossil_merge_join(dst, fossil_merge_basename_ptr(src));
        int rc;

        if (!nested) {
            ctx->failed = 1;
            return -1;
        }
        rc = fossil_merge_path(src, nested, ctx);
        fossil_merge_free(nested);
        return rc;
    }

    /* Both are files → conflict resolution. */
    return fossil_merge_resolve_file(src, dst, ctx);
}

/* -------------------------------------------------------------------------- */
/* Public entry                                                               */
/* -------------------------------------------------------------------------- */

static int fossil_merge_internal_impl(int is_test, int force, int interactive,
                                      int backup, const char *strategy,
                                      int progress, const char *exclude)
{
    fossil_merge_ctx_t ctx;
    char **argv_items = NULL;
    int argc_items = 0;
    const char *operands[64];
    int operand_count = 0;
    int saw_merge = 0;
    int status = 0;
    int i;
    const char *destination;

    if (strategy == NULL || *strategy == '\0')
        strategy = "ours";

    if (!fossil_merge_strategy_valid(strategy)) {
        if (!is_test)
            fossil_io_printf(
                "{red}merge: unknown merge strategy '%s' "
                "(expected ours, theirs, union, skip, or recursive){reset}\n",
                strategy);
        return 1;
    }

    memset(&ctx, 0, sizeof(ctx));
    ctx.strategy = fossil_merge_parse_strategy(strategy);
    ctx.force = force;
    ctx.interactive = interactive;
    ctx.backup = backup;
    ctx.progress = progress;
    ctx.quiet = is_test;
    ctx.exclude = exclude;
    /* Test/background runs must never wait for terminal input. */
    ctx.interactive = interactive && !is_test;

    if (fossil_merge_collect_operands(&argv_items, &argc_items) != 0 ||
        argc_items < 2) {
        if (!is_test) {
            fossil_io_printf("{red}merge: unable to read command operands{reset}\n");
            fossil_merge_subhelp_output(is_test);
        }
        fossil_merge_free_operands(argv_items, argc_items);
        return is_test ? 0 : 1;
    }

    /* Collect non-flag operands after the "merge" token.
       Values belonging to -s / -x are skipped by consuming the next token. */
    for (i = 0; i < argc_items; ++i) {
        const char *arg = argv_items[i];

        if (!saw_merge) {
            if (fossil_merge_streq_ci(arg, "merge"))
                saw_merge = 1;
            continue;
        }

        if (fossil_merge_streq_ci(arg, "-s") ||
            fossil_merge_streq_ci(arg, "--strategy") ||
            fossil_merge_streq_ci(arg, "-x") ||
            fossil_merge_streq_ci(arg, "--exclude")) {
            ++i; /* skip option value */
            continue;
        }

        if (fossil_merge_is_flag(arg))
            continue;

        if (operand_count < (int)(sizeof(operands) / sizeof(operands[0])))
            operands[operand_count++] = arg;
    }

    if (operand_count < 2) {
        if (!is_test) {
            fossil_io_printf(
                "{red}merge: need at least one source and a destination{reset}\n");
            fossil_merge_subhelp_output(is_test);
        }
        fossil_merge_free_operands(argv_items, argc_items);
        return is_test ? 0 : 1;
    }

    destination = operands[operand_count - 1];

    if (progress && !ctx.quiet)
        fossil_fi_widget_show_progress(0);

    FOSSIL_MERGE_PRINTF(&ctx,
        "merge: strategy={white}%s{reset}, policy={white}%s{reset}\n",
        fossil_merge_strategy_name(ctx.strategy),
        force ? "force" : (ctx.interactive ? "interactive" : "default"));
    if (backup)
        FOSSIL_MERGE_PRINTF(&ctx, "{cyan}merge: backup mode enabled{reset}\n");
    if (exclude && *exclude)
        FOSSIL_MERGE_PRINTF(&ctx, "merge: exclude filter: {white}%s{reset}\n", exclude);

    for (i = 0; i < operand_count - 1; ++i) {
        if (ctx.progress)
            FOSSIL_MERGE_PRINTF(&ctx, "{blue,bold}merge source:{reset} %s\n", operands[i]);
        if (fossil_merge_path(operands[i], destination, &ctx) != 0)
            status = 1;
        if (progress && !ctx.quiet)
            fossil_fi_widget_show_progress(
                ((i + 1) * 100) / (operand_count - 1));
    }

    if (progress && !ctx.quiet)
        fossil_io_puts("");

    FOSSIL_MERGE_PRINTF(&ctx,
        "merge: done — merged={white}%d{reset}, "
        "skipped={white}%d{reset}, conflicts={white}%d{reset}\n",
        ctx.merged_count, ctx.skipped_count, ctx.conflict_count);

    if (ctx.failed)
        status = 1;

    fossil_merge_free_operands(argv_items, argc_items);
    return status;
}

int fossil_command_merge(int is_test, int help, int force, int interactive,
                         int backup, const char *strategy, int progress,
                         const char *exclude)
{
    if (help) {
        fossil_merge_subhelp_output(is_test);
        return 0;
    }

    return fossil_merge_internal_impl(is_test, force, interactive, backup,
                                      strategy, progress, exclude);
}
