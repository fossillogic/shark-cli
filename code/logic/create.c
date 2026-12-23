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
#include "fossil/code/create.h"
#include <errno.h>

static void fossil_create_subhelp_output(int is_test)
{
    if (is_test)
        return;

    fossil_io_printf("{blue,bold}Usage:{reset} fossil create [options] <path>\n");
    fossil_io_printf("  {cyan}-h, --help{reset}       Show this help message\n");
    fossil_io_printf("  {cyan}-p, --parents{reset}    Create missing parent directories\n");
    fossil_io_printf("  {cyan}-T, --type TYPE{reset}  Object type: file or directory\n");
    fossil_io_printf("  {cyan}-m, --mode MODE{reset}  Permissions (for example, 755 or 0755)\n");
}

static int fossil_create_sublogic_parse_mode(const char *text, unsigned int *mode)
{
    char *end = NULL;
    unsigned long value;

    if (text == NULL || *text == '\0' || mode == NULL)
        return -1;

    errno = 0;
    value = strtoul(text, &end, 8);
    if (errno != 0 || end == text || *end != '\0' || value > 07777UL)
        return -1;

    *mode = (unsigned int)value;
    return 0;
}

static int fossil_create_internal_impl(int is_test, int help, int parents,
                                       const char *type, const char *mode)
{
    const char *path = type;
    int is_directory = 0;
    unsigned int permissions = 0;
    int has_permissions = fossil_create_sublogic_parse_mode(mode, &permissions) == 0;

    if (help) {
        fossil_create_subhelp_output(is_test);
        return 0;
    }

    if (type != NULL &&
        (fossil_io_cstring_equals(type, "dir") ||
         fossil_io_cstring_equals(type, "directory"))) {
        is_directory = 1;
    } else if (type != NULL &&
               (fossil_io_cstring_equals(type, "file") ||
                fossil_io_cstring_equals(type, "regular"))) {
        is_directory = 0;
    }

    if (mode != NULL && *mode != '\0' && !has_permissions)
        path = mode;

    if (path == NULL || *path == '\0') {
        fossil_io_printf("{red}fossil create: missing path{reset}\n");
        return -1;
    }

    if (is_directory) {
        int exists = fossil_io_filesys_dir_exists(path);
        if (exists != 1 && fossil_io_filesys_dir_create(path, parents) != 0) {
            fossil_io_printf("{red}fossil create: cannot create directory '%s'{reset}\n",
                             path);
            return -1;
        }
    } else {
        fossil_io_filesys_file_t file;
        if (fossil_io_filesys_file_open(&file, path, "ab") != 0) {
            fossil_io_printf("{red}fossil create: cannot create file '%s'{reset}\n",
                             path);
            return -1;
        }
        if (fossil_io_filesys_file_close(&file) != 0) {
            fossil_io_printf("{red}fossil create: cannot close file '%s'{reset}\n",
                             path);
            return -1;
        }
    }

    if (has_permissions) {
        fossil_io_filesys_perms_t perms;
        int result;

        perms.read = (permissions & 0444U) != 0;
        perms.write = (permissions & 0222U) != 0;
        perms.execute = (permissions & 0111U) != 0;
        result = is_directory
                     ? fossil_io_filesys_dir_set_perms(path, perms)
                     : fossil_io_filesys_file_set_perms(path, perms);
        if (result != 0) {
            fossil_io_printf("{red}fossil create: cannot set permissions on '%s'{reset}\n",
                             path);
            return -1;
        }
    }

    return 0;
}

int fossil_command_create(int is_test, int help, int parents,
                          const char *type, const char *mode)
{
    return fossil_create_internal_impl(is_test, help, parents, type, mode);
}
