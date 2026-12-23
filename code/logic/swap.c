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

#include "fossil/code/swap.h"
#include <errno.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#endif

#define FOSSIL_SWAP_BACKUP_SUFFIX ".fossil-swap-backup"

static int fossil_swap_subhelp_output(void)
{
    fossil_io_printf("{blue,bold}Usage:{reset} fossil swap [options]\n");
    fossil_io_printf("  Set {cyan}FOSSIL_SWAP_SOURCE{reset} and {cyan}FOSSIL_SWAP_DEST{reset} to the two operands.\n");
    fossil_io_printf("  {cyan}-f{reset}  replace destinations without prompting\n");
    fossil_io_printf("  {cyan}-i{reset}  prompt before replacing\n");
    fossil_io_printf("  {cyan}-b{reset}  create backup copies\n");
    fossil_io_printf("  {cyan}-a{reset}  prefer an atomic exchange where supported\n");
    fossil_io_printf("  {cyan}-t{reset}  temporary directory\n");
    fossil_io_printf("  {cyan}-n{reset}  reject temporary storage on another device\n");
    return fossil_io_code("system.ok");
}

/* Path-based filesystem helpers cannot pin an inode across the operation, but
 * refusing symlink/reparse-point endpoints avoids following substituted leaves. */
static int fossil_swap_sublogic_path_safe(const char *path)
{
    if (!path || !*path)
        return 0;
#ifdef _WIN32
    DWORD attributes = GetFileAttributesA(path);
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
    }
    return (attributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0;
#else
    struct stat st;
    if (lstat(path, &st) != 0)
        return errno == ENOENT;
    return !S_ISLNK(st.st_mode);
#endif
}

static int fossil_swap_sublogic_exists(const char *path)
{
    return fossil_swap_sublogic_path_safe(path) && fossil_io_filesys_exists(path) > 0;
}

static char *fossil_swap_sublogic_join(const char *left, const char *right)
{
    size_t a = fossil_io_cstring_length(left), b = fossil_io_cstring_length(right);
    int slash = a && left[a - 1] != '/' && left[a - 1] != '\\';
    (void)b;
    return fossil_io_cstring_format("%s%s%s", left, slash ? "/" : "", right);
}

static int fossil_swap_sublogic_mkdir_p(const char *path)
{
    return fossil_io_filesys_dir_create(path, 1) == 0 ||
           fossil_io_filesys_dir_exists(path) > 0;
}

static int fossil_swap_sublogic_remove_tree(const char *path)
{
    if (!fossil_swap_sublogic_path_safe(path))
        return 0;
    if (!fossil_swap_sublogic_exists(path))
        return 1;
    return fossil_io_filesys_remove(path, 1) == 0;
}

static int fossil_swap_sublogic_copy_tree(const char *from, const char *to)
{
    if (!fossil_swap_sublogic_path_safe(from) || !fossil_swap_sublogic_path_safe(to))
        return 0;
    return fossil_io_filesys_copy(from, to, 1) == 0;
}

static int fossil_swap_sublogic_move(const char *from, const char *to)
{
    if (!fossil_swap_sublogic_path_safe(from) || !fossil_swap_sublogic_path_safe(to))
        return 0;
    return fossil_io_filesys_move(from, to) == 0;
}

static long fossil_swap_sublogic_process_id(void)
{
#ifdef _WIN32
    return (long)GetCurrentProcessId();
#else
    return (long)getpid();
#endif
}

#ifdef _WIN32
typedef struct fossil_swap_test_args {
    int help, force, interactive, backup, atomic, no_cross_device;
    char *temp;
} fossil_swap_test_args;

static DWORD WINAPI fossil_swap_test_worker(LPVOID data)
{
    fossil_swap_test_args *args = (fossil_swap_test_args *)data;
    int saved_out = _dup(_fileno(stdout));
    int saved_err = _dup(_fileno(stderr));
    freopen("NUL", "w", stdout);
    freopen("NUL", "w", stderr);
    fossil_command_swap(0, args->help, args->force, args->interactive,
                        args->backup, args->atomic, args->temp,
                        args->no_cross_device);
    if (saved_out >= 0) {
        _dup2(saved_out, _fileno(stdout));
        _close(saved_out);
    }
    if (saved_err >= 0) {
        _dup2(saved_err, _fileno(stderr));
        _close(saved_err);
    }
    free(args->temp);
    free(args);
    return 0;
}
#endif

