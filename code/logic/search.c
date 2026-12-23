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
#include "fossil/code/search.h"

static void fossil_search_subhelp_output(int is_test)
{
    if (is_test)
        return;
    fossil_io_printf("{blue,bold}Usage:{reset} fossil search [options]\n");
    fossil_io_printf("  {cyan}-h, --help{reset}              Show this help\n");
    fossil_io_printf("  {cyan}-r, --recursive{reset}         Search subdirectories\n");
    fossil_io_printf("  {cyan}-n, --name NAME{reset}         Filter names using a regular expression\n");
    fossil_io_printf("  {cyan}-c, --content TEXT{reset}      Filter file content using a regular expression\n");
    fossil_io_printf("  {cyan}-i, --ignore-case{reset}       Match names and content case-insensitively\n");
    fossil_io_printf("  {cyan}-T, --type TYPE{reset}         Filter by file, dir, hidden, or links\n");
    fossil_io_printf("  {cyan}-s, --size SIZE{reset}         Filter by size\n");
    fossil_io_printf("  {cyan}-d, --max-depth DEPTH{reset}   Limit recursive search depth\n");
}

static int fossil_search_sublogic_tolower(int c)
{
    return tolower((unsigned char)c);
}

static void fossil_search_sublogic_memory_free(void *pointer)
{
    if (pointer)
        fossil_sys_memory_free(pointer);
}

static int fossil_search_sublogic_name_match(const char *text,
                                             const char *pattern,
                                             int ignore_case)
{
    fossil_io_regex_t *regex;
    const char *options[] = { "icase", cnullptr };

    if (!text || !pattern)
        return 0;
    regex = fossil_io_regex_compile(pattern,
                                    ignore_case ? options : cnullptr, NULL);
    if (!regex)
        return 0;
    {
        int matched = fossil_io_regex_match(regex, text, NULL) > 0;
        fossil_io_regex_free(regex);
        return matched;
    }
}

static unsigned long long fossil_search_sublogic_parse_size(
    const char *spec, char *relation)
{
    unsigned long long value = 0;
    char *end;

    if (!spec) {
        *relation = '=';
        return 0;
    }
    while (isspace((unsigned char)*spec))
        ++spec;

    *relation = '=';
    if (*spec == '+' || (*spec == '-' && spec[1] >= '0' && spec[1] <= '9')) {
        *relation = *spec++;
    } else if (*spec == '>') {
        ++spec;
        if (*spec == '=') {
            *relation = 'G';
            ++spec;
        } else {
            *relation = '>';
        }
    } else if (*spec == '<') {
        ++spec;
        if (*spec == '=') {
            *relation = 'L';
            ++spec;
        } else {
            *relation = '<';
        }
    } else if (*spec == '=') {
        ++spec;
        if (*spec == '=')
            ++spec;
    }

    value = strtoull(spec, &end, 10);
    if (end && *end) {
        unsigned long long unit = 1;
        char suffix = (char)fossil_search_sublogic_tolower(*end);
        if (suffix == 'k') unit = 1024ULL;
        else if (suffix == 'm') unit = 1024ULL * 1024ULL;
        else if (suffix == 'g') unit = 1024ULL * 1024ULL * 1024ULL;
        else if (suffix == 't') unit = 1024ULL * 1024ULL * 1024ULL * 1024ULL;
        if (value > UINT64_MAX / unit)
            value = UINT64_MAX;
        else
            value *= unit;
    }
    return value;
}

static unsigned long long fossil_search_sublogic_parse_size_value(
    const char *spec, char **end)
{
    unsigned long long value;
    char *parsed_end;

    while (isspace((unsigned char)*spec))
        ++spec;
    value = strtoull(spec, &parsed_end, 10);
    if (parsed_end != spec && parsed_end && *parsed_end) {
        unsigned long long unit = 1;
        char suffix = (char)fossil_search_sublogic_tolower(*parsed_end);
        if (suffix == 'k') unit = 1024ULL;
        else if (suffix == 'm') unit = 1024ULL * 1024ULL;
        else if (suffix == 'g') unit = 1024ULL * 1024ULL * 1024ULL;
        else if (suffix == 't') unit = 1024ULL * 1024ULL * 1024ULL * 1024ULL;
        if (unit > 1) {
            if (value > UINT64_MAX / unit)
                value = UINT64_MAX;
            else
                value *= unit;
            ++parsed_end;
        }
    }
    if (end)
        *end = parsed_end;
    return value;
}

