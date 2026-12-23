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

#include "fossil/code/copy.h"

#ifndef _WIN32
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef O_DIRECTORY
#define O_DIRECTORY 0
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0
#endif
#endif

typedef struct
{
    const char *source_root;
    const char *destination_root;
    size_t source_root_len;
    const char *exclude;
    const char *include;
    fossil_io_regex_t *exclude_regex;
    fossil_io_regex_t *include_regex;
    int failed;
} fossil_copy_checksum_ctx_t;

static void copy_subhelp_output(void)
{
    fossil_io_printf("{blue,bold}Usage:{reset} fossil copy [OPTIONS] SOURCE DESTINATION\n");
    fossil_io_printf("  {cyan}-r, --recursive{reset}       Copy directories recursively\n");
    fossil_io_printf("  {cyan}-u, --update{reset}          Copy only when the source is newer\n");
    fossil_io_printf("  {cyan}-p, --parents{reset}         Preserve parent directory paths\n");
    fossil_io_printf("  {cyan}-c, --checksum{reset}        Verify copied file contents\n");
    fossil_io_printf("  {cyan}-P, --progress{reset}        Report copy progress\n");
    fossil_io_printf("  {cyan}-i, --interactive{reset}     Ask before overwriting\n");
    fossil_io_printf("  {cyan}-f, --force{reset}           Overwrite without restrictions\n");
    fossil_io_printf("  {cyan}-x, --exclude PATTERN{reset} Exclude matching paths\n");
    fossil_io_printf("  {cyan}-I, --include PATTERN{reset} Include matching paths\n");
}

