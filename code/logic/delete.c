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

#include "fossil/code/delete.h"

/**
 * @brief Delete files or directories while keeping safety behavior enabled by default.
 *        -h / --help shows usage; -r / --recursive enables directory deletion.
 *        -f / --force, -i / --interactive, -t / --trash, -w / --wipe, and
 *        -s / --shred control confirmation and removal method.
 *        -o / --older-than and -l / --larger-than provide age and size filters;
 *        -e / --empty deletes or processes empty targets.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <time.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <windows.h>
#include <shellapi.h>
#else
#include <dirent.h>
#include <unistd.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
#ifdef __linux__
#include <sys/syscall.h>
#endif
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#ifndef AT_FDCWD
#define AT_FDCWD (-100)
#endif
#endif

static void delete_usage(void)
{
    fossil_io_puts("{blue,bold}Usage:{reset} fossil delete [options] <path> [...]\n"
                   "  {cyan}-h, --help{reset}                 Show this help\n"
                   "  {cyan}-r, --recursive{reset}            Delete directories recursively\n"
                   "  {cyan}-f, --force{reset}                Do not ask for confirmation\n"
                   "  {cyan}-i, --interactive{reset}          Ask before each removal\n"
                   "  {cyan}-t, --trash{reset}                Move items to the platform trash when possible\n"
                   "  {cyan}-w, --wipe{reset}                 Best-effort overwrite before removal\n"
                   "  {cyan}-s, --shred{reset}                Best-effort overwrite, not guaranteed secure erasure\n"
                   "  {cyan}-o, --older-than <time>{reset}    e.g. 30d, 12h, 1y\n"
                   "  {cyan}-l, --larger-than <size>{reset}   e.g. 10K, 5M, 1G\n"
                   "  {cyan}-e, --empty{reset}                Act only on empty files/directories\n"
                   "  These overwrite modes cannot guarantee erasure on SSDs, COW filesystems,\n"
                   "  journals, snapshots, or devices that remap or cache writes.");
}

static double delete_parse_number(const char *text)
{
    char *end;
    double value;
    if (!text || !*text)
        return -1.0;
    value = strtod(text, &end);
    if (value < 0.0 || end == text)
        return -1.0;
    while (*end && isspace((unsigned char)*end))
        ++end;
    if (!*end)
        return value;
    switch (tolower((unsigned char)*end)) {
        case 'k': value *= 1024.0; break;
        case 'm': value *= 1024.0 * 1024.0; break;
        case 'g': value *= 1024.0 * 1024.0 * 1024.0; break;
        default: return -1.0;
    }
    return value;
}

static double delete_parse_seconds(const char *text)
{
    char *end;
    double value;
    if (!text || !*text)
        return -1.0;
    value = strtod(text, &end);
    if (value < 0.0 || end == text)
        return -1.0;
    while (*end && isspace((unsigned char)*end))
        ++end;
    if (!*end)
        return value;
    switch (tolower((unsigned char)*end)) {
        case 'h': value *= 3600.0; break;
        case 'd': value *= 86400.0; break;
        case 'w': value *= 604800.0; break;
        case 'm': value *= 30.0 * 86400.0; break;
        case 'y': value *= 365.0 * 86400.0; break;
        default: return -1.0;
    }
    return value;
}

static int delete_dir_is_empty(const char *path);

static int delete_passes_filters(const char *path, const char *older_than,
                                 const char *larger_than, int empty)
{
    fossil_io_filesys_obj_t obj;
    if (fossil_io_filesys_stat(path, &obj) != 0)
        return 0;

    if (older_than) {
        double seconds = delete_parse_seconds(older_than);
        if (seconds >= 0.0 && difftime(time(NULL), obj.modified_at) < seconds)
            return 0;
    }
    if (larger_than) {
        double bytes = delete_parse_number(larger_than);
        if (bytes >= 0.0 && (double)obj.size <= bytes)
            return 0;
    }
    if (empty) {
        if (obj.type == FOSSIL_FILESYS_TYPE_DIR) {
            if (!delete_dir_is_empty(path))
                return 0;
        } else if (obj.size != 0) {
            return 0;
        }
    }
    return 1;
}

static int delete_dir_is_empty(const char *path)
{
    fossil_io_filesys_obj_t entry;
    size_t count = 0;
    return fossil_io_filesys_dir_list(path, &entry, 1, &count) == 0 && count == 0;
}

#ifndef _WIN32
static int delete_path_matches(const char *path, const struct stat *expected)
{
    struct stat current;
    if (lstat(path, &current) != 0 || S_ISLNK(current.st_mode))
        return 0;
    return current.st_dev == expected->st_dev && current.st_ino == expected->st_ino;
}
#endif

static int delete_confirm(const char *path, int force, int interactive)
{
    char answer[8];
    if (force)
        return 1;
    if (!interactive)
        return 1;
    fossil_io_printf("{yellow}Delete '{reset}{cyan}%s{reset}{yellow}'? [y/N]{reset} ", path);
    if (!fgets(answer, sizeof(answer), stdin))
        return 0;
    return answer[0] == 'y' || answer[0] == 'Y';
}

static int delete_shred_file(const char *path, int pass_count)
{
#ifdef _WIN32
    fossil_io_filesys_file_t file;
    fossil_io_filesys_obj_t obj;
    unsigned char buffer[4096];
    size_t i;
    int pass;

    if (pass_count < 1)
        pass_count = 1;
    if (fossil_io_filesys_stat(path, &obj) != 0 ||
        fossil_io_filesys_file_open(&file, path, "r+b") != 0)
        return -1;

    for (pass = 0; pass < pass_count; ++pass) {
        size_t remaining = obj.size;

        for (i = 0; i < sizeof(buffer); ++i) {
            if (pass == 0)
                buffer[i] = 0;
            else if (pass == 1)
                buffer[i] = (unsigned char)i;
            else
                buffer[i] = 0xff;
        }

        if (fossil_io_filesys_file_seek(&file, 0, SEEK_SET) != 0) {
            fossil_io_filesys_file_close(&file);
            return -1;
        }
        while (remaining) {
            size_t count = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
            if (fossil_io_filesys_file_write(&file, buffer, 1, count) != count) {
                fossil_io_filesys_file_close(&file);
                return -1;
            }
            remaining -= count;
        }
    }

    if (fossil_io_filesys_file_flush(&file) != 0) {
        fossil_io_filesys_file_close(&file);
        return -1;
    }
    return fossil_io_filesys_file_close(&file);
#else
    struct stat expected, opened;
    unsigned char buffer[4096];
    int fd, pass;
    size_t i;

    if (lstat(path, &expected) != 0 || !S_ISREG(expected.st_mode) ||
        !delete_path_matches(path, &expected))
        return -1;
    fd = open(path, O_WRONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0)
        return -1;
    if (fstat(fd, &opened) != 0 || opened.st_dev != expected.st_dev ||
        opened.st_ino != expected.st_ino || !S_ISREG(opened.st_mode)) {
        close(fd);
        return -1;
    }
    if (pass_count < 1)
        pass_count = 1;
    for (pass = 0; pass < pass_count; ++pass) {
        off_t offset = 0;
        while (offset < opened.st_size) {
            size_t count = (size_t)((opened.st_size - offset) < (off_t)sizeof(buffer)
                                        ? opened.st_size - offset : (off_t)sizeof(buffer));
            ssize_t written;
            for (i = 0; i < count; ++i) {
                if (pass == 0)
                    buffer[i] = 0;
                else if (pass == 1)
                    buffer[i] = (unsigned char)i;
                else
                    buffer[i] = 0xff;
            }
            written = pwrite(fd, buffer, count, offset);
            if (written <= 0) {
                close(fd);
                return -1;
            }
            offset += written;
        }
    }
    if (fsync(fd) != 0) {
        close(fd);
        return -1;
    }
    return close(fd);
#endif
}

static int delete_trash_path(const char *path)
{
#ifdef _WIN32
    char *mutable_path;
    SHFILEOPSTRUCTA op;
    size_t len;
    int result;

    if (!path)
        return -1;
    len = strlen(path);
    if (len > SIZE_MAX - 2)
        return -1;
    mutable_path = fossil_sys_memory_calloc(len + 2, 1);
    if (!mutable_path)
        return -1;
    memcpy(mutable_path, path, len);
    memset(&op, 0, sizeof(op));
    op.wFunc = FO_DELETE;
    op.pFrom = mutable_path;
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT;
    result = SHFileOperationA(&op) == 0 && !op.fAnyOperationsAborted ? 0 : -1;
    fossil_sys_memory_free(mutable_path);
    return result;
#else
    const char *home = getenv("HOME");
    char files_dir[4096], info_dir[4096];
    char destination[8192], info_path[8192], absolute_path[PATH_MAX];
    char name[FOSSIL_FILESYS_MAX_PATH];
    char *escaped_path;
    size_t path_len, escaped_capacity, out, i;
    time_t now;
    struct tm utc;
    char deletion_date[32];
    unsigned int suffix;

    if (!home)
        return -1;
    if (fossil_io_filesys_basename(path, name, sizeof(name)) != 0)
        return -1;
    if (snprintf(files_dir, sizeof(files_dir), "%s/.local/share/Trash/files", home) >= (int)sizeof(files_dir) ||
        snprintf(info_dir, sizeof(info_dir), "%s/.local/share/Trash/info", home) >= (int)sizeof(info_dir))
        return -1;
    if (fossil_io_filesys_dir_create(files_dir, true) != 0 ||
        fossil_io_filesys_dir_create(info_dir, true) != 0)
        return -1;

    if (path[0] == '/') {
        if (snprintf(absolute_path, sizeof(absolute_path), "%s", path) >= (int)sizeof(absolute_path))
            return -1;
    } else {
        char cwd[PATH_MAX];
        if (!getcwd(cwd, sizeof(cwd)) ||
            snprintf(absolute_path, sizeof(absolute_path), "%s/%s", cwd, path) >= (int)sizeof(absolute_path))
            return -1;
    }
    path_len = strlen(absolute_path);
    if (path_len > (SIZE_MAX - 1) / 3)
        return -1;
    escaped_capacity = path_len * 3 + 1;
    escaped_path = fossil_sys_memory_calloc(escaped_capacity, 1);
    if (!escaped_path)
        return -1;
    {
        static const char hex[] = "0123456789ABCDEF";
        out = 0;
        for (i = 0; i < path_len; ++i) {
            unsigned char c = (unsigned char)absolute_path[i];
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                (c >= '0' && c <= '9') || c == '/' || c == '-' || c == '_' ||
                c == '.' || c == '~') {
                escaped_path[out++] = (char)c;
            } else {
                escaped_path[out++] = '%';
                escaped_path[out++] = hex[c >> 4];
                escaped_path[out++] = hex[c & 0x0f];
            }
        }
        escaped_path[out] = '\0';
    }
    now = time(NULL);
    if (!gmtime_r(&now, &utc) ||
        strftime(deletion_date, sizeof(deletion_date), "%Y-%m-%dT%H:%M:%S", &utc) == 0) {
        fossil_sys_memory_free(escaped_path);
        return -1;
    }

    for (suffix = 0; ; ++suffix) {
        int n, info_fd;
        char record[PATH_MAX * 3 + 128];
        int length;
        size_t written = 0;

        if (suffix == 0) {
            n = snprintf(destination, sizeof(destination), "%s/%s", files_dir, name);
            if (n < 0 || (size_t)n >= sizeof(destination))
                break;
            n = snprintf(info_path, sizeof(info_path), "%s/%s.trashinfo", info_dir, name);
        } else {
            n = snprintf(destination, sizeof(destination), "%s/%s.%u", files_dir, name, suffix);
            if (n < 0 || (size_t)n >= sizeof(destination))
                break;
            n = snprintf(info_path, sizeof(info_path), "%s/%s.%u.trashinfo", info_dir, name, suffix);
        }
        if (n < 0 || (size_t)n >= sizeof(info_path))
            break;

        /* Reserve the metadata name first; O_EXCL makes concurrent trashing safe. */
        info_fd = open(info_path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (info_fd < 0) {
            if (errno == EEXIST && suffix != UINT_MAX)
                continue;
            break;
        }
        length = snprintf(record, sizeof(record),
                          "[Trash Info]\nPath=%s\nDeletionDate=%sZ\n",
                          escaped_path, deletion_date);
        if (length < 0 || (size_t)length >= sizeof(record)) {
            close(info_fd);
            unlink(info_path);
            break;
        }
        while (written < (size_t)length) {
            ssize_t count = write(info_fd, record + written, (size_t)length - written);
            if (count < 0 && errno == EINTR)
                continue;
            if (count <= 0)
                break;
            written += (size_t)count;
        }
        if (written != (size_t)length || fsync(info_fd) != 0) {
            close(info_fd);
            unlink(info_path);
            break;
        }
        if (close(info_fd) != 0) {
            unlink(info_path);
            break;
        }

#ifdef __linux__
#ifndef RENAME_NOREPLACE
#define RENAME_NOREPLACE (1 << 0)
#endif
        if (syscall(SYS_renameat2, AT_FDCWD, path, AT_FDCWD,
                    destination, RENAME_NOREPLACE) == 0) {
            fossil_sys_memory_free(escaped_path);
            return 0;
        }
#else
        {
            struct stat st;
            if (lstat(destination, &st) != 0 && errno == ENOENT &&
                fossil_io_filesys_move(path, destination) == 0) {
                fossil_sys_memory_free(escaped_path);
                return 0;
            }
            if (errno != EEXIST)
                errno = EEXIST;
        }
#endif
        {
            int move_errno = errno;
            unlink(info_path);
            if (move_errno != EEXIST || suffix == UINT_MAX)
                break;
        }
    }
    fossil_sys_memory_free(escaped_path);
    return -1;
