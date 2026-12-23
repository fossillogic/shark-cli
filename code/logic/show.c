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
#include "fossil/code/show.h"

// helpers up here

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>

#ifdef _WIN32
#define strcasecmp _stricmp
#else
#include <strings.h>
#endif

#define SHOW_MAX_DEPTH 1024

typedef struct {
    char *name;
    char *path;
    long long file_size;
    time_t modified;
    int is_dir;
    int is_link;
} show_entry;

static void show_subhelp_output(void)
{
    fossil_io_printf("{blue,bold}Usage:{reset} fossil show [options]\n");
    fossil_io_printf("  {cyan}-h, --help{reset}              Show this help\n");
    fossil_io_printf("  {cyan}-a, --all{reset}               Include hidden entries\n");
    fossil_io_printf("  {cyan}-l, --long{reset}              Use detailed output\n");
    fossil_io_printf("  {cyan}-r, --recursive{reset}         Traverse subdirectories\n");
    fossil_io_printf("  {cyan}-t, --time{reset}              Sort by modification time\n");
    fossil_io_printf("  {cyan}-m, --match REGEX{reset}       Filter names using a regular expression\n");
    fossil_io_printf("  {cyan}-s, --size SIZE{reset}         Filter size (small, medium, large, or bytes)\n");
    fossil_io_printf("  {cyan}-T, --type TYPE{reset}         Filter by file or dir\n");
    fossil_io_printf("  {cyan}-d, --depth DEPTH{reset}       Limit recursive traversal depth\n");
    fossil_io_printf("  {cyan}--human-readable{reset}        Display human-readable sizes\n");
}

static int show_sublogic_is_hidden(const char *name)
{
    return name[0] == '.';
}

static int show_sublogic_regex_match(const fossil_io_regex_t *regex, const char *text)
{
    fossil_io_regex_match_t *match = NULL;
    int result;

    if (!regex)
        return 1;

    result = fossil_io_regex_match(regex, text, &match);
    fossil_io_regex_match_free(match);
    return result > 0;
}

static char *show_sublogic_join_path(const char *a, const char *b)
{
    size_t la = fossil_io_cstring_length(a);
    size_t lb = fossil_io_cstring_length(b);
    int separator = la && (a[la - 1] == '/' || a[la - 1] == '\\');
    char *joined = (char *)fossil_sys_memory_alloc(la + lb + (separator ? 1 : 2));
    char *path;

    if (!joined)
        return NULL;
    snprintf(joined, la + lb + (separator ? 1 : 2), "%s%c%s", a,
             separator ? '\0' : FOSSIL_FILESYS_PATHSEP, b);
    if (separator) {
        /* The existing trailing separator already separates the components. */
        memmove(joined + la, joined + la + 1, lb + 1);
    }
    path = fossil_io_filesys_path_normalize(joined);
    if (joined)
        fossil_sys_memory_free(joined);
    return path;
}

static int show_sublogic_type_requests_hidden(const char *type)
{
    const char *part;

    if (!type)
        return 0;
    part = type;
    while (*part) {
        const char *end = part;
        char candidate[32];
        size_t length;

        while (*end && *end != ',' && *end != '|' && *end != '+' &&
               *end != ':' && !isspace((unsigned char)*end))
            ++end;
        length = (size_t)(end - part);
        if (length >= sizeof(candidate))
            length = sizeof(candidate) - 1;
        memcpy(candidate, part, length);
        candidate[length] = '\0';
        if (!fossil_io_cstring_case_compare(candidate, "h") ||
            !fossil_io_cstring_case_compare(candidate, "hidden"))
            return 1;
        if (!*end)
            break;
        part = end + 1;
        while (*part && (isspace((unsigned char)*part) || *part == ',' ||
                         *part == '|' || *part == '+' || *part == ':'))
            ++part;
    }
    return 0;
}