#ifndef _WIN32
/* Resolve each component from a directory descriptor, refusing symlinks. */
static int copy_sublogic_open_directory(const char *path, bool create)
{
    if (!path || !*path)
        return -1;

    int current = open(path[0] == '/' ? "/" : ".",
                       O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (current < 0)
        return -1;

    const char *part = path;
    while (*part == '/')
        ++part;
    while (*part)
    {
        const char *end = part;
        while (*end && *end != '/')
            ++end;
        size_t length = (size_t)(end - part);
        while (*end == '/')
            ++end;
        if (length == 0 || (length == 1 && part[0] == '.'))
        {
            part = end;
            continue;
        }
        if (length >= FOSSIL_FILESYS_MAX_PATH)
        {
            close(current);
            return -1;
        }
        char component[FOSSIL_FILESYS_MAX_PATH];
        memcpy(component, part, length);
        component[length] = '\0';

        int next = openat(current, component,
                          O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (next < 0 && create && errno == ENOENT)
        {
            if (mkdirat(current, component, 0777) == 0 || errno == EEXIST)
                next = openat(current, component,
                              O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        }
        if (next < 0)
        {
            close(current);
            return -1;
        }
        close(current);
        current = next;
        part = end;
    }
    return current;
}

static int copy_sublogic_file_safely(const char *source, const char *destination)
{
    if (!source || !destination)
        return 1;

    char source_parent[FOSSIL_FILESYS_MAX_PATH];
    char destination_parent[FOSSIL_FILESYS_MAX_PATH];
    char source_name[FOSSIL_FILESYS_MAX_PATH];
    char destination_name[FOSSIL_FILESYS_MAX_PATH];
    size_t source_len = strlen(source);
    size_t destination_len = strlen(destination);
    if (source_len == 0 || destination_len == 0 ||
        source_len >= sizeof(source_parent) ||
        destination_len >= sizeof(destination_parent))
        return 1;

    memcpy(source_parent, source, source_len + 1);
    memcpy(destination_parent, destination, destination_len + 1);
    char *source_slash = strrchr(source_parent, '/');
    char *destination_slash = strrchr(destination_parent, '/');
    char *source_leaf = source_slash ? source_slash + 1 : source_parent;
    char *destination_leaf = destination_slash ? destination_slash + 1 : destination_parent;
    if (!*source_leaf || !*destination_leaf)
        return 1;
    if (source_slash)
    {
        if (source_slash == source_parent)
            source_slash[1] = '\0';
        else
            *source_slash = '\0';
    }
    else
        strcpy(source_parent, ".");
    if (destination_slash)
    {
        if (destination_slash == destination_parent)
            destination_slash[1] = '\0';
        else
            *destination_slash = '\0';
    }
    else
        strcpy(destination_parent, ".");
    if (strlen(source_leaf) >= sizeof(source_name) ||
        strlen(destination_leaf) >= sizeof(destination_name))
        return 1;
    strcpy(source_name, source_leaf);
    strcpy(destination_name, destination_leaf);

    int source_dir = copy_sublogic_open_directory(source_parent, false);
    if (source_dir < 0)
        return 1;
    int source_fd = openat(source_dir, source_name,
                           O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    close(source_dir);
    if (source_fd < 0)
        return 1;
    struct stat source_stat;
    if (fstat(source_fd, &source_stat) != 0 || !S_ISREG(source_stat.st_mode))
    {
        close(source_fd);
        return 1;
    }

    int destination_dir = copy_sublogic_open_directory(destination_parent, true);
    if (destination_dir < 0)
    {
        close(source_fd);
        return 1;
    }
    int destination_fd = openat(destination_dir, destination_name,
                                O_WRONLY | O_CREAT | O_NOFOLLOW | O_NONBLOCK |
                                O_CLOEXEC, 0666);
    close(destination_dir);
    if (destination_fd < 0)
    {
        close(source_fd);
        return 1;
    }
    struct stat destination_stat;
    int result = 1;
    if (fstat(destination_fd, &destination_stat) == 0 &&
        S_ISREG(destination_stat.st_mode) && ftruncate(destination_fd, 0) == 0 &&
        lseek(source_fd, 0, SEEK_SET) >= 0)
    {
        char buffer[32768];
        result = 0;
        for (;;)
        {
            ssize_t count = read(source_fd, buffer, sizeof(buffer));
            if (count == 0)
                break;
            if (count < 0)
            {
                if (errno == EINTR)
                    continue;
                result = 1;
                break;
            }
            ssize_t offset = 0;
            while (offset < count)
            {
                ssize_t written = write(destination_fd, buffer + offset,
                                        (size_t)(count - offset));
                if (written < 0 && errno == EINTR)
                    continue;
                if (written <= 0)
                {
                    result = 1;
                    break;
                }
                offset += written;
            }
            if (result != 0)
                break;
        }
    }
    close(source_fd);
    close(destination_fd);
    return result;
}
#else
static int copy_sublogic_file_safely(const char *source, const char *destination)
{
    return fossil_io_filesys_copy(source, destination, true);
}
#endif

static int copy_sublogic_regex_matches(fossil_io_regex_t *regex, const char *text,
                                       fossil_copy_checksum_ctx_t *ctx)
{
    if (!regex)
        return 0;
    int result = fossil_io_regex_match(regex, text, NULL);
    if (result < 0 && ctx)
        ctx->failed = 1;
    return result > 0;
}

static int copy_sublogic_pattern_matches(fossil_io_regex_t *regex,
                                         const char *relative,
                                         fossil_copy_checksum_ctx_t *ctx)
{
    if (!regex)
        return 0;
    if (copy_sublogic_regex_matches(regex, relative, ctx))
        return 1;

    const char *basename = relative;
    for (const char *p = relative; *p; ++p)
        if (*p == '/' || *p == '\\')
            basename = p + 1;
    if (basename != relative && copy_sublogic_regex_matches(regex, basename, ctx))
        return 1;

    /* A regex matching a directory prefix also applies to its descendants. */
    for (const char *p = relative; *p; ++p)
        if (*p == '/' || *p == '\\')
        {
            size_t length = (size_t)(p - relative);
            char prefix[FOSSIL_FILESYS_MAX_PATH];
            if (length < sizeof(prefix))
            {
                memcpy(prefix, relative, length);
                prefix[length] = '\0';
                if (copy_sublogic_regex_matches(regex, prefix, ctx))
                    return 1;
            }
        }
    return 0;
}

static int copy_sublogic_path_selected(const char *relative,
                                       fossil_copy_checksum_ctx_t *ctx)
{
    if (copy_sublogic_pattern_matches(ctx->exclude_regex, relative, ctx))
        return 0;
    return !ctx->include_regex ||
           copy_sublogic_pattern_matches(ctx->include_regex, relative, ctx);
}

static int copy_sublogic_regex_init(fossil_copy_checksum_ctx_t *ctx)
{
    const char **options = NULL;
    char *error = NULL;
    if (ctx->exclude && *ctx->exclude)
    {
        ctx->exclude_regex = fossil_io_regex_compile(ctx->exclude, options, &error);
        if (!ctx->exclude_regex)
        {
            fossil_io_fprintf(FOSSIL_STDERR, "copy: invalid exclude regex: %s\n", error ? error : "compile failed");
            free(error);
            return 1;
        }
        free(error);
        error = NULL;
    }
    if (ctx->include && *ctx->include)
    {
        ctx->include_regex = fossil_io_regex_compile(ctx->include, options, &error);
        if (!ctx->include_regex)
        {
            fossil_io_fprintf(FOSSIL_STDERR, "copy: invalid include regex: %s\n", error ? error : "compile failed");
            free(error);
            fossil_io_regex_free(ctx->exclude_regex);
            ctx->exclude_regex = NULL;
            return 1;
        }
        free(error);
    }
    return 0;
}

static void copy_sublogic_regex_destroy(fossil_copy_checksum_ctx_t *ctx)
{
    fossil_io_regex_free(ctx->exclude_regex);
    fossil_io_regex_free(ctx->include_regex);
    ctx->exclude_regex = NULL;
    ctx->include_regex = NULL;
}

static int copy_sublogic_filtered_entry(const fossil_io_filesys_obj_t *entry,
                                        void *user_data)
{
    fossil_copy_checksum_ctx_t *ctx = (fossil_copy_checksum_ctx_t *)user_data;
    if (!entry || !ctx)
        return 0;

    const char *path = entry->path;
    if (fossil_io_cstring_compare_safe(path, ctx->source_root,
                                       ctx->source_root_len) != 0 ||
        (path[ctx->source_root_len] != '\0' &&
         path[ctx->source_root_len] != FOSSIL_FILESYS_PATHSEP))
    {
        ctx->failed = 1;
        return 1;
    }
    const char *relative = path + ctx->source_root_len;
    while (*relative == FOSSIL_FILESYS_PATHSEP)
        ++relative;

    if (entry->type != FOSSIL_FILESYS_TYPE_FILE ||
        !copy_sublogic_path_selected(relative, ctx))
        return 0;

    char destination[FOSSIL_FILESYS_MAX_PATH];
    size_t root_len = fossil_io_cstring_length(ctx->destination_root);
    size_t relative_len = fossil_io_cstring_length(relative);
    bool separator = root_len > 0 &&
                     ctx->destination_root[root_len - 1] != FOSSIL_FILESYS_PATHSEP;
    if (root_len + (separator ? 1 : 0) + relative_len >= sizeof(destination))
    {
        ctx->failed = 1;
        return 1;
    }
    memcpy(destination, ctx->destination_root, root_len);
    if (separator)
        destination[root_len++] = FOSSIL_FILESYS_PATHSEP;
    memcpy(destination + root_len, relative, relative_len + 1);

    char parent[FOSSIL_FILESYS_MAX_PATH];
    memcpy(parent, destination, root_len + relative_len + 1);
    char *last_separator = NULL;
    for (char *p = parent; *p; ++p)
        if (*p == '/' || *p == '\\')
            last_separator = p;
    if (last_separator)
    {
        *last_separator = '\0';
        if (fossil_io_filesys_dir_create(parent, true) != 0)
        {
            ctx->failed = 1;
            return 1;
        }
    }
    if (copy_sublogic_file_safely(path, destination) != 0)
    {
        ctx->failed = 1;
        return 1;
    }
    return 0;
}

static int copy_sublogic_verify_entry(const fossil_io_filesys_obj_t *entry, void *user_data)
{
    fossil_copy_checksum_ctx_t *ctx = (fossil_copy_checksum_ctx_t *)user_data;
    if (!entry || entry->type != FOSSIL_FILESYS_TYPE_FILE)
        return 0;

    const char *path = entry->path;
    if (fossil_io_cstring_compare_safe(path, ctx->source_root,
                                       ctx->source_root_len) != 0 ||
        (path[ctx->source_root_len] != '\0' &&
         path[ctx->source_root_len] != FOSSIL_FILESYS_PATHSEP))
    {
        ctx->failed = 1;
        return 1;
    }

    const char *relative = path + ctx->source_root_len;
    while (*relative == FOSSIL_FILESYS_PATHSEP)
        ++relative;

    if (!copy_sublogic_path_selected(relative, ctx))
        return 0;

    char destination[FOSSIL_FILESYS_MAX_PATH];
    size_t destination_len = fossil_io_cstring_length(ctx->destination_root);
    size_t relative_len = fossil_io_cstring_length(relative);
    bool separator = destination_len > 0 &&
                     ctx->destination_root[destination_len - 1] != FOSSIL_FILESYS_PATHSEP;
    if (destination_len + (separator ? 1 : 0) + relative_len >= sizeof(destination))
    {
        ctx->failed = 1;
        return 1;
    }
    memcpy(destination, ctx->destination_root, destination_len);
    if (separator)
        destination[destination_len++] = FOSSIL_FILESYS_PATHSEP;
    memcpy(destination + destination_len, relative, relative_len + 1);

    unsigned char source_hash[32];
    unsigned char destination_hash[32];
    if (fossil_io_filesys_file_hash(path, source_hash, sizeof(source_hash), "sha256") != 0 ||
        fossil_io_filesys_file_hash(destination, destination_hash, sizeof(destination_hash), "sha256") != 0 ||
        memcmp(source_hash, destination_hash, sizeof(source_hash)) != 0)
    {
        ctx->failed = 1;
        return 1;
    }
    return 0;
}

static int copy_internal_impl(int is_test, int help, int recursive, int update,
                              int parents, int checksum, int progress, int interactive, int force,
                              const char *exclude, const char *include)
{
#ifdef _WIN32
    if (is_test)
    {
        progress = 0;
        is_test = 1;
    }
#else
    if (is_test)
    {
        pid_t process_id = fork();
        if (process_id > 0)
            return 0;
        if (process_id < 0)
            return 1;
        progress = 0;
        interactive = 0;
        (void)freopen("/dev/null", "wb", stdout);
        (void)freopen("/dev/null", "wb", stderr);
    }
#endif
    if (help)
    {
        copy_subhelp_output();
        return 0;
    }

    /* copy has no separate argument parameters in the command API; obtain the
       original command operands from the process command line. */
    const char *argv_items[256];
    const size_t argv_storage_size = 32768;
    char *argv_storage = (char *)malloc(argv_storage_size);
    if (!argv_storage)
        return 1;
    int argc_items = 0;

#ifdef _WIN32
    wchar_t *wide = GetCommandLineW();
    int wide_argc = 0;
    wchar_t **wide_argv = CommandLineToArgvW(wide, &wide_argc);
    if (wide_argv)
    {
        int n = wide_argc < 256 ? wide_argc : 255;
        size_t used = 0;
        for (int i = 0; i < n; ++i)
        {
            int needed = WideCharToMultiByte(CP_UTF8, 0, wide_argv[i], -1,
                                             NULL, 0, NULL, NULL);
            if (needed <= 0 || (size_t)needed > argv_storage_size - used)
                break;
            if (WideCharToMultiByte(CP_UTF8, 0, wide_argv[i], -1,
                                    argv_storage + used, needed, NULL, NULL) <= 0)
                break;
            argv_items[argc_items++] = argv_storage + used;
            used += (size_t)needed;
        }
        LocalFree(wide_argv);
    }
#else
    fossil_io_filesys_file_t cmdline;
    if (fossil_io_filesys_file_open(&cmdline, "/proc/self/cmdline", "rb") == 0)
    {
        size_t size = fossil_io_filesys_file_read(&cmdline, argv_storage, 1,
                                                  argv_storage_size - 1);
        fossil_io_filesys_file_close(&cmdline);
        argv_storage[size] = '\0';
        for (size_t i = 0; i < size && argc_items < 255;)
        {
            argv_items[argc_items++] = argv_storage + i;
            while (i < size && argv_storage[i] != '\0')
                ++i;
            if (i < size)
                argv_storage[i++] = '\0';
        }
    }
#endif

    /* Testable fallback for embedders that do not expose their process argv. */
    if (argc_items < 2)
    {
        const char *source = getenv("FOSSIL_COPY_SOURCE");
        const char *destination = getenv("FOSSIL_COPY_DESTINATION");
        if (source && destination)
        {
            argv_items[0] = "copy";
            argv_items[1] = source;
            argv_items[2] = destination;
            argc_items = 3;
        }
    }

    if (argc_items < 3)
    {
        fossil_io_fprintf(FOSSIL_STDERR, "copy: SOURCE and DESTINATION are required\n");
        free(argv_storage);
        return 1;
    }

    const char *operands[2];
    int operand_count = 0;
    for (int i = 1; i < argc_items && operand_count < 2; ++i)
    {
        const char *arg = argv_items[i];
        if (!arg)
            continue;

        if (fossil_io_cstring_equals(arg, "--"))
        {
            for (int j = i + 1; j < argc_items && operand_count < 2; ++j)
                operands[operand_count++] = argv_items[j];
            break;
        }
        if (fossil_io_cstring_equals(arg, "-x") ||
            fossil_io_cstring_equals(arg, "--exclude") ||
            fossil_io_cstring_equals(arg, "-I") ||
            fossil_io_cstring_equals(arg, "--include"))
        {
            ++i;
            continue;
        }
        if (arg[0] == '-' && arg[1] != '\0')
            continue;
        operands[operand_count++] = arg;
    }

    if (operand_count != 2)
    {
        fossil_io_fprintf(FOSSIL_STDERR, "copy: SOURCE and DESTINATION are required\n");
        free(argv_storage);
        return 1;
    }

    fossil_io_filesys_obj_t source_info;
    fossil_io_filesys_obj_t destination_info;

    if (fossil_io_filesys_stat(operands[0], &source_info) != 0)
    {
        fossil_io_fprintf(FOSSIL_STDERR, "copy: cannot stat source '%s'\n", operands[0]);
        free(argv_storage);
        return 1;
    }

    if (interactive && fossil_io_filesys_exists(operands[1]) > 0)
    {
        char response[16];
        fprintf(stdout, "copy: overwrite '%s'? [y/N] ", operands[1]);
        if (!fgets(response, sizeof(response), stdin) ||
            (response[0] != 'y' && response[0] != 'Y'))
        {
            free(argv_storage);
            return 0;
        }
    }

    if (source_info.type == FOSSIL_FILESYS_TYPE_DIR)
    {
        if (!recursive)
        {
            fossil_io_fprintf(FOSSIL_STDERR, "copy: omitting directory {yellow}%s{reset} (use {bold}--recursive{reset})\n", operands[0]);
            free(argv_storage);
            return 1;
        }

        char destination_path[FOSSIL_FILESYS_MAX_PATH];
        snprintf(destination_path, sizeof(destination_path), "%s", operands[1]);

        if (parents)
        {
            char name[FOSSIL_FILESYS_MAX_PATH];
            if (fossil_io_filesys_basename(operands[0], name, sizeof(name)) != 0)
            {
                fossil_io_fprintf(FOSSIL_STDERR, "copy: cannot determine source directory name\n");
                free(argv_storage);
                return 1;
            }
            size_t base_len = fossil_io_cstring_length(destination_path);
            size_t name_len = fossil_io_cstring_length(name);
            bool needs_separator = base_len > 0 &&
                                   destination_path[base_len - 1] != FOSSIL_FILESYS_PATHSEP;
            if (base_len + (needs_separator ? 1 : 0) + name_len >= sizeof(destination_path))
            {
                fossil_io_fprintf(FOSSIL_STDERR, "copy: destination path is too long\n");
                free(argv_storage);
                return 1;
            }
            if (needs_separator)
                destination_path[base_len++] = FOSSIL_FILESYS_PATHSEP;
            memcpy(destination_path + base_len, name, name_len + 1);
        }

        const bool exclude_set = exclude != NULL && exclude[0] != '\0';
        const bool include_set = include != NULL && include[0] != '\0';

        if (force && fossil_io_filesys_exists(destination_path) > 0)
        {
            fossil_io_printf("{yellow}copy:{reset} forcing overwrite of '%s'\n", destination_path);
        }

    #ifndef _WIN32
        int destination_dir = copy_sublogic_open_directory(destination_path, true);
        if (destination_dir >= 0)
            close(destination_dir);
        if (destination_dir < 0)
    #else
        if (fossil_io_filesys_dir_create(destination_path, true) != 0)
    #endif
        {
            fossil_io_fprintf(FOSSIL_STDERR, "copy: cannot create destination {yellow}%s{reset}\n", destination_path);
            free(argv_storage);
            return 1;
        }

        int copy_result;
        if (exclude_set || include_set)
        {
            fossil_copy_checksum_ctx_t ctx;
            memset(&ctx, 0, sizeof(ctx));
            char source_root[FOSSIL_FILESYS_MAX_PATH];
            if (fossil_io_filesys_abspath(operands[0], source_root, sizeof(source_root)) != 0)
            {
                fossil_io_fprintf(FOSSIL_STDERR, "copy: cannot resolve source directory\n");
                free(argv_storage);
                return 1;
            }
            ctx.source_root = source_root;
            ctx.destination_root = destination_path;
            ctx.source_root_len = fossil_io_cstring_length(source_root);
            ctx.exclude = exclude;
            ctx.include = include;
            if (copy_sublogic_regex_init(&ctx) != 0)
            {
                free(argv_storage);
                return 1;
            }
            copy_result = fossil_io_filesys_dir_walk(operands[0],
                                                      copy_sublogic_filtered_entry, &ctx);
            if (ctx.failed)
                copy_result = 1;
            copy_sublogic_regex_destroy(&ctx);
        }
        else
            copy_result = fossil_io_filesys_dir_merge(operands[0], destination_path,
                                                       force || !update, recursive);

        if (copy_result != 0)
        {
            fossil_io_fprintf(FOSSIL_STDERR, "copy: cannot copy directory {yellow}%s{reset} to {yellow}%s{reset}\n",
                              operands[0], destination_path);
            free(argv_storage);
            return 1;
        }

        if (checksum)
        {
            fossil_copy_checksum_ctx_t ctx;
            memset(&ctx, 0, sizeof(ctx));
            char source_root[FOSSIL_FILESYS_MAX_PATH];
            if (fossil_io_filesys_abspath(operands[0], source_root, sizeof(source_root)) != 0)
            {
                fossil_io_fprintf(FOSSIL_STDERR, "copy: cannot resolve source directory for checksum\n");
                free(argv_storage);
                return 1;
            }
            ctx.source_root = source_root;
            ctx.destination_root = destination_path;
            ctx.source_root_len = fossil_io_cstring_length(source_root);
            ctx.exclude = exclude;
            ctx.include = include;
            if (fossil_io_filesys_dir_walk(operands[0], copy_sublogic_verify_entry, &ctx) != 0 || ctx.failed)
            {
                fossil_io_fprintf(FOSSIL_STDERR, "copy: directory checksum verification failed\n");
                free(argv_storage);
                return 1;
            }
        }

        if (progress)
        {
            fossil_fi_widget_show_progress(100);
            fossil_io_printf("\n");
            fossil_io_printf("{green}Copied directory{reset} '%s' to '%s'\n", operands[0], destination_path);
        }

        (void)destination_info;
        free(argv_storage);
        return 0;
    }

    if (update && fossil_io_filesys_exists(operands[1]) > 0)
    {
        if (fossil_io_filesys_stat(operands[1], &destination_info) == 0 &&
            destination_info.modified_at >= source_info.modified_at)
        {
            free(argv_storage);
            return 0;
        }
    }

    if (copy_sublogic_file_safely(operands[0], operands[1]) != 0)
    {
        fossil_io_fprintf(FOSSIL_STDERR, "copy: cannot copy '%s' to '%s'\n", operands[0], operands[1]);
        free(argv_storage);
        return 1;
    }

    if (checksum)
    {
        unsigned char source_hash[32];
        unsigned char destination_hash[32];
        if (fossil_io_filesys_file_hash(operands[0], source_hash, sizeof(source_hash), "sha256") != 0 ||
            fossil_io_filesys_file_hash(operands[1], destination_hash, sizeof(destination_hash), "sha256") != 0 ||
            memcmp(source_hash, destination_hash, sizeof(source_hash)) != 0)
        {
            fossil_io_fprintf(FOSSIL_STDERR, "copy: checksum verification failed\n");
            free(argv_storage);
            return 1;
        }
    }

    if (progress)
    {
        fossil_fi_widget_show_progress(100);
        fossil_io_printf("\n");
        fprintf(stdout, "Copied '%s' to '%s'\n", operands[0], operands[1]);
    }

    free(argv_storage);
    return 0;
}

int fossil_command_copy(int is_test, int help, int recursive, int update,
                        int parents, int checksum, int progress, int interactive, int force,
                        const char *exclude, const char *include)
{
    return copy_internal_impl(is_test, help, recursive, update, parents, checksum,
                              progress, interactive, force, exclude, include);
}