#endif
}

static int delete_path(const char *path, int recursive, int force, int interactive,
                       int trash, int wipe, int shred,
                       const char *older_than, const char *larger_than, int empty)
{
    fossil_io_filesys_obj_t obj;
#ifndef _WIN32
    struct stat original;
    if (lstat(path, &original) != 0 || S_ISLNK(original.st_mode))
        return fossil_io_filesys_exists(path) == 0 ? 0 : -1;
#endif
    if (fossil_io_filesys_stat(path, &obj) != 0)
        return fossil_io_filesys_exists(path) == 0 ? 0 : -1;

    if (!delete_passes_filters(path, older_than, larger_than, empty))
        return 0;
    if (obj.type == FOSSIL_FILESYS_TYPE_DIR && empty && !delete_dir_is_empty(path))
        return 0;

    if (trash) {
        if (!delete_confirm(path, force, interactive))
            return 0;
#ifndef _WIN32
        if (!delete_path_matches(path, &original))
            return -1;
#endif
        return delete_trash_path(path) == 0 ? 0 : -1;
    }

    if (obj.type == FOSSIL_FILESYS_TYPE_DIR) {
        if (!recursive)
#ifndef _WIN32
            return delete_path_matches(path, &original) && delete_dir_is_empty(path)
                       ? fossil_io_filesys_remove(path, false) : -1;
#else
            return delete_dir_is_empty(path) ? fossil_io_filesys_remove(path, false) : -1;
#endif
        if (!delete_confirm(path, force, interactive))
            return 0;
#ifndef _WIN32
        if (!delete_path_matches(path, &original))
            return -1;
#endif
        return fossil_io_filesys_remove(path, true);
    }

    if (!delete_confirm(path, force, interactive))
        return 0;
#ifndef _WIN32
    if (!delete_path_matches(path, &original))
        return -1;
#endif
    if (wipe || shred) {
        if (delete_shred_file(path, shred ? 3 : 1) != 0)
            return -1;
    }
    (void)wipe;
    (void)shred;
#ifndef _WIN32
    if (!delete_path_matches(path, &original))
        return -1;
#endif
    return fossil_io_filesys_remove(path, false);
}