static int fossil_search_sublogic_size_match(const char *spec,
                                             unsigned long long size)
{
    char relation;
    unsigned long long wanted;
    unsigned long long low;
    unsigned long long high;
    char *end;
    char *separator;

    if (!spec || !*spec)
        return 1;

    while (isspace((unsigned char)*spec))
        ++spec;

    low = fossil_search_sublogic_parse_size_value(spec, &end);
    if (end && *end) {
        while (isspace((unsigned char)*end))
            ++end;
        if (*end == '-' || (*end == '.' && end[1] == '.') || *end == ':') {
            separator = end;
            if (*separator == '.')
                separator += 2;
            else
                ++separator;
            while (isspace((unsigned char)*separator))
                ++separator;
            high = fossil_search_sublogic_parse_size_value(separator, &end);
            if (low > high) {
                unsigned long long swap = low;
                low = high;
                high = swap;
            }
            while (end && isspace((unsigned char)*end))
                ++end;
            if (!end || !*end)
                return size >= low && size <= high;
        }
    }

    wanted = fossil_search_sublogic_parse_size(spec, &relation);
    if (relation == '+')
        return size >= wanted;
    if (relation == '-')
        return size <= wanted;
    if (relation == '>')
        return size > wanted;
    if (relation == '<')
        return size < wanted;
    if (relation == 'G')
        return size >= wanted;
    if (relation == 'L')
        return size <= wanted;
    return size == wanted;
}