static int show_sublogic_type_allowed(int is_dir, int is_link, const char *name, const char *type)
{
    const char *part;
    int is_hidden = show_sublogic_is_hidden(name);

    if (is_hidden && !show_sublogic_type_requests_hidden(type))
        return 0;
    if (!type || !*type)
        return 1;

    part = type;
    for (;;) {
        const char *end = part;
        char candidate[32];
        size_t length;
        int matched;

        while (*end && *end != ',' && *end != '|' && *end != '+' &&
               *end != ':' && !isspace((unsigned char)*end))
            ++end;

        length = (size_t)(end - part);
        if (length >= sizeof(candidate))
            length = sizeof(candidate) - 1;
        memcpy(candidate, part, length);
        candidate[length] = '\0';

        matched = 0;
        if (length) {
            if (!fossil_io_cstring_case_compare(candidate, "h") ||
                !fossil_io_cstring_case_compare(candidate, "hidden"))
                matched = is_hidden;
            else if (!fossil_io_cstring_case_compare(candidate, "l") ||
                     !fossil_io_cstring_case_compare(candidate, "link") ||
                     !fossil_io_cstring_case_compare(candidate, "links") ||
                     !fossil_io_cstring_case_compare(candidate, "symlink"))
                matched = is_link;
            else if (is_dir)
                matched = !fossil_io_cstring_case_compare(candidate, "d") ||
                          !fossil_io_cstring_case_compare(candidate, "dir") ||
                          !fossil_io_cstring_case_compare(candidate, "directory");
            else
                matched = !fossil_io_cstring_case_compare(candidate, "f") ||
                          !fossil_io_cstring_case_compare(candidate, "file") ||
                          !fossil_io_cstring_case_compare(candidate, "regular");
        }
        if (matched)
            return 1;

        if (!*end)
            break;
        part = end + 1;
        while (*part && (isspace((unsigned char)*part) || *part == ',' ||
                         *part == '|' || *part == '+' || *part == ':'))
            ++part;
        if (!*part)
            break;
    }

    return 0;
}

static int show_sublogic_size_allowed(long long value, const char *size)
{
    char *end;
    long long limit;

    if (!size || !*size)
        return 1;

    if (!fossil_io_cstring_case_compare(size, "small"))
        return value < 1024;
    if (!fossil_io_cstring_case_compare(size, "medium"))
        return value >= 1024 && value < 1024 * 1024;
    if (!fossil_io_cstring_case_compare(size, "large"))
        return value >= 1024 * 1024;

    end = NULL;
    limit = strtoll(size, &end, 10);
    if (end != size && limit >= 0)
        return value <= limit;
    return 1;
}

static void show_sublogic_human_size(long long bytes, char *out, size_t out_size)
{
    static const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    double value = (double)bytes;
    int unit = 0;

    while (value >= 1024.0 && unit < 4) {
        value /= 1024.0;
        ++unit;
    }
    if (unit == 0)
        snprintf(out, out_size, "%lld %s", bytes, units[unit]);
    else
        snprintf(out, out_size, "%.1f %s", value, units[unit]);
}

static void show_sublogic_free_entries(show_entry *entries, size_t count)
{
    size_t i;
    for (i = 0; i < count; ++i) {
        fossil_io_cstring_free(entries[i].name);
        if (entries[i].path)
            fossil_sys_memory_free(entries[i].path);
    }
    if (entries)
        fossil_sys_memory_free(entries);
}

static int show_sublogic_entry_compare(const void *left, const void *right)
{
    const show_entry *a = (const show_entry *)left;
    const show_entry *b = (const show_entry *)right;
    if (a->modified != b->modified)
        return a->modified < b->modified ? 1 : -1;
    return fossil_io_cstring_compare(a->name, b->name);
}

static int show_sublogic_name_compare(const void *left, const void *right)
{
    const show_entry *a = (const show_entry *)left;
    const show_entry *b = (const show_entry *)right;
    return fossil_io_cstring_compare(a->name, b->name);
}