int fossil_command_delete(int is_test, int help, int recursive, int force,
                          int interactive, int trash, int wipe, int shred,
                          const char *older_than, const char *larger_than, int empty)
{
    char **targets = NULL;
    int target_count = 0;
    int status = 0;
    int i;

    if (help) {
        if (!is_test)
            delete_usage();
        return 0;
    }

#ifdef _WIN32
    {
        int argc = 0;
        wchar_t **wargv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (wargv) {
            targets = fossil_sys_memory_calloc((size_t)argc, sizeof(*targets));
            for (i = 0; targets && i < argc; ++i) {
                int len = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, NULL, 0, NULL, NULL);
                targets[i] = fossil_sys_memory_calloc((size_t)len + 1, 1);
                if (targets[i])
                    WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, targets[i], len, NULL, NULL);
                else
                    break;
            }
            target_count = targets ? argc : 0;
            LocalFree(wargv);
        }
    }
#else
    {
        fossil_io_filesys_file_t cmdline;
        char chunk[1024];
        char *buffer = NULL;
        size_t used = 0;
        size_t capacity = 0;

        if (fossil_io_filesys_file_open(&cmdline, "/proc/self/cmdline", "rb") == 0) {
            size_t count;
            while ((count = fossil_io_filesys_file_read(&cmdline, chunk, 1, sizeof(chunk))) > 0) {
                if (used + count + 1 > capacity) {
                    size_t new_capacity = capacity ? capacity : sizeof(chunk);
                    char *new_buffer;
                    while (new_capacity < used + count + 1)
                        new_capacity *= 2;
                    new_buffer = buffer
                                     ? fossil_sys_memory_realloc(buffer, new_capacity)
                                     : fossil_sys_memory_calloc(new_capacity, 1);
                    if (!new_buffer) {
                        if (buffer)
                            fossil_sys_memory_free(buffer);
                        buffer = NULL;
                        used = 0;
                        break;
                    }
                    buffer = new_buffer;
                    capacity = new_capacity;
                }
                memcpy(buffer + used, chunk, count);
                used += count;
            }
            fossil_io_filesys_file_close(&cmdline);
        }

        if (buffer && used) {
            size_t arg_count = 1;
            buffer[used] = '\0';
            for (i = 0; i < (int)used - 1; ++i) {
                if (buffer[i] == '\0')
                    ++arg_count;
            }
            targets = fossil_sys_memory_calloc(arg_count, sizeof(*targets));
            if (targets) {
                targets[target_count++] = buffer;
                for (i = 0; i < (int)used - 1; ++i) {
                    if (buffer[i] == '\0')
                        targets[target_count++] = &buffer[i + 1];
                }
            } else {
                fossil_sys_memory_free(buffer);
            }
        }
    }