static int fossil_search_sublogic_type_requests_hidden(const char *type)
{
    const char *part;

    if (!type)
        return 0;
    part = type;
    for (;;) {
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
        if (fossil_io_cstring_iequals(candidate, "h") ||
            fossil_io_cstring_iequals(candidate, "hidden"))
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

static int fossil_search_sublogic_type_match(const char *type,
                                             int is_directory, int is_link,
                                             int is_hidden)
{
    const char *part;

    if (is_hidden && !fossil_search_sublogic_type_requests_hidden(type))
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
            if (fossil_io_cstring_iequals(candidate, "h") ||
                fossil_io_cstring_iequals(candidate, "hidden"))
                matched = is_hidden;
            else if (fossil_io_cstring_iequals(candidate, "l") ||
                     fossil_io_cstring_iequals(candidate, "link") ||
                     fossil_io_cstring_iequals(candidate, "links") ||
                     fossil_io_cstring_iequals(candidate, "symlink"))
                matched = is_link;
            else if (is_directory)
                matched = fossil_io_cstring_iequals(candidate, "d") ||
                          fossil_io_cstring_iequals(candidate, "dir") ||
                          fossil_io_cstring_iequals(candidate, "directory");
            else
                matched = fossil_io_cstring_iequals(candidate, "f") ||
                          fossil_io_cstring_iequals(candidate, "file") ||
                          fossil_io_cstring_iequals(candidate, "regular");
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

static int fossil_search_sublogic_content_match(const char *path,
                                                const char *needle,
                                                int ignore_case)
{
    fossil_io_filesys_file_t file;
    fossil_io_regex_t *regex;
    char *buffer;
    size_t length = 0;
    size_t capacity = 4096;
    int result = 0;
    const char *options[] = { "icase", cnullptr };

    if (!needle || !*needle)
        return 1;
    regex = fossil_io_regex_compile(needle,
                                    ignore_case ? options : cnullptr, cnullptr);
    if (!regex)
        return 0;
    buffer = (char *)fossil_sys_memory_alloc(capacity + 1);
    if (!buffer) {
        fossil_io_regex_free(regex);
        return 0;
    }

    memset(&file, 0, sizeof(file));
    if (fossil_io_filesys_file_open(&file, path, "rb") != 0) {
        fossil_search_sublogic_memory_free(buffer);
        fossil_io_regex_free(regex);
        return 0;
    }
    for (;;) {
        size_t bytes;
        if (capacity - length < 4096) {
            size_t new_capacity;
            char *larger;
            if (capacity > SIZE_MAX / 2)
                break;
            new_capacity = capacity * 2;
            larger = (char *)fossil_sys_memory_alloc(new_capacity + 1);
            if (!larger)
                break;
            memcpy(larger, buffer, length);
            fossil_search_sublogic_memory_free(buffer);
            buffer = larger;
            capacity = new_capacity;
        }
        bytes = fossil_io_filesys_file_read(&file, buffer + length, 1, 4096);
        length += bytes;
        if (bytes < 4096)
            break;
    }
    fossil_io_filesys_file_close(&file);
    buffer[length] = '\0';
    result = fossil_io_regex_match(regex, buffer, cnullptr) > 0;

    fossil_search_sublogic_memory_free(buffer);
    fossil_io_regex_free(regex);
    return result;
}

static void fossil_search_internal_impl(const char *directory,
                                        int recursive,
                                        const char *name,
                                        const char *content,
                                        int ignore_case,
                                        const char *type,
                                        const char *size,
                                        int max_depth,
                                        int depth,
                                        int is_test)
{
    fossil_io_filesys_obj_t *entries;
    size_t capacity = 64;
    size_t count = 0;
    size_t i;

    if (max_depth > 0 && depth > max_depth)
        return;
    entries = (fossil_io_filesys_obj_t *)fossil_sys_memory_alloc(capacity * sizeof(*entries));
    if (!entries)
        return;
    for (;;) {
        int32_t result;
        count = 0;
        result = fossil_io_filesys_dir_list(directory, entries, capacity, &count);
        if (result != 0)
            break;
        if (count < capacity)
            break;
        if (capacity > SIZE_MAX / (2 * sizeof(*entries)))
            break;
        capacity *= 2;
        {
            fossil_io_filesys_obj_t *larger =
                (fossil_io_filesys_obj_t *)fossil_sys_memory_alloc(
                                                   capacity * sizeof(*entries));
            if (!larger)
                break;
            memcpy(larger, entries, count * sizeof(*entries));
            fossil_search_sublogic_memory_free(entries);
            entries = larger;
        }
    }

    for (i = 0; i < count; ++i) {
        fossil_io_filesys_obj_t *entry = &entries[i];
        char entry_name[FOSSIL_FILESYS_MAX_PATH];
        int is_directory = entry->type == FOSSIL_FILESYS_TYPE_DIR;
        int is_file = entry->type == FOSSIL_FILESYS_TYPE_FILE;
        int is_link = entry->type == FOSSIL_FILESYS_TYPE_LINK;
        int is_hidden;

        if (!entry->path[0] ||
            fossil_io_filesys_basename(entry->path, entry_name,
                                       sizeof(entry_name)) != 0)
            continue;
        is_hidden = entry_name[0] == '.';

        if (is_directory) {
            if (fossil_search_sublogic_type_match(type, 1, 0, is_hidden) &&
                (!name || fossil_search_sublogic_name_match(entry_name, name, ignore_case)) &&
                !content && fossil_search_sublogic_size_match(
                                size, (unsigned long long)entry->size)) {
                const char *label = is_hidden ? "HIDDEN" : "_DIR__";
                if (!is_test) {
                    if (size)
                        fossil_io_printf("{blue,bold}[%s]{cyan} %s (%llu bytes){reset}\n",
                                         label, entry->path,
                                         (unsigned long long)entry->size);
                    else
                        fossil_io_printf("{blue,bold}[%s]{cyan} %s{reset}\n",
                                         label, entry->path);
                }
            }
            if (recursive && (max_depth <= 0 || depth < max_depth) &&
                (!is_hidden || fossil_search_sublogic_type_requests_hidden(type)))
                fossil_search_internal_impl(entry->path, recursive, name, content,
                                            ignore_case, type, size, max_depth,
                                            depth + 1, is_test);
        } else if ((is_file || is_link) &&
                   fossil_search_sublogic_type_match(type, 0, is_link, is_hidden) &&
                   (!name || fossil_search_sublogic_name_match(entry_name, name, ignore_case)) &&
                   fossil_search_sublogic_size_match(
                       size, (unsigned long long)entry->size) &&
                   fossil_search_sublogic_content_match(entry->path, content, ignore_case)) {
            const char *label = is_hidden ? "HIDDEN" : (is_link ? "_LINK_" : "_FILE_");
            if (!is_test) {
                if (size)
                    fossil_io_printf("{blue,bold}[%s]{cyan} %s (%llu bytes){reset}\n",
                                     label, entry->path,
                                     (unsigned long long)entry->size);
                else
                    fossil_io_printf("{blue,bold}[%s]{cyan} %s{reset}\n",
                                     label, entry->path);
            }
        }
    }
    fossil_search_sublogic_memory_free(entries);
}

int fossil_command_search(int is_test, int help, int recursive,
                          const char *name, const char *content, int ignore_case,
                          const char *type, const char *size, int max_depth)
{
    if (help) {
        fossil_search_subhelp_output(is_test);
        return 0;
    }

    fossil_search_internal_impl(".", recursive, name, content, ignore_case,
                                type, size, max_depth, 0, is_test);
    return fossil_io_code("system.ok");
}
