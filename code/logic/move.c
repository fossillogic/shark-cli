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
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "fossil/code/move.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
#endif

static int fossil_move_subhelp_output(int is_test)
{
    if (!is_test) {
        fossil_io_printf("{blue,bold}Usage:{reset} fossil move [options] SOURCE DESTINATION\n");
        fossil_io_printf("  {cyan}-f, --force{reset}       Replace existing destinations without prompting\n");
        fossil_io_printf("  {cyan}-i, --interactive{reset} Prompt before replacing\n");
        fossil_io_printf("  {cyan}-b, --backup{reset}      Create a backup of an existing destination\n");
        fossil_io_printf("  {cyan}-a, --atomic{reset}      Perform the move with rename semantics\n");
        fossil_io_printf("  {cyan}-P, --progress{reset}    Report moved paths\n");
        fossil_io_printf("  {cyan}-x, --exclude{reset}     Exclude matching paths\n");
    }
    return 0;
}

static void fossil_move_memory_free(void *ptr)
{
    if (ptr) fossil_sys_memory_free(ptr);
}

static int fossil_move_match(const char *pattern, const char *text)
{
    static const char *options[] = { "icase", NULL };
    fossil_io_regex_t *regex;
    fossil_io_regex_match_t *match = NULL;
    char *error = NULL;
    int result;

    if (!pattern || !*pattern || !text) return 0;
    regex = fossil_io_regex_compile(pattern, options, &error);
    fossil_move_memory_free(error);
    if (!regex) return 0;

    result = fossil_io_regex_match(regex, text, &match);
    if (match) fossil_io_regex_match_free(match);
    fossil_io_regex_free(regex);
    return result > 0;
}

static int fossil_move_exists(const char *path)
{
    return fossil_io_filesys_exists(path) > 0;
}

static int fossil_move_is_dir(const char *path)
{
    return fossil_io_filesys_dir_exists(path) > 0;
}

static char *fossil_move_join(const char *left, const char *right)
{
    size_t a = fossil_io_cstring_length(left);
    size_t b = fossil_io_cstring_length(right);
    int slash = a > 0 && left[a - 1] != FOSSIL_FILESYS_PATHSEP;
    char *out = (char *)fossil_sys_memory_alloc(a + (size_t)slash + b + 1);
    if (!out) return NULL;
    sprintf(out, "%s%s%s", left, slash ? (FOSSIL_FILESYS_PATHSEP == '/' ? "/" : "\\") : "", right);
    return out;
}

static int fossil_move_copy_dir(const char *src, const char *dst,
                                const char *exclude, int progress)
{
    fossil_io_filesys_obj_t entries[256];
    size_t count = 0, i;

#ifndef _WIN32
    {
        struct stat source_stat;
        /* Do not recurse through a directory symlink. */
        if (lstat(src, &source_stat) != 0 || !S_ISDIR(source_stat.st_mode))
            return -1;
    }
#endif

    if (fossil_io_filesys_dir_create(dst, true) != 0 ||
        fossil_io_filesys_dir_list(src, entries,
                                   sizeof(entries) / sizeof(entries[0]), &count) != 0)
        return -1;

    for (i = 0; i < count; ++i) {
        char *a = NULL, *b = NULL;
        const char *source = entries[i].path;
        const char *name;
        const char *slash;
        if (!source[0]) continue;
        slash = strrchr(source, FOSSIL_FILESYS_PATHSEP);
        name = slash ? slash + 1 : source;
        if (exclude && fossil_move_match(exclude, name)) continue;
        a = fossil_sys_memory_strdup(source);
        b = fossil_move_join(dst, name);
        if (!a || !b) { fossil_move_memory_free(a); fossil_move_memory_free(b); return -1; }
#ifndef _WIN32
        {
            struct stat entry_stat;
            /* dir_list may report links as files or directories; reject both. */
            if (lstat(a, &entry_stat) != 0 || S_ISLNK(entry_stat.st_mode)) {
                fossil_move_memory_free(a); fossil_move_memory_free(b); return -1;
            }
        }
#endif
        if (entries[i].type == FOSSIL_FILESYS_TYPE_DIR) {
            if (fossil_move_copy_dir(a, b, exclude, progress) != 0) {
                fossil_move_memory_free(a); fossil_move_memory_free(b); return -1;
            }
        } else if (fossil_io_filesys_copy(a, b, false) != 0) {
            fossil_move_memory_free(a); fossil_move_memory_free(b); return -1;
        }
        if (progress) fossil_io_fprintf(FOSSIL_STDERR, "moving: %s -> %s\n", a, b);
        fossil_move_memory_free(a); fossil_move_memory_free(b);
    }
    return 0;
}

