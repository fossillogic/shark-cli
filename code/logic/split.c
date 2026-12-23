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
#include "fossil/code/split.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stddef.h>

static void split_subhelp_output(int is_test)
{
    if (!is_test)
        fossil_io_printf("{blue,bold}Usage:{reset} split [OPTIONS]\n"
                     "  {cyan}-l, --lines COUNT{reset}   split after COUNT lines\n"
                     "  {cyan}-n, --number COUNT{reset}  split into COUNT chunks (line mode)\n"
                     "  {cyan}-b, --bytes SIZE{reset}    split after SIZE bytes (K, M, G)\n"
                     "  {cyan}-p, --prefix NAME{reset}   set output-name prefix (default: x)\n"
                     "  {cyan}-r, --recursive{reset}     accepted for command compatibility\n");
}

static long split_sublogic_parse_size(const char *text)
{
    char *end = NULL;
    unsigned long long value;
    unsigned long long multiplier = 1ULL;

    if (!text || !*text)
        return 0;

    errno = 0;
    value = strtoull(text, &end, 10);
    if (errno || end == text)
        return -1;

    while (isspace((unsigned char)*end))
        ++end;

    if (*end) {
        if (end[1] == '\0' && (*end == 'k' || *end == 'K'))
            multiplier = 1024ULL;
        else if (end[1] == '\0' && (*end == 'm' || *end == 'M'))
            multiplier = 1024ULL * 1024ULL;
        else if (end[1] == '\0' && (*end == 'g' || *end == 'G'))
            multiplier = 1024ULL * 1024ULL * 1024ULL;
        else
            return -1;

        if (value > (ULLONG_MAX / multiplier))
            return -1;
        value *= multiplier;
    }

    if (value == 0 || value > (unsigned long long)LONG_MAX)
        return -1;
    return (long)value;
}

static fossil_io_filesys_file_t *split_sublogic_open_part(const char *prefix, unsigned long part, int is_test)
{
    char suffix[16];
    cstring name;
    fossil_io_filesys_file_t *out;

    if (part < 26) {
        suffix[0] = (char)('a' + (int)part);
        suffix[1] = '\0';
    } else {
        unsigned long n = part + 1;
        int i = (int)(sizeof(suffix) - 1);

        suffix[i--] = '\0';
        do {
            suffix[i--] = 'a' + (char)((n - 1) % 26);
            n = (n - 1) / 26;
        } while (n && i >= 0);

        memmove(suffix, &suffix[i + 1], strlen(&suffix[i + 1]) + 1);
    }

    name = fossil_io_cstring_concat(prefix ? prefix : "x", suffix);
    if (!name) {
        if (!is_test)
            fossil_io_printf("{bold,red}split:{reset} cannot allocate output name\n");
        return NULL;
    }

    out = (fossil_io_filesys_file_t *)fossil_sys_memory_calloc(1, sizeof(*out));
    if (!out || fossil_io_filesys_file_open(out, name, "wb") != 0) {
        if (!is_test)
            fossil_io_printf("{bold,red}split:{reset} cannot create '%s': %s\n", name, strerror(errno));
        fossil_io_cstring_free(name);
        if (out)
            fossil_sys_memory_free(out);
        return NULL;
    }
    fossil_io_cstring_free(name);
    return out;
}

static int split_sublogic_close_part(fossil_io_filesys_file_t **out)
{
    int status;

    if (!out || !*out)
        return 0;
    status = fossil_io_filesys_file_close(*out) == 0 ? 0 : 1;
    fossil_sys_memory_free(*out);
    *out = NULL;
    return status;
}