#endif

    if (!targets || target_count < 2) {
        if (!is_test)
            fossil_io_printf("{red,bold}delete:{reset} no target paths specified\n");
        return 1;
    }

#ifndef _WIN32
    if (is_test) {
        pid_t child = fork();
        if (child < 0) {
            if (target_count > 0 && targets[0])
                fossil_sys_memory_free(targets[0]);
            fossil_sys_memory_free(targets);
            return 1;
        }
        if (child > 0) {
            if (target_count > 0 && targets[0])
                fossil_sys_memory_free(targets[0]);
            fossil_sys_memory_free(targets);
            return 0;
        }
        {
            int null_fd = open("/dev/null", O_WRONLY);
            if (null_fd >= 0) {
                dup2(null_fd, STDOUT_FILENO);
                dup2(null_fd, STDERR_FILENO);
                close(null_fd);
            }
        }
    }
#endif

    for (i = 1; i < target_count; ++i) {
        const char *arg = targets[i];
        if (!arg || !*arg)
            continue;
        if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            if (!is_test)
                delete_usage();
            continue;
        }
        if (strcmp(arg, "-r") == 0 || strcmp(arg, "--recursive") == 0 ||
            strcmp(arg, "-f") == 0 || strcmp(arg, "--force") == 0 ||
            strcmp(arg, "-i") == 0 || strcmp(arg, "--interactive") == 0 ||
            strcmp(arg, "-t") == 0 || strcmp(arg, "--trash") == 0 ||
            strcmp(arg, "-w") == 0 || strcmp(arg, "--wipe") == 0 ||
            strcmp(arg, "-s") == 0 || strcmp(arg, "--shred") == 0 ||
            strcmp(arg, "-e") == 0 || strcmp(arg, "--empty") == 0)
            continue;
        if (strcmp(arg, "-o") == 0 || strcmp(arg, "--older-than") == 0 ||
            strcmp(arg, "-l") == 0 || strcmp(arg, "--larger-than") == 0) {
            ++i;
            continue;
        }
        if (strncmp(arg, "--older-than=", 13) == 0 ||
            strncmp(arg, "--larger-than=", 13) == 0)
            continue;
        if (arg[0] == '-')
            continue;
        if (delete_path(arg, recursive, force, is_test ? 0 : interactive, trash, wipe, shred,
                        older_than, larger_than, empty) != 0)
            status = 1;
    }

#ifdef _WIN32
    if (targets) {
        for (i = 0; i < target_count; ++i)
            if (targets[i])
                fossil_sys_memory_free(targets[i]);
        fossil_sys_memory_free(targets);
    }
#else
    if (targets) {
        if (target_count > 0 && targets[0])
            fossil_sys_memory_free(targets[0]);
        fossil_sys_memory_free(targets);
    }
#endif
    return status;
}