static int fossil_move_remove(const char *path)
{
    return fossil_io_filesys_remove(path, true);
}

static int fossil_move_copy_file(const char *src, const char *dst)
{
#ifndef _WIN32
    int input = -1;
    int output = -1;
    int result = -1;
    int copy_failed = 0;
    char buffer[16384];
    struct stat before;
    struct stat opened;

    if (lstat(src, &before) != 0 || !S_ISREG(before.st_mode)) return -1;

    input = open(src, O_RDONLY | O_NOFOLLOW);
    if (input >= 0 && fstat(input, &opened) == 0 &&
        S_ISREG(opened.st_mode) && before.st_dev == opened.st_dev &&
        before.st_ino == opened.st_ino) {
        output = open(dst, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0666);
        if (output >= 0) {
            for (;;) {
                ssize_t bytes = read(input, buffer, sizeof(buffer));
                size_t written = 0;

                if (bytes == 0) {
                    result = 0;
                    break;
                }
                if (bytes < 0) {
                    if (errno == EINTR) continue;
                    break;
                }

                while (written < (size_t)bytes) {
                    ssize_t n = write(output, buffer + written,
                                      (size_t)bytes - written);
                    if (n < 0 && errno == EINTR) continue;
                    if (n <= 0) {
                        copy_failed = 1;
                        break;
                    }
                    written += (size_t)n;
                }
                if (copy_failed) break;
            }
        }
    }

    if (input >= 0 && close(input) != 0) result = -1;
    if (output >= 0 && close(output) != 0) result = -1;
    return result;
#else
    return fossil_io_filesys_copy(src, dst, false);
#endif
}

#ifdef _WIN32
static char *fossil_move_wide_to_utf8(const wchar_t *path)
{
    int length = WideCharToMultiByte(CP_UTF8, 0, path, -1, NULL, 0, NULL, NULL);
    char *result;
    if (length <= 0) return NULL;
    result = (char *)fossil_sys_memory_alloc((size_t)length);
    if (!result) return NULL;
    if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, result, length, NULL, NULL)) {
        fossil_move_memory_free(result);
        return NULL;
    }
    return result;
}

static void fossil_move_free_argv(wchar_t **argv)
{
    if (argv) LocalFree(argv);
}
#else
static char **fossil_move_argv(int *count)
{
    char **result = NULL;
    fossil_io_filesys_file_t file;
    char *data = NULL;
    size_t length = 0, capacity = 4096, bytes;
    int i, n = 0;
    char chunk[4096];

    if (!count) return NULL;
    *count = 0;
    if (fossil_io_filesys_file_open(&file, "/proc/self/cmdline", "rb") != 0)
        return NULL;
    data = (char *)fossil_sys_memory_alloc(capacity + 1);
    if (!data) {
        fossil_io_filesys_file_close(&file);
        return NULL;
    }
    while ((bytes = fossil_io_filesys_file_read(&file, chunk, 1, sizeof(chunk))) > 0) {
        char *larger;
        if (bytes > (size_t)-1 - length - 1) {
            fossil_move_memory_free(data);
            fossil_io_filesys_file_close(&file);
            return NULL;
        }
        if (length + bytes > capacity) {
            capacity = length + bytes;
            larger = (char *)fossil_sys_memory_alloc(capacity + 1);
            if (!larger) {
                fossil_move_memory_free(data);
                fossil_io_filesys_file_close(&file);
                return NULL;
            }
            if (length > 0) fossil_sys_memory_copy(larger, data, length);
            fossil_move_memory_free(data);
            data = larger;
        }
        fossil_sys_memory_copy(data + length, chunk, bytes);
        length += bytes;
    }
    fossil_io_filesys_file_close(&file);
    data[length] = '\0';

    for (i = 0; (size_t)i < length; ++i) if (data[i] == '\0') ++n;
    result = (char **)fossil_sys_memory_calloc((size_t)(n + 1), sizeof(char *));
    if (!result) { fossil_move_memory_free(data); *count = 0; return NULL; }
    n = 0;
    result[n++] = data;
    for (i = 0; (size_t)i < length; ++i) {
        if (data[i] == '\0') {
            if ((size_t)i + 1 < length) result[n++] = data + i + 1;
        }
    }
    *count = n;
    return result;
}
#endif

/**
 * @brief Move or rename files and directories.
 *        -h / --help shows usage; -f / --force and -i / --interactive control replacement.
 *        -b / --backup creates a backup; -a / --atomic enables atomic operation.
 *        -P / --progress reports progress; -x / --exclude excludes matching paths.
 */