static int show_sublogic_scan_dir(const char *dir, int all, int long_format,
                         int human_readable, int recursive, int time,
                         const fossil_io_regex_t *regex, const char *size, const char *type,
                         int depth, int current_depth, int is_test)
{
    show_entry *entries = NULL;
    size_t count = 0, capacity = 0, i;
    fossil_io_filesys_obj_t *objects;

    capacity = 64;
    for (;;) {
        size_t listed = 0;
        objects = (fossil_io_filesys_obj_t *)fossil_sys_memory_alloc(capacity * sizeof(*objects));
        if (!objects)
            return 1;
        if (fossil_io_filesys_dir_list(dir, objects, capacity, &listed) != 0) {
            if (objects)
                fossil_sys_memory_free(objects);
            return 1;
        }
        if (listed < capacity) {
            count = listed;
            break;
        }
        if (objects)
            fossil_sys_memory_free(objects);
        if (capacity > (size_t)-1 / 2 / sizeof(*objects))
            return 1;
        capacity *= 2;
    }

    entries = count ? (show_entry *)fossil_sys_memory_alloc(count * sizeof(*entries)) : NULL;
    if (count && !entries) {
        if (objects)
            fossil_sys_memory_free(objects);
        return 1;
    }
    capacity = count;
    count = 0;
    for (i = 0; i < capacity; ++i) {
        char name[FOSSIL_FILESYS_MAX_PATH];
        int is_dir = objects[i].type == FOSSIL_FILESYS_TYPE_DIR;
        int is_link = objects[i].type == FOSSIL_FILESYS_TYPE_LINK;
        char *full;

        if (fossil_io_filesys_basename(objects[i].path, name, sizeof(name)) != 0)
            continue;
        if (!all && show_sublogic_is_hidden(name) &&
            (!type || fossil_io_cstring_case_compare(type, "hidden")))
            continue;
        if (!show_sublogic_regex_match(regex, name) ||
            !show_sublogic_type_allowed(is_dir, is_link, name, type) ||
            !show_sublogic_size_allowed((long long)objects[i].size, size))
            continue;

        full = objects[i].path[0] ? fossil_io_cstring_dup(objects[i].path) : show_sublogic_join_path(dir, name);
        if (!full)
            continue;
        entries[count].name = fossil_io_cstring_dup(name);
        if (!entries[count].name) {
            if (full)
                fossil_sys_memory_free(full);
            continue;
        }
        entries[count].path = full;
        entries[count].file_size = (long long)objects[i].size;
        entries[count].modified = objects[i].modified_at;
        entries[count].is_dir = is_dir;
        entries[count].is_link = is_link;
        ++count;
    }
    if (objects)
        fossil_sys_memory_free(objects);

    if (time)
        qsort(entries, count, sizeof(*entries), show_sublogic_entry_compare);
    else
        qsort(entries, count, sizeof(*entries), show_sublogic_name_compare);

    for (i = 0; i < count; ++i) {
        const char *label = show_sublogic_is_hidden(entries[i].name) ? "HIDDEN" :
                            (entries[i].is_dir ? "_DIR__" :
                             (entries[i].is_link ? "_LINK_" : "_FILE_"));

        if (is_test)
            continue;

        if (long_format) {
            char date[32];
            char size_text[32];
            struct tm *tm_value = localtime(&entries[i].modified);

            if (tm_value)
                strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", tm_value);
            else
                strcpy(date, "unknown");

            if (human_readable)
                show_sublogic_human_size(entries[i].file_size, size_text, sizeof(size_text));
            else
                snprintf(size_text, sizeof(size_text), "%lld", entries[i].file_size);

            fossil_io_printf("{blue,bold}[%s]{cyan} %s {bold}%10s{reset} {dim}%s{reset}\n",
                             label, entries[i].path, size_text, date);
        } else if (human_readable) {
            char size_text[32];
            show_sublogic_human_size(entries[i].file_size, size_text, sizeof(size_text));
            fossil_io_printf("{blue,bold}[%s]{cyan} %s {dim}(%s){reset}\n",
                             label, entries[i].path, size_text);
        } else {
            fossil_io_printf("{blue,bold}[%s]{cyan} %s{reset}\n",
                             label, entries[i].path);
        }
    }

    if (recursive && (depth < 0 || current_depth < depth)) {
        for (i = 0; i < count; ++i) {
            if (entries[i].is_dir)
                show_sublogic_scan_dir(entries[i].path, all, long_format, human_readable,
                              recursive, time, regex, size, type, depth,
                              current_depth + 1, is_test);
        }
    }

    show_sublogic_free_entries(entries, count);
    return 0;
}

static int show_internal_impl(int is_test, int all, int long_format,
                              int human_readable, int recursive, int time,
                              const char *match, const char *size, const char *type,
                              int depth)
{
    fossil_io_regex_t *regex = NULL;
    char *regex_error = NULL;
    int result;

    if (depth < 0)
        depth = SHOW_MAX_DEPTH;

    if (match && *match) {
        regex = fossil_io_regex_compile(match, NULL, &regex_error);
        if (!regex) {
            fossil_io_fprintf(FOSSIL_STDERR, "Invalid match regex%s%s\n",
                    regex_error ? ": " : "", regex_error ? regex_error : "");
            fossil_io_cstring_free(regex_error);
            return 1;
        }
    }

    result = show_sublogic_scan_dir(".", all, long_format, human_readable, recursive,
                                    time, regex, size, type, depth, 0, is_test);
    fossil_io_regex_free(regex);
    return result;
}

/**
 * @brief Display files and directories in the requested form.
 */
int fossil_command_show(int is_test, int help, int all, int long_format,
                        int human_readable, int recursive, int time, const char *match,
                        const char *size, const char *type, int depth)
{
    if (help && !is_test) {
        show_subhelp_output();
        return 0;
    }

    return show_internal_impl(is_test, all, long_format, human_readable,
                              recursive, time, match, size, type, depth);
}
