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
#include "fossil/code/archive.h"
#include "fossil/fi/widget.h"

#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#else
#include <windows.h>
#endif

static void archive_subhelp_output(int is_test) {
    if (is_test)
        return;

    fossil_io_printf("{blue,bold}Usage:{reset} shark archive [options]\n");
    fossil_io_printf("  {cyan}-h, --help{reset}             Show this help\n");
    fossil_io_printf("  {cyan}-c, --create{reset}           Create an archive\n");
    fossil_io_printf("  {cyan}-x, --extract{reset}          Extract an archive\n");
    fossil_io_printf("  {cyan}-l, --list{reset}             List archive entries\n");
    fossil_io_printf("  {cyan}-f, --file <name>{reset}      Archive file name\n");
    fossil_io_printf("  {cyan}-p, --progress{reset}         Report progress\n");
    fossil_io_printf("  {cyan}-C, --compress <level>{reset} Compression level (1-9)\n");
    fossil_io_printf("  {cyan}-X, --exclude <path>{reset}   Exclude a matching path\n");
}

static void archive_sublogic_normalize_path(char *path) {
    char *cursor = path;

    while (*cursor) {
#ifdef _WIN32
        if (*cursor == '/')
            *cursor = FOSSIL_FILESYS_PATHSEP;
#else
        if (*cursor == '\\')
            *cursor = FOSSIL_FILESYS_PATHSEP;
#endif
        ++cursor;
    }
}

static fossil_io_archive_type_t archive_sublogic_type_from_path(const char *path) {
    fossil_io_archive_type_t detected = fossil_io_archive_get_type(path);
    if (detected != FOSSIL_IO_ARCHIVE_UNKNOWN)
        return detected;

    if (fossil_io_cstring_case_ends_with(path, ".tar.gz") ||
        fossil_io_cstring_case_ends_with(path, ".tgz")) return FOSSIL_IO_ARCHIVE_TARGZ;
    if (fossil_io_cstring_case_ends_with(path, ".tar.bz2") ||
        fossil_io_cstring_case_ends_with(path, ".tbz2")) return FOSSIL_IO_ARCHIVE_TARBZ2;
    if (fossil_io_cstring_case_ends_with(path, ".tar.xz") ||
        fossil_io_cstring_case_ends_with(path, ".txz")) return FOSSIL_IO_ARCHIVE_TARXZ;
    if (fossil_io_cstring_case_ends_with(path, ".tar.lz4")) return FOSSIL_IO_ARCHIVE_TARLZ4;
    if (fossil_io_cstring_case_ends_with(path, ".tar.zst") ||
        fossil_io_cstring_case_ends_with(path, ".tzst")) return FOSSIL_IO_ARCHIVE_TARZST;
    if (fossil_io_cstring_case_ends_with(path, ".zip")) return FOSSIL_IO_ARCHIVE_ZIP;
    if (fossil_io_cstring_case_ends_with(path, ".tar")) return FOSSIL_IO_ARCHIVE_TAR;
    if (fossil_io_cstring_case_ends_with(path, ".rar")) return FOSSIL_IO_ARCHIVE_RAR;
    if (fossil_io_cstring_case_ends_with(path, ".7z")) return FOSSIL_IO_ARCHIVE_7Z;
    if (fossil_io_cstring_case_ends_with(path, ".cab")) return FOSSIL_IO_ARCHIVE_CAB;
    if (fossil_io_cstring_case_ends_with(path, ".ace")) return FOSSIL_IO_ARCHIVE_ACE;
    if (fossil_io_cstring_case_ends_with(path, ".iso")) return FOSSIL_IO_ARCHIVE_ISO;
    if (fossil_io_cstring_case_ends_with(path, ".bz2")) return FOSSIL_IO_ARCHIVE_BZ2;
    if (fossil_io_cstring_case_ends_with(path, ".gz")) return FOSSIL_IO_ARCHIVE_GZ;
    if (fossil_io_cstring_case_ends_with(path, ".xz")) return FOSSIL_IO_ARCHIVE_XZ;
    if (fossil_io_cstring_case_ends_with(path, ".lz4")) return FOSSIL_IO_ARCHIVE_LZ4;
    if (fossil_io_cstring_case_ends_with(path, ".zst")) return FOSSIL_IO_ARCHIVE_ZSTD;
    return FOSSIL_IO_ARCHIVE_TAR;
}