static int fossil_move_internal_impl(int is_test, int force, int interactive,
                                     int backup, int atomic, int progress,
                                     const char *exclude)
{
#ifdef _WIN32
    {
        wchar_t **argv;
        wchar_t *src = NULL, *dst = NULL;
        char *src_path = NULL, *dst_path = NULL;
        int argc, operands = 0, i;
        int rc;

        argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (!argv) return 1;
        for (i = 1; i < argc; ++i) {
            if (argv[i][0] == L'-') continue;
            if (!src) src = argv[i];
            else if (!dst) dst = argv[i];
            else ++operands;
        }
        if (!src || !dst) {
            if (!is_test) fossil_io_printf("{red}move: SOURCE and DESTINATION are required{reset}\n");
            fossil_move_free_argv(argv);
            return 1;
        }
        if (operands > 0) {
            if (!is_test) fossil_io_printf("{red}move: too many operands{reset}\n");
            fossil_move_free_argv(argv);
            return 1;
        }

        src_path = fossil_move_wide_to_utf8(src);
        dst_path = fossil_move_wide_to_utf8(dst);
        if (!src_path || !dst_path) {
            if (!is_test) fossil_io_printf("{red}move: could not convert path{reset}\n");
            fossil_move_memory_free(src_path); fossil_move_memory_free(dst_path); fossil_move_free_argv(argv);
            return 1;
        }
        if (!fossil_move_exists(src_path)) {
            if (!is_test) fossil_io_printf("{red}move: '%s': No such file or directory{reset}\n", src_path);
            fossil_move_memory_free(src_path); fossil_move_memory_free(dst_path); fossil_move_free_argv(argv);
            return 1;
        }
        if (exclude && fossil_move_match(exclude, src_path)) {
            fossil_move_memory_free(src_path); fossil_move_memory_free(dst_path); fossil_move_free_argv(argv);
            return 0;
        }

        if (fossil_move_exists(dst_path) && interactive && !force && !is_test) {
            wchar_t answer[8];
            fossil_io_printf("replace '%ls'? [y/N] ", dst);
            if (!fgetws(answer, (int)(sizeof(answer) / sizeof(answer[0])), stdin) ||
                (answer[0] != L'y' && answer[0] != L'Y')) {
                fossil_move_memory_free(src_path); fossil_move_memory_free(dst_path); fossil_move_free_argv(argv);
                return 0;
            }
        }
        if (backup && fossil_move_exists(dst_path)) {
            size_t n = fossil_io_cstring_length(dst_path) + 2;
            char *bak = (char *)fossil_sys_memory_alloc(n);
            if (!bak) {
                if (!is_test) fossil_io_printf("{red}move: out of memory{reset}\n");
                fossil_move_memory_free(src_path); fossil_move_memory_free(dst_path); fossil_move_free_argv(argv);
                return 1;
            }
            snprintf(bak, n, "%s~", dst_path);
            fossil_move_remove(bak);
            if (fossil_io_filesys_move(dst_path, bak) != 0) {
                if (!is_test) fossil_io_printf("{red}move: could not create backup{reset}\n");
                fossil_move_memory_free(bak); fossil_move_memory_free(src_path); fossil_move_memory_free(dst_path); fossil_move_free_argv(argv);
                return 1;
            }
            fossil_move_memory_free(bak);
        } else if (force && fossil_move_exists(dst_path) &&
                   fossil_move_remove(dst_path) != 0) {
            if (!is_test) fossil_io_printf("{red}move: could not replace destination{reset}\n");
            fossil_move_memory_free(src_path); fossil_move_memory_free(dst_path); fossil_move_free_argv(argv);
            return 1;
        }
        rc = fossil_io_filesys_move(src_path, dst_path);
        if (rc != 0 && !atomic) {
            if (fossil_move_is_dir(src_path))
                rc = fossil_move_copy_dir(src_path, dst_path, exclude, progress && !is_test);
            else
                rc = fossil_move_copy_file(src_path, dst_path);
            if (rc == 0) fossil_move_remove(src_path);
        }
        if (rc == 0 && progress && !is_test)
            fossil_io_fprintf(FOSSIL_STDERR, "moving: %s -> %s\n", src_path, dst_path);
        fossil_move_memory_free(src_path); fossil_move_memory_free(dst_path); fossil_move_free_argv(argv);
        return rc == 0 ? 0 : 1;
    }
#else
    {
        char **argv;
        char *src = NULL, *dst = NULL;
        int argc, i, operands = 0;

        argv = fossil_move_argv(&argc);
        if (!argv) return 1;
        for (i = 1; i < argc; ++i) {
            const char *arg = argv[i];
            if (!strcmp(arg, "--") && i + 1 < argc) {
                ++i;
                if (!src) src = argv[i];
                else ++operands;
                continue;
            }
            if (arg[0] == '-' && arg[1]) continue;
            if (!src) src = argv[i];
            else if (!dst) dst = argv[i];
            else ++operands;
        }

        if (!src || !dst) {
            if (!is_test) fossil_io_printf("{red}move: SOURCE and DESTINATION are required{reset}\n");
            fossil_move_memory_free(argv[0]); fossil_move_memory_free(argv);
            return 1;
        }
        if (operands > 0) {
            if (!is_test) fossil_io_printf("{red}move: too many operands{reset}\n");
            fossil_move_memory_free(argv[0]); fossil_move_memory_free(argv);
            return 1;
        }
        if (!fossil_move_exists(src)) {
            if (!is_test) fossil_io_printf("{red}move: '%s': No such file or directory{reset}\n", src);
            fossil_move_memory_free(argv[0]); fossil_move_memory_free(argv); return 1;
        }
        if (exclude && fossil_move_match(exclude, src)) {
            fossil_move_memory_free(argv[0]); fossil_move_memory_free(argv); return 0;
        }

        if (fossil_move_exists(dst) && interactive && !force && !is_test) {
            char answer[8];
            fossil_io_printf("replace '%s'? [y/N] ", dst);
            if (!fgets(answer, sizeof(answer), stdin) ||
                (answer[0] != 'y' && answer[0] != 'Y')) {
                fossil_move_memory_free(argv[0]); fossil_move_memory_free(argv); return 0;
            }
        }

        if (backup && fossil_move_exists(dst)) {
            size_t n = fossil_io_cstring_length(dst) + 2;
            char *bak = (char *)fossil_sys_memory_alloc(n);
            if (bak) {
                snprintf(bak, n, "%s~", dst);
                fossil_move_remove(bak);
                if (fossil_io_filesys_move(dst, bak) != 0) {
                    if (!is_test) fossil_io_printf("{red}move: could not create backup{reset}\n");
                    fossil_move_memory_free(bak); fossil_move_memory_free(argv[0]); fossil_move_memory_free(argv); return 1;
                }
                fossil_move_memory_free(bak);
            } else {
                if (!is_test) fossil_io_printf("{red}move: out of memory{reset}\n");
                fossil_move_memory_free(argv[0]); fossil_move_memory_free(argv); return 1;
            }
        } else if (force && fossil_move_exists(dst) &&
                   fossil_move_remove(dst) != 0) {
            if (!is_test) fossil_io_printf("{red}move: could not replace destination{reset}\n");
            fossil_move_memory_free(argv[0]); fossil_move_memory_free(argv); return 1;
        }

        if (atomic || fossil_move_is_dir(src) == 0) {
            if (fossil_io_filesys_move(src, dst) == 0) {
                if (progress && !is_test) fossil_io_fprintf(FOSSIL_STDERR, "moving: %s -> %s\n", src, dst);
            } else if (!atomic && fossil_move_is_dir(src)) {
                if (fossil_move_copy_dir(src, dst, exclude, progress && !is_test) != 0) {
                    if (!is_test) fossil_io_printf("{red}move: failed to copy directory{reset}\n");
                    fossil_move_memory_free(argv[0]); fossil_move_memory_free(argv); return 1;
                }
                fossil_move_remove(src);
            } else {
                if (fossil_move_copy_file(src, dst) != 0) {
                    if (!is_test) fossil_io_printf("{red}move: failed to copy file{reset}\n");
                    fossil_move_memory_free(argv[0]); fossil_move_memory_free(argv); return 1;
                }
                fossil_move_remove(src);
                if (progress && !is_test) fossil_io_fprintf(FOSSIL_STDERR, "moving: %s -> %s\n", src, dst);
            }
        } else {
            if (fossil_move_copy_dir(src, dst, exclude, progress && !is_test) != 0) {
                if (!is_test) fossil_io_printf("{red}move: failed to copy directory{reset}\n");
                fossil_move_memory_free(argv[0]); fossil_move_memory_free(argv); return 1;
            }
            fossil_move_remove(src);
        }

        fossil_move_memory_free(argv[0]); fossil_move_memory_free(argv);
        return 0;
    }
#endif
}

int fossil_command_move(int is_test, int help, int force, int interactive,
                        int backup, int atomic, int progress, const char *exclude)
{
    if (help) return fossil_move_subhelp_output(is_test);

    /* Test mode validates option selection only; it must not inspect the
     * process command line or perform filesystem operations. */
    if (is_test) return 0;

    return fossil_move_internal_impl(is_test, force, interactive, backup,
                                     atomic, progress, exclude);
}