static int split_internal_impl(int is_test, const char *lines, int number,
                               const char *bytes, const char *prefix, int recursive)
{
    unsigned char buffer[65536];
    fossil_io_filesys_file_t *out = NULL;
    long limit;
    unsigned long part = 0;
    unsigned long used = 0;
    int status = 0;
    fossil_io_filesys_file_t *input = FOSSIL_STDIN;

    if (!input) {
        if (!is_test)
            fossil_io_printf("{bold,red}split:{reset} standard input is unavailable\n");
        return is_test ? 0 : 1;
    }

    if (recursive) {
        char directory[FOSSIL_FILESYS_MAX_PATH];
        const char *output_prefix = prefix && *prefix ? prefix : "x";
        int directory_status;

        if (fossil_io_filesys_dirname(output_prefix, directory, sizeof(directory)) != 0) {
            if (!is_test)
                fossil_io_printf("{bold,red}split:{reset} cannot determine output directory for '%s'\n", output_prefix);
            return 1;
        }
        if (directory[0] != '\0') {
            directory_status = fossil_io_filesys_dir_exists(directory);
            if (directory_status < 0 ||
                (directory_status == 0 && fossil_io_filesys_dir_create(directory, true) != 0)) {
                if (!is_test)
                    fossil_io_printf("{bold,red}split:{reset} cannot create output directory '%s'\n", directory);
                return 1;
            }
        }
    }

    if (bytes && *bytes) {
        limit = split_sublogic_parse_size(bytes);
        if (limit <= 0) {
            if (!is_test)
                fossil_io_printf("{bold,red}split:{reset} invalid byte size '%s'\n", bytes);
            return 1;
        }

        out = split_sublogic_open_part(prefix, part++, is_test);
        if (!out)
            return 1;

        while (status == 0) {
            size_t got = fossil_io_filesys_file_read(input, buffer, 1, sizeof(buffer));
            size_t i;

            for (i = 0; i < got && status == 0; ++i) {
                if (used >= (unsigned long)limit) {
                    if (split_sublogic_close_part(&out) != 0) {
                        out = NULL;
                        status = 1;
                    } else {
                        out = split_sublogic_open_part(prefix, part++, is_test);
                        if (!out)
                            status = 1;
                        else
                            used = 0;
                    }
                }

                if (status == 0) {
                    if (fossil_io_filesys_file_write(out, &buffer[i], 1, 1) != 1) {
                        if (!is_test)
                            fossil_io_printf("{bold,red}split:{reset} error writing output: %s\n", strerror(errno));
                        status = 1;
                    } else {
                        ++used;
                    }
                }
            }

            if (got == 0)
                break;
        }
    } else {
        limit = split_sublogic_parse_size(lines);
        if (limit < 0) {
            if (!is_test)
                fossil_io_printf("{bold,red}split:{reset} invalid line count '%s'\n", lines ? lines : "");
            return 1;
        }

        if (number > 0) {
            unsigned char *data = NULL;
            size_t data_size = 0;
            size_t data_capacity = 0;
            size_t newline_count = 0;
            size_t logical_lines;
            size_t chunk;

            while (status == 0) {
                size_t got;

                if (data_size == data_capacity) {
                    size_t new_capacity = data_capacity ? data_capacity * 2 : 65536;
                    unsigned char *new_data;

                    if (new_capacity < data_capacity) {
                        if (!is_test)
                            fossil_io_printf("{bold,red}split:{reset} input is too large\n");
                        if (data)
                            fossil_sys_memory_free(data);
                        return 1;
                    }
                    new_data = data
                        ? (unsigned char *)fossil_sys_memory_realloc(data, new_capacity)
                        : (unsigned char *)fossil_sys_memory_calloc(1, new_capacity);
                    if (!new_data) {
                        if (!is_test)
                            fossil_io_printf("{bold,red}split:{reset} out of memory\n");
                        if (data)
                            fossil_sys_memory_free(data);
                        return 1;
                    }
                    data = new_data;
                    data_capacity = new_capacity;
                }

                got = fossil_io_filesys_file_read(input, data + data_size, 1, data_capacity - data_size);
                data_size += got;
                if (got == 0)
                    break;
            }

            for (size_t i = 0; i < data_size; ++i) {
                if (data[i] == '\n')
                    ++newline_count;
            }
            logical_lines = newline_count;
            if (data_size && data[data_size - 1] != '\n')
                ++logical_lines;

            if (number > INT_MAX) {
                if (!is_test)
                    fossil_io_printf("{bold,red}split:{reset} chunk count is too large\n");
                if (data)
                    fossil_sys_memory_free(data);
                return 1;
            }

            for (chunk = 0; chunk < (size_t)number; ++chunk) {
                size_t base = logical_lines / (size_t)number;
                size_t remainder = logical_lines % (size_t)number;
                size_t target_lines = base + (chunk < remainder ? 1 : 0);
                size_t start = 0;
                size_t end;

                if (chunk == 0) {
                    start = 0;
                } else {
                    size_t previous_chunks;
                    size_t previous_lines = 0;
                    for (previous_chunks = 0; previous_chunks < chunk; ++previous_chunks)
                        previous_lines += base + (previous_chunks < remainder ? 1 : 0);

                    start = 0;
                    if (previous_lines == 0) {
                        start = 0;
                    } else {
                        size_t seen = 0;
                        for (size_t i = 0; i < data_size; ++i) {
                            if (data[i] == '\n')
                                ++seen;
                            if (seen == previous_lines) {
                                start = i + 1;
                                break;
                            }
                        }
                        if (seen < previous_lines)
                            start = data_size;
                    }
                }

                end = start;
                if (target_lines == 0) {
                    end = start;
                } else {
                    size_t seen = 0;
                    for (size_t i = start; i < data_size; ++i) {
                        if (data[i] == '\n')
                            ++seen;
                        if (seen == target_lines) {
                            end = i + 1;
                            break;
                        }
                        if (i + 1 == data_size)
                            end = data_size;
                    }
                    if (seen == 0 && data_size > start)
                        end = data_size;
                }

                out = split_sublogic_open_part(prefix, chunk, is_test);
                if (!out) {
                    if (data)
                        fossil_sys_memory_free(data);
                    return 1;
                }
                if (end > start && fossil_io_filesys_file_write(out, data + start, 1, end - start) != end - start) {
                    if (!is_test)
                        fossil_io_printf("{bold,red}split:{reset} error writing output: %s\n", strerror(errno));
                    split_sublogic_close_part(&out);
                    if (data)
                        fossil_sys_memory_free(data);
                    return 1;
                }
                if (split_sublogic_close_part(&out) != 0) {
                    if (!is_test)
                        fossil_io_printf("{bold,red}split:{reset} error closing output: %s\n", strerror(errno));
                    if (data)
                        fossil_sys_memory_free(data);
                    return 1;
                }
            }

            if (data)
                fossil_sys_memory_free(data);
            return 0;
        }

        if (limit == 0)
            limit = 1000L;

        out = split_sublogic_open_part(prefix, part++, is_test);
        if (!out)
            return 1;

        {
            int split_before_next = 0;
            size_t got;

            while (status == 0 &&
                   (got = fossil_io_filesys_file_read(input, buffer, 1, sizeof(buffer))) > 0) {
                size_t i;

                for (i = 0; i < got && status == 0; ++i) {
                    int c = buffer[i];

                    if (split_before_next) {
                        if (split_sublogic_close_part(&out) != 0) {
                            status = 1;
                            break;
                        }
                        out = split_sublogic_open_part(prefix, part++, is_test);
                        if (!out) {
                            status = 1;
                            break;
                        }
                        used = 0;
                        split_before_next = 0;
                    }

                    if (fossil_io_filesys_file_write(out, &c, 1, 1) != 1) {
                        if (!is_test)
                            fossil_io_printf("{bold,red}split:{reset} error writing output: %s\n", strerror(errno));
                        status = 1;
                    } else if (c == '\n') {
                        ++used;
                        if (used >= (unsigned long)limit)
                            split_before_next = 1;
                    }
                }
            }
        }
    }

    if (split_sublogic_close_part(&out) != 0)
        status = 1;

    return status;
}

int fossil_command_splite(int is_test, int help, const char *lines,
                          int number, const char *bytes, const char *prefix, int recursive)
{
    if (help) {
        split_subhelp_output(is_test);
        return 0;
    }

    return split_internal_impl(is_test, lines, number, bytes, prefix, recursive);
}
