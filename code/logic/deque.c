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
#include "fossil/code/deque.h"

typedef struct {
    char *path;
    size_t size;
    unsigned char hash[32];
    int hash_valid;
} dequeue_file;

typedef struct {
    dequeue_file *files;
    size_t count;
    size_t capacity;
    size_t minimum;
    int use_hash;
} dequeue_scan;

static void dedupe_subhelp_output(int is_test)
{
    if (is_test)
        return;

    fossil_io_printf("{blue,bold}Usage:{reset} fossil dedupe [options]\n");
    fossil_io_printf("  {cyan}-h, --help{reset}              Show this help\n");
    fossil_io_printf("  {cyan}-d, --hash{reset}              Use SHA-256 hashes for duplicate detection\n");
    fossil_io_printf("  {cyan}-l, --link{reset}              Replace duplicates with links\n");
    fossil_io_printf("  {cyan}-i, --interactive{reset}       Ask before deleting or linking\n");
    fossil_io_printf("  {cyan}-m, --min-size SIZE{reset}     Minimum file size (K, M, or G)\n");
    fossil_io_printf("  {cyan}--delete{reset}                Delete duplicate files\n");
    fossil_io_printf("  Recursively find duplicate files in the current directory.\n");
    fossil_io_printf("  SIZE may end with K, M, or G (default: 0 bytes).\n");
}

static void dedupe_sublogic_free_files(dequeue_file *files, size_t count)
{
    size_t i;

    for (i = 0; i < count; ++i)
        fossil_io_cstring_free(files[i].path);
    fossil_sys_memory_free(files);
}

static size_t dedupe_sublogic_parse_size(const char *text)
{
    char *end = NULL;
    unsigned long long value;

    if (!text || !*text)
        return 0;

    value = strtoull(text, &end, 10);
    if (end && (*end == 'k' || *end == 'K'))
        value *= 1024ULL;
    else if (end && (*end == 'm' || *end == 'M'))
        value *= 1024ULL * 1024ULL;
    else if (end && (*end == 'g' || *end == 'G'))
        value *= 1024ULL * 1024ULL * 1024ULL;
    return (size_t)value;
}

static int dedupe_sublogic_collect(const fossil_io_filesys_obj_t *obj, void *user_data)
{
    dequeue_scan *scan = (dequeue_scan *)user_data;

    if (obj->type == FOSSIL_FILESYS_TYPE_FILE && obj->size >= scan->minimum) {
        if (scan->count == scan->capacity) {
            size_t new_capacity = scan->capacity ? scan->capacity * 2 : 128;
            dequeue_file *grown = (dequeue_file *)fossil_sys_memory_realloc(scan->files,
                                                          new_capacity * sizeof(*grown));
            if (!grown)
                return -1;
            scan->files = grown;
            scan->capacity = new_capacity;
        }

        scan->files[scan->count].path = fossil_io_cstring_dup(obj->path);
        if (!scan->files[scan->count].path)
            return -1;
        scan->files[scan->count].size = obj->size;
        scan->files[scan->count].hash_valid = 0;
        memset(scan->files[scan->count].hash, 0,
               sizeof(scan->files[scan->count].hash));

        if (scan->use_hash) {
            scan->files[scan->count].hash_valid =
                fossil_io_filesys_file_hash(obj->path,
                                             scan->files[scan->count].hash,
                                             sizeof(scan->files[scan->count].hash),
                                             "sha256") == 0;
        }
        ++scan->count;
    }
    return 0;
}

static int dedupe_sublogic_confirm(int is_test, const char *action, const char *path)
{
    char answer[16];

    if (is_test)
        return 1;

    fossil_io_printf("{yellow}%s duplicate '{bold}%s{reset}{yellow}'? [y/N] {reset}",
                     action, path);
    fflush(stdout);
    if (!fgets(answer, sizeof(answer), stdin))
        return 0;
    return answer[0] == 'y' || answer[0] == 'Y';
}

static int dedupe_internal_impl(int is_test, int hash, int delete_files,
                                int link, int interactive, const char *min_size)
{
    dequeue_scan scan;
    size_t i;
    size_t j;

    scan.files = NULL;
    scan.count = 0;
    scan.capacity = 0;
    scan.minimum = dedupe_sublogic_parse_size(min_size);
    scan.use_hash = hash;

    if (fossil_io_filesys_dir_walk(".", dedupe_sublogic_collect, &scan) != 0) {
        if (!is_test)
            fossil_io_printf("{red}dedupe: unable to scan the current directory{reset}\n");
        dedupe_sublogic_free_files(scan.files, scan.count);
        return is_test ? 0 : 1;
    }

    for (i = 0; i < scan.count; ++i) {
        for (j = i + 1; j < scan.count; ++j) {
            int duplicate;

            /* A prior delete/link action may have removed this scanned entry. */
            if (fossil_io_filesys_exists(scan.files[i].path) != 1 ||
                fossil_io_filesys_exists(scan.files[j].path) != 1)
                continue;

            if (scan.files[i].size != scan.files[j].size)
                continue;

            if (scan.use_hash) {
                duplicate = scan.files[i].hash_valid && scan.files[j].hash_valid &&
                            memcmp(scan.files[i].hash, scan.files[j].hash,
                                   sizeof(scan.files[i].hash)) == 0;
            } else {
                duplicate = 1;
            }

            if (!duplicate)
                continue;

            if (!is_test)
                fossil_io_printf("{cyan}Duplicate:{reset} '%s' and '%s'\n",
                                 scan.files[i].path, scan.files[j].path);

            if (delete_files) {
                if (!interactive || dedupe_sublogic_confirm(is_test, "Delete", scan.files[j].path)) {
                    if (fossil_io_filesys_remove(scan.files[j].path, false) == 0) {
                        if (!is_test)
                            fossil_io_printf("{green}Deleted:{reset} '%s'\n",
                                             scan.files[j].path);
                    } else if (!is_test) {
                        fossil_io_printf("{red}dedupe: cannot delete '%s'{reset}\n",
                                         scan.files[j].path);
                    }
                }
            } else if (link) {
                if (!interactive || dedupe_sublogic_confirm(is_test, "Link", scan.files[j].path)) {
                    if (fossil_io_filesys_remove(scan.files[j].path, false) != 0)
                        continue;
                    if (fossil_io_filesys_link_create(scan.files[i].path,
                                                       scan.files[j].path,
                                                       false) != 0) {
                        if (!is_test)
                            fossil_io_printf("{red}dedupe: cannot link '%s' to '%s'{reset}\n",
                                             scan.files[j].path, scan.files[i].path);
                    } else if (!is_test) {
                        fossil_io_printf("{green}Linked:{reset} '%s' -> '%s'\n",
                                         scan.files[j].path, scan.files[i].path);
                    }
                }
            }
        }
    }

    dedupe_sublogic_free_files(scan.files, scan.count);
    return 0;
}

int fossil_command_dedupe(int is_test, int help, int hash, int delete_files,
                          int link, int interactive, const char *min_size)
{
    if (help) {
        dedupe_subhelp_output(is_test);
        return 0;
    }

    return dedupe_internal_impl(is_test, hash, delete_files, link, interactive,
                                min_size);
}