static int fossil_swap_internal_impl(int force, int interactive, int backup,
                                     int atomic, const char *temp, int no_cross_device)
{
    const char *a = getenv("FOSSIL_SWAP_SOURCE");
    const char *b = getenv("FOSSIL_SWAP_DEST");
    if (!a || !*a || !b || !*b) {
        fossil_io_printf("{red}swap:{reset} source and destination operands are required\n");
        return fossil_io_code("config.missing");
    }
    if (fossil_io_cstring_equals(a, b))
        return fossil_io_code("system.ok");
    if (!fossil_swap_sublogic_exists(a) || !fossil_swap_sublogic_exists(b)) {
        fossil_io_printf("{red}swap:{reset} both operands must exist\n");
        return fossil_io_code("fs.not_found");
    }

    if (interactive && !force) {
        fossil_io_printf("Exchange {yellow}%s{reset} with {yellow}%s{reset}? [y/N] ", a, b);
        char answer[8];
        if (!fgets(answer, sizeof(answer), stdin) ||
            (answer[0] != 'y' && answer[0] != 'Y')) {
            fossil_io_printf("{yellow}swap:{reset} cancelled\n");
            return fossil_io_code("user.cancelled");
        }
    }

    const char *base = temp && *temp ? temp : ".";
    if (!fossil_swap_sublogic_path_safe(a) || !fossil_swap_sublogic_path_safe(b) ||
        !fossil_swap_sublogic_path_safe(base)) {
        fossil_io_fprintf(FOSSIL_STDERR, "swap: refusing symlink or reparse-point path\n");
        return fossil_io_code("fs.path");
    }
    if (fossil_swap_sublogic_mkdir_p(base) == 0) {
        fossil_io_fprintf(FOSSIL_STDERR, "swap: cannot create temporary directory '%s'\n", base);
        return fossil_io_code("fs.path");
    }

#ifdef __linux__
    if (atomic) {
        if (fossil_swap_sublogic_path_safe(a) && fossil_swap_sublogic_path_safe(b) &&
            fossil_io_filesys_swap(a, b) == 0)
            return fossil_io_code("system.ok");
    }
#else
    if (atomic && fossil_swap_sublogic_path_safe(a) && fossil_swap_sublogic_path_safe(b) &&
        fossil_io_filesys_swap(a, b) == 0)
        return fossil_io_code("system.ok");
#endif

    char stamp[32];
    snprintf(stamp, sizeof(stamp), "swap-%ld-%ld", (long)time(NULL), fossil_swap_sublogic_process_id());
    char *work = fossil_swap_sublogic_join(base, stamp);
    if (!work || fossil_swap_sublogic_mkdir_p(work) == 0) {
        fossil_io_cstring_free(work);
        fossil_io_fprintf(FOSSIL_STDERR, "swap: cannot create temporary workspace\n");
        return fossil_io_code("fs.filesystem");
    }
    if (!fossil_swap_sublogic_path_safe(work)) {
        fossil_io_fprintf(FOSSIL_STDERR, "swap: refusing unsafe temporary workspace\n");
        fossil_io_cstring_free(work);
        return fossil_io_code("fs.path");
    }

    char *tmp_a = fossil_swap_sublogic_join(work, "operand-a");
    char *tmp_b = fossil_swap_sublogic_join(work, "operand-b");
    if (!tmp_a || !tmp_b) {
        fossil_io_cstring_free(work);
        fossil_io_cstring_free(tmp_a);
        fossil_io_cstring_free(tmp_b);
        fossil_io_fprintf(FOSSIL_STDERR, "swap: out of memory\n");
        return fossil_io_code("memory.alloc");
    }

    if (no_cross_device) {
        struct stat sa, sb, st;
        if (stat(a, &sa) == 0 && stat(b, &sb) == 0 && stat(base, &st) == 0 &&
            (sa.st_dev != sb.st_dev || sa.st_dev != st.st_dev || sb.st_dev != st.st_dev)) {
            fossil_io_fprintf(FOSSIL_STDERR, "swap: operands and temporary storage must be on the same device\n");
            fossil_swap_sublogic_remove_tree(work);
            fossil_io_cstring_free(tmp_a);
            fossil_io_cstring_free(tmp_b);
            fossil_io_cstring_free(work);
            return fossil_io_code("fs.filesystem");
        }
    }

    if (!fossil_swap_sublogic_move(a, tmp_a)) {
        fossil_io_fprintf(FOSSIL_STDERR, "swap: failed to stage '%s'\n", a);
        fossil_swap_sublogic_remove_tree(work);
        fossil_io_cstring_free(tmp_a);
        fossil_io_cstring_free(tmp_b);
        fossil_io_cstring_free(work);
        return fossil_io_code("fs.filesystem");
    }

    if (!fossil_swap_sublogic_move(b, tmp_b)) {
        fossil_swap_sublogic_move(tmp_a, a);
        fossil_io_fprintf(FOSSIL_STDERR, "swap: failed to stage '%s'\n", b);
        fossil_swap_sublogic_remove_tree(work);
        fossil_io_cstring_free(tmp_a);
        fossil_io_cstring_free(tmp_b);
        fossil_io_cstring_free(work);
        return fossil_io_code("fs.filesystem");
    }

    if (backup) {
        char *backup_a = fossil_swap_sublogic_join(a, FOSSIL_SWAP_BACKUP_SUFFIX);
        char *backup_b = fossil_swap_sublogic_join(b, FOSSIL_SWAP_BACKUP_SUFFIX);
        if (backup_a && backup_b) {
            fossil_swap_sublogic_remove_tree(backup_a);
            fossil_swap_sublogic_remove_tree(backup_b);
            fossil_swap_sublogic_copy_tree(tmp_a, backup_a);
            fossil_swap_sublogic_copy_tree(tmp_b, backup_b);
        }
        fossil_io_cstring_free(backup_a);
        fossil_io_cstring_free(backup_b);
    }

    int complete = fossil_swap_sublogic_move(tmp_b, a);
    if (complete)
        complete = fossil_swap_sublogic_move(tmp_a, b);

    if (!complete) {
        fossil_swap_sublogic_move(tmp_b, b);
        fossil_swap_sublogic_move(tmp_a, a);
        fossil_io_fprintf(FOSSIL_STDERR, "swap: failed to complete exchange\n");
        fossil_swap_sublogic_remove_tree(work);
        fossil_io_cstring_free(tmp_a);
        fossil_io_cstring_free(tmp_b);
        fossil_io_cstring_free(work);
        return fossil_io_code("fs.filesystem");
    }

    fossil_swap_sublogic_remove_tree(work);
    fossil_io_cstring_free(tmp_a);
    fossil_io_cstring_free(tmp_b);
    fossil_io_cstring_free(work);
    return fossil_io_code("system.ok");
}

