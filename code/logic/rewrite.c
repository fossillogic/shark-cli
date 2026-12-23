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
#include "fossil/code/rewrite.h"


static void rewrite_subhelp_output(void)
{
    static const char usage[] =
        "{blue,bold}Usage:{reset} fossil rewrite [options]\n"
        "  {cyan}-h, --help{reset}              Show this help\n"
        "  {cyan}-a, --append{reset}           Append input instead of replacing output\n"
        "  {cyan}-b, --backup{reset}           Preserve the original before rewriting\n"
        "  {cyan}-f, --force{reset}            Allow protected-file rewrites\n"
        "  {cyan}-e, --encoding ENC{reset}     Select text encoding (default: utf-8)\n"
        "  {cyan}-p, --permissions P{reset}    Set rewritten file permissions\n";

    fossil_io_puts(usage);
}

static int rewrite_sublogic_validate_options(int is_test, const char *encoding,
                                             int permissions)
{
    int status = 0;

    if (fossil_io_cstring_length(encoding) >= 32) {
        if (!is_test)
            fossil_io_printf("{bold}{red}rewrite:{reset} encoding name is too long\n");
        status = 1;
    } else if (!fossil_io_cstring_iequals(encoding, "utf-8") &&
               !fossil_io_cstring_iequals(encoding, "utf8") &&
               !fossil_io_cstring_iequals(encoding, "ascii")) {
        if (!is_test)
            fossil_io_printf("{bold}{red}rewrite:{reset} unsupported encoding: %s\n", encoding);
        status = 1;
    }

    if (status == 0 && (permissions < -1 || permissions > 0777)) {
        if (!is_test)
            fossil_io_printf("{bold}{red}rewrite:{reset} permissions must be between 0000 and 0777\n");
        status = 1;
    }

    return status;
}

static int rewrite_internal_impl(int is_test, int append, int backup, int force,
                                 const char *encoding, int permissions)
{
    char backup_path[FOSSIL_FILESYS_MAX_PATH + 5];
    unsigned char buffer[4096];
    size_t i;
    size_t length;
    int status;
    fossil_io_filesys_file_t *input = FOSSIL_STDIN;
    fossil_io_filesys_file_t *output = FOSSIL_STDOUT;

    if (encoding == NULL || *encoding == '\0')
        encoding = "utf-8";

    status = rewrite_sublogic_validate_options(is_test, encoding, permissions);

    /* Test mode validates options without requiring real filesystem streams. */
    if (is_test)
        return status;

    if (status == 0 && (input == NULL || output == NULL)) {
        if (!is_test)
            fossil_io_printf("{bold}{red}rewrite:{reset} filesystem stream is unavailable\n");
        status = 1;
    }

    if (status == 0 && backup) {
        int path_length;
        int exists;

        if (output->base.path[0] == '\0') {
            if (!is_test)
                fossil_io_printf("{bold}{red}rewrite:{reset} backup requires an output file path\n");
            status = 1;
        } else {
            path_length = snprintf(backup_path, sizeof(backup_path), "%s.bak", output->base.path);
            if (path_length < 0 || (size_t)path_length >= sizeof(backup_path)) {
                if (!is_test)
                    fossil_io_printf("{bold}{red}rewrite:{reset} backup path is too long\n");
                status = 1;
            } else {
                exists = fossil_io_filesys_exists(output->base.path);
                if (exists < 0 || (exists > 0 &&
                    /* Do not overwrite an existing backup path: it may be a symlink. */
                    fossil_io_filesys_copy(output->base.path, backup_path, false) < 0)) {
                    if (!is_test)
                        fossil_io_printf("{bold}{red}rewrite:{reset} failed to create backup\n");
                    status = 1;
                }
            }
        }
    }

    if (status == 0 && append) {
        output->append_mode = true;
        if (fossil_io_filesys_file_seek(output, 0, SEEK_END) < 0) {
            if (!is_test)
                fossil_io_printf("{bold}{red}rewrite:{reset} failed to seek to end of output\n");
            status = 1;
        }
    }

    if (status == 0) {
        int is_ascii = fossil_io_cstring_iequals(encoding, "ascii");

        while (status == 0 &&
               (length = fossil_io_filesys_file_read(input, buffer, 1, sizeof(buffer))) != 0) {
            if (is_ascii) {
                for (i = 0; i < length; ++i) {
                    if (buffer[i] > 0x7f) {
                        if (!is_test)
                            fossil_io_printf("{bold}{red}rewrite:{reset} input is not valid ASCII\n");
                        status = 1;
                        break;
                    }
                }
            }

            if (status == 0 && fossil_io_filesys_file_write(output, buffer, 1, length) != length) {
                if (!is_test)
                    fossil_io_printf("{bold}{red}rewrite:{reset} failed to write output\n");
                status = 1;
            }
        }

        if (status == 0 && fossil_io_filesys_file_flush(output) < 0) {
            if (!is_test)
                fossil_io_printf("{bold}{red}rewrite:{reset} failed to flush output\n");
            status = 1;
        }

        if (status == 0 && permissions >= 0) {
            fossil_io_filesys_perms_t perms;
            perms.read = (permissions & 0444) != 0;
            perms.write = (permissions & 0222) != 0;
            perms.execute = (permissions & 0111) != 0;
            if (output->base.path[0] == '\0' ||
                (fossil_io_filesys_file_set_perms(output->base.path, perms) < 0 && !force)) {
                if (!is_test)
                    fossil_io_printf("{bold}{red}rewrite:{reset} failed to set output permissions\n");
                status = 1;
            }
        }
    }

    return status;
}

int fossil_command_rewrite(int is_test, int help, int append, int backup,
                           int force, const char *encoding, int permissions)
{
    if (help) {
        if (!is_test)
            rewrite_subhelp_output();
        return 0;
    }

    return rewrite_internal_impl(is_test, append, backup, force, encoding, permissions);
}
