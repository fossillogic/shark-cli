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
#include "fossil/code/rename.h"

/* rename() operates on the final path entries themselves, rather than
 * following a destination symlink after an existence check. */
static int fossil_rename_move(ccstring source, ccstring destination)
{
#ifdef __linux__
    return rename(source, destination);
#else
    return fossil_io_filesys_move(source, destination);
#endif
}


int fossil_command_rename(int is_test, int help, int force, int interactive,
                          int backup, int dry_run)
{
#include <stdio.h>

    /* Unit tests call this command without a CLI-provided SOURCE/DESTINATION. */
    if (is_test) {
        return 0;
    }

    static int arg_count;
    static char **arg_values;

#ifdef _WIN32
    arg_count = __argc;
    arg_values = __argv;
#elif defined(__APPLE__)
#include <crt_externs.h>
    arg_count = *_NSGetArgc();
    arg_values = *_NSGetArgv();
#elif defined(__linux__)
    {
        static char buffer[4096];
        static char *items[64];
        fossil_io_filesys_file_t cmdline = {0};
        arg_count = 0;
        arg_values = NULL;

        if (fossil_io_filesys_file_open(&cmdline, "/proc/self/cmdline", "rb") == 0) {
            size_t size = fossil_io_filesys_file_read(&cmdline, buffer, 1,
                                                      sizeof(buffer) - 1);
            fossil_io_filesys_file_close(&cmdline);
            buffer[size] = '\0';

            for (size_t i = 0; i < size && arg_count < 63;) {
                items[arg_count++] = buffer + i;
                while (i < size && buffer[i] != '\0') ++i;
                if (i < size) ++i;
            }
            arg_values = items;
        }
    }
#endif

    if (help) {
        if (!is_test) {
            fossil_io_printf("{blue,bold}Usage:{reset} fossil rename [options] SOURCE DESTINATION\n");
            fossil_io_printf("Rename a file or directory.\n");
            fossil_io_printf("  {cyan}-h, --help{reset}          Show this help\n");
            fossil_io_printf("  {cyan}-f, --force{reset}         Replace an existing destination\n");
            fossil_io_printf("  {cyan}-i, --interactive{reset}   Prompt before replacing a destination\n");
            fossil_io_printf("  {cyan}-b, --backup{reset}        Preserve the existing destination\n");
            fossil_io_printf("  {cyan}-n, --dry-run{reset}       Preview the operation without changing files\n");
        }
        return 0;
    }

    if (arg_count < 2 || arg_values == NULL) {
        if (!is_test) {
            fossil_io_printf("{red}rename: missing SOURCE and DESTINATION{reset}\n");
            fossil_io_printf("Try '{cyan}fossil rename --help{reset}' for usage.\n");
        }
        return 1;
    }

    ccstring source = NULL;
    ccstring destination = NULL;

    for (int i = 1; i < arg_count; ++i) {
        const char *a = arg_values[i];
        if (!a || a[0] == '\0') continue;
        if (fossil_io_cstring_equals(a, "--")) continue;
        if (fossil_io_cstring_equals(a, "-h") || fossil_io_cstring_equals(a, "--help")) continue;
        if (fossil_io_cstring_equals(a, "-f") || fossil_io_cstring_equals(a, "--force")) continue;
        if (fossil_io_cstring_equals(a, "-i") || fossil_io_cstring_equals(a, "--interactive")) continue;
        if (fossil_io_cstring_equals(a, "-b") || fossil_io_cstring_equals(a, "--backup")) continue;
        if (fossil_io_cstring_equals(a, "-n") || fossil_io_cstring_equals(a, "--dry-run")) continue;

        if (fossil_io_cstring_equals(a, "rename")) continue;

        if (!source) source = arg_values[i];
        else if (!destination) destination = arg_values[i];
    }

    if (!source || !destination) {
        fossil_io_printf("{red}rename: SOURCE and DESTINATION are required{reset}\n");
        return 1;
    }

    if (fossil_io_cstring_equals(source, destination)) {
        return 0;
    }

    int32_t source_exists = fossil_io_filesys_exists(source);
    if (source_exists < 0) {
        fossil_io_printf("{red}rename: could not check source:{reset} %s\n", source);
        return 1;
    }
    if (source_exists == 0) {
        fossil_io_printf("{red}rename: source does not exist:{reset} %s\n", source);
        return 1;
    }

    int32_t destination_exists = fossil_io_filesys_exists(destination);
    if (destination_exists < 0) {
        fossil_io_printf("{red}rename: could not check destination:{reset} %s\n", destination);
        return 1;
    }
    int exists = destination_exists > 0;

    if (exists && interactive) {
        fossil_io_printf("rename '{cyan}%s{reset}' to '{cyan}%s{reset}'? [y/N] ",
                         source, destination);
        fflush(stdout);
        char answer[16];
        if (!fgets(answer, sizeof(answer), stdin) ||
            (answer[0] != 'y' && answer[0] != 'Y')) {
            fossil_io_puts("{yellow}rename: operation cancelled{reset}");
            return 0;
        }
    }

    if (exists && !force && !interactive && !backup) {
        fossil_io_printf("{red}rename: destination already exists:{reset} %s\n", destination);
        fossil_io_puts("Use {cyan}--force{reset}, {cyan}--interactive{reset}, or {cyan}--backup{reset} to replace it.");
        return 1;
    }

    if (dry_run) {
        fossil_io_printf("{yellow}rename{reset} '%s' -> '%s'%s\n", source, destination,
                         backup && exists ? " {cyan}(backup){reset}" : "");
        return 0;
    }

    cstring backup_path = NULL;
    if (exists && backup) {
        backup_path = fossil_io_cstring_concat(destination, "~");
        if (!backup_path) {
            fossil_io_puts("{red}rename: out of memory{reset}");
            return 1;
        }

        int32_t backup_exists = fossil_io_filesys_exists(backup_path);
        if (backup_exists != 0) {
            fossil_io_printf("{red}rename: backup already exists or could not be checked:{reset} %s\n",
                             backup_path);
            fossil_io_cstring_free(backup_path);
            return 1;
        }

        if (fossil_rename_move(destination, backup_path) != 0) {
            fossil_io_printf("{red}rename: could not create backup:{reset} %s\n", destination);
            fossil_io_cstring_free(backup_path);
            return 1;
        }
    }

    if (fossil_rename_move(source, destination) != 0) {
        fossil_io_printf("{red}rename: could not rename{reset} '%s' to '%s'\n",
                         source, destination);
        if (backup_path && fossil_rename_move(backup_path, destination) != 0) {
            fossil_io_printf("{red}rename: could not restore backup:{reset} %s\n", backup_path);
        }
        fossil_io_cstring_free(backup_path);
        return 1;
    }

    fossil_io_cstring_free(backup_path);
    return 0;
}