static fossil_io_archive_compression_t archive_sublogic_compression_level(const char *compress) {
    int level;

    if (!compress || !*compress)
        return FOSSIL_IO_COMPRESSION_NORMAL;
    if (fossil_io_cstring_iequals(compress, "gzip"))
        return FOSSIL_IO_COMPRESSION_NORMAL;
    level = compress[0] - '0';
    if (level <= 2)
        return FOSSIL_IO_COMPRESSION_FASTEST;
    if (level <= 5)
        return FOSSIL_IO_COMPRESSION_FAST;
    if (level <= 8)
        return FOSSIL_IO_COMPRESSION_NORMAL;
    return FOSSIL_IO_COMPRESSION_MAXIMUM;
}

static int archive_internal_impl(int is_test, int help, int create, int extract,
                                 int list, const char *file, int progress,
                                 const char *compress, const char *exclude) {
    char archive_path[FOSSIL_FILESYS_MAX_PATH];

    if (help) {
        archive_subhelp_output(is_test);
        return 0;
    }

    if (is_test && !create && !extract && !list && !file && !progress &&
        !compress && !exclude)
        return 0;

    if (!file || !*file) {
        fossil_io_fprintf(FOSSIL_STDERR, "archive: an archive file name is required (-f/--file)\n");
        return 1;
    }

    if ((create + extract + list) != 1) {
        fossil_io_fprintf(FOSSIL_STDERR, "archive: select exactly one action: create, extract, or list\n");
        return 1;
    }

    if (fossil_io_cstring_length_safe(file, sizeof(archive_path)) >= sizeof(archive_path)) {
        fossil_io_fprintf(FOSSIL_STDERR, "archive: archive file name is too long\n");
        return 1;
    }
    memcpy(archive_path, file, fossil_io_cstring_length(file) + 1);
    archive_sublogic_normalize_path(archive_path);

    if (compress && *compress) {
        if (!fossil_io_cstring_iequals(compress, "gzip") &&
            (compress[0] < '1' || compress[0] > '9' || compress[1] != '\0')) {
            fossil_io_fprintf(FOSSIL_STDERR, "archive: compression level must be between 1 and 9\n");
            return 1;
        }
    }

    if (list) {
        fossil_io_archive_t *archive;
        fossil_io_archive_type_t type = archive_sublogic_type_from_path(archive_path);

        if (progress)
            fossil_fi_widget_show_progress(0);
        archive = fossil_io_archive_open(archive_path, type, FOSSIL_IO_ARCHIVE_READ,
                                         FOSSIL_IO_COMPRESSION_NONE);
        if (!archive) {
            fossil_io_fprintf(FOSSIL_STDERR, "archive: unable to open archive\n");
            return 1;
        }
        fossil_io_archive_print(archive);
        fossil_io_archive_close(archive);
        if (progress)
            fossil_fi_widget_show_progress(100);
        return 0;
    }

    if (extract) {
        /* This wrapper has no API to inspect and validate every member path
         * before extraction. Fail closed rather than risk path traversal. */
        fossil_io_fprintf(FOSSIL_STDERR,
                          "archive: extraction is disabled because member paths cannot be validated safely\n");
        return 1;
    }

    {
        fossil_io_archive_t *archive;
        fossil_io_archive_type_t type = archive_sublogic_type_from_path(archive_path);

        if (progress)
            fossil_fi_widget_show_progress(0);
        archive = fossil_io_archive_create(archive_path, type,
                                           archive_sublogic_compression_level(compress));
        if (!archive) {
            fossil_io_fprintf(FOSSIL_STDERR, "archive: unable to create archive\n");
            return 1;
        }

        if (!fossil_io_archive_add_directory(archive, ".", "")) {
            fossil_io_archive_close(archive);
            fossil_io_fprintf(FOSSIL_STDERR, "archive: failed to add directory contents\n");
            return 1;
        }

        if (exclude && *exclude) {
            char exclude_path[FOSSIL_FILESYS_MAX_PATH];
            if (fossil_io_cstring_length_safe(exclude, sizeof(exclude_path)) >= sizeof(exclude_path)) {
                fossil_io_archive_close(archive);
                fossil_io_fprintf(FOSSIL_STDERR, "archive: exclude path is too long\n");
                return 1;
            }
            memcpy(exclude_path, exclude, fossil_io_cstring_length(exclude) + 1);
            archive_sublogic_normalize_path(exclude_path);
            fossil_io_archive_remove(archive, exclude_path);
        }

        fossil_io_archive_close(archive);
        if (progress)
            fossil_fi_widget_show_progress(100);
        return 0;
    }
}

int fossil_command_archive(int is_test, int help, int create, int extract,
                           int list, const char *file, int progress, const char *compress,
                           const char *exclude) {
    return archive_internal_impl(is_test, help, create, extract, list, file,
                                 progress, compress, exclude);
}