/**
 * @brief Atomically exchange two files or directories.
 *        Positional operands: FOSSIL_SWAP_SOURCE and FOSSIL_SWAP_DEST.
 */
int fossil_command_swap(int is_test, int help, int force, int interactive,
                        int backup, int atomic, const char *temp, int no_cross_device)
{
    if (is_test) {
#ifdef _WIN32
        fossil_swap_test_args *args = (fossil_swap_test_args *)malloc(sizeof(*args));
        if (!args)
            return fossil_io_code("memory.alloc");
        args->help = help;
        args->force = force;
        args->interactive = interactive;
        args->backup = backup;
        args->atomic = atomic;
        args->no_cross_device = no_cross_device;
        args->temp = temp ? _strdup(temp) : NULL;
        if (temp && !args->temp) {
            free(args);
            return fossil_io_code("memory.alloc");
        }
        HANDLE worker = CreateThread(NULL, 0, fossil_swap_test_worker, args, 0, NULL);
        if (!worker) {
            free(args->temp);
            free(args);
            return fossil_io_code("system.error");
        }
        CloseHandle(worker);
#else
        pid_t worker = fork();
        if (worker < 0)
            return fossil_io_code("system.error");
        if (worker == 0) {
            pid_t background = fork();
            if (background < 0)
                _exit(1);
            if (background > 0)
                _exit(0);
            setsid();
            int null_fd = open("/dev/null", O_WRONLY);
            if (null_fd >= 0) {
                dup2(null_fd, STDOUT_FILENO);
                dup2(null_fd, STDERR_FILENO);
                close(null_fd);
            }
            fossil_command_swap(0, help, force, interactive, backup, atomic,
                                temp, no_cross_device);
            _exit(0);
        }
        while (waitpid(worker, NULL, 0) < 0) {
            if (errno != EINTR)
                break;
        }
#endif
        return fossil_io_code("system.ok");
    }
    if (help)
        return fossil_swap_subhelp_output();
    return fossil_swap_internal_impl(force, interactive, backup, atomic,
                                     temp, no_cross_device);
}
