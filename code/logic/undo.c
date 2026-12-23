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
#include "fossil/code/undo.h"

/* Help message for the undo command. */
static void undo_subhelp_output(int is_test)
{
    if (is_test)
        return;

    fossil_io_printf("{blue,bold}Usage:{reset} fossil undo [options]\n");
    fossil_io_printf("  {cyan}-h, --help{reset}          Show this help message\n");
    fossil_io_printf("  {cyan}-l, --last{reset}          Undo the latest operation\n");
    fossil_io_printf("  {cyan}-f, --file FILE{reset}     Undo operations for FILE\n");
    fossil_io_printf("  {cyan}-i, --interactive{reset}   Ask before undoing each operation\n");
    fossil_io_printf("  {cyan}-L, --list{reset}          List undoable operations\n");
}


/* Use the filesystem abstraction for cross-platform file operations. */
static int undo_sublogic_copy_file(const char *source, const char *destination)
{
    int result;

    if (!source || !destination)
        return fossil_io_code("fs.path");

    result = fossil_io_filesys_copy(source, destination, false);
    return result == 0 ? fossil_io_code("system.ok")
                       : fossil_io_code("fs.filesystem");
}

static int undo_sublogic_move_file(const char *source, const char *destination)
{
    int result;

    if (!source || !destination)
        return fossil_io_code("fs.path");

    result = fossil_io_filesys_move(source, destination);
    return result == 0 ? fossil_io_code("system.ok")
                       : fossil_io_code("fs.filesystem");
}

static void undo_sublogic_trim(char *text)
{
    if (text)
        fossil_io_cstring_trim(text);
}

static const char *undo_sublogic_log_path(void)
{
    static const char *const candidates[] = {
        ".shark-cli-undo.log",
        ".fossil-undo.log",
        ".fossil/undo.log",
        "undo.log"
    };
    size_t i;

    for (i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i) {
        if (fossil_io_filesys_exists(candidates[i]) == 1)
            return candidates[i];
    }
    return candidates[0];
}

static int undo_sublogic_read_line(fossil_io_filesys_file_t *file, char *line,
                                   size_t capacity)
{
    size_t length = 0;
    char ch;
    size_t read_count = 0;

    if (!file || !line || capacity < 2)
        return fossil_io_code("fs.path");

    while ((read_count = fossil_io_filesys_file_read(file, &ch, 1, 1)) == 1) {
        if (ch == '\n')
            break;
        if (length + 1 >= capacity) {
            while (ch != '\n' &&
                   fossil_io_filesys_file_read(file, &ch, 1, 1) == 1)
                ;
            line[0] = '\0';
            return fossil_io_code("io.buffer");
        }
        line[length++] = ch;
    }

    if (read_count != 1 && length == 0)
        return 0;
    line[length] = '\0';
    return fossil_io_code("system.ok");
}

static int undo_sublogic_confirm(int is_test)
{
    char answer[16];

    if (is_test)
        return 1;

    fossil_io_printf("{bold}Undo this operation? [y/N]{reset} ");
    if (!fgets(answer, sizeof(answer), stdin))
        return 0;

    return answer[0] == 'y' || answer[0] == 'Y';
}

static char *undo_sublogic_duplicate(const char *text)
{
    return fossil_io_cstring_dup(text);
}

static int undo_sublogic_apply_line(char *line)
{
    char *separator;
    char *operation;
    char *a;
    char *b;

    undo_sublogic_trim(line);
    if (!line[0] || line[0] == '#')
        return fossil_io_code("system.ok");

    separator = strpbrk(line, "|\t");
    if (separator) {
        separator[0] = '\0';
        operation = line;
        a = separator + 1;
        separator = strpbrk(a, "|\t");
        if (separator) {
            separator[0] = '\0';
            b = separator + 1;
        } else {
            b = NULL;
        }
    } else {
        operation = line;
        a = b = NULL;
        separator = strstr(operation, " ");
        if (separator) {
            separator[0] = '\0';
            a = separator + 1;
            while (*a == ' ') ++a;
            separator = strstr(a, " -> ");
            if (!separator)
                separator = strchr(a, ' ');
            if (separator) {
                if (strstr(a, " -> ") == separator)
                    separator += 4;
                else
                    separator[0] = '\0';
                b = separator;
                if (b)
                    while (*b == ' ') ++b;
            }
        }
    }

    undo_sublogic_trim(operation);
    undo_sublogic_trim(a);
    undo_sublogic_trim(b);

    if (fossil_io_cstring_equals(operation, "CREATE") ||
        fossil_io_cstring_equals(operation, "NEW") ||
        (fossil_io_cstring_equals(operation, "WRITE") && !b)) {
        int result;

        if (!a)
            return fossil_io_code("parse.missing_token");
        result = fossil_io_filesys_remove(a, false);
        return result == 0 ? fossil_io_code("system.ok")
                           : fossil_io_code("fs.filesystem");
    }

    if ((fossil_io_cstring_equals(operation, "DELETE") && b) ||
        (fossil_io_cstring_equals(operation, "RESTORE") && b)) {
        if (!a)
            return fossil_io_code("parse.missing_token");
        return undo_sublogic_copy_file(a, b);
    }

    if (fossil_io_cstring_equals(operation, "MOVE") ||
        fossil_io_cstring_equals(operation, "RENAME") ||
        fossil_io_cstring_equals(operation, "MV")) {
        if (!a || !b)
            return fossil_io_code("parse.missing_token");
        /* Log format in this command is source/destination, so reverse it. */
        return undo_sublogic_move_file(b, a);
    }

    if (fossil_io_cstring_equals(operation, "COPY") ||
        fossil_io_cstring_equals(operation, "CP") ||
        (fossil_io_cstring_equals(operation, "WRITE") && b)) {
        int result;

        if (!a || !b)
            return fossil_io_code("parse.missing_token");
        /* Source and destination are recorded; undo COPY removes the copy. */
        if (fossil_io_cstring_equals(operation, "WRITE"))
            return undo_sublogic_copy_file(a, b);
        result = fossil_io_filesys_remove(b, false);
        return result == 0 ? fossil_io_code("system.ok")
                           : fossil_io_code("fs.filesystem");
    }

    return fossil_io_code("parse.invalid");
}

/**
 * @brief Revert one or more previous file operations.
 *        -h / --help shows usage; -l / --last reverts the latest operation.
 *        -f / --file selects a specific file; -i / --interactive asks before reverting.
 *        -L / --list lists available operations that can be undone.
 */
static int undo_internal_impl(int is_test, int help, int last, const char *file,
                              int interactive, int list)
{
    const char *path;
    fossil_io_filesys_file_t log;
    char line[4096];
    char *selected = NULL;

    if (help) {
        undo_subhelp_output(is_test);
        return 0;
    }

    path = undo_sublogic_log_path();
    memset(&log, 0, sizeof(log));
    if (fossil_io_filesys_file_open(&log, path, "rb") != 0) {
        if (!is_test)
            fossil_io_printf("{yellow}No undoable operations found.{reset}\n");
        return 0;
    }

    if (list) {
        if (!is_test)
            fossil_io_printf("{bold}Undoable operations:{reset}\n");
        while (undo_sublogic_read_line(&log, line, sizeof(line)) > 0) {
            undo_sublogic_trim(line);
            if (line[0] && line[0] != '#' &&
                    (!file || fossil_io_cstring_contains(line, file)))
                if (!is_test)
                    fossil_io_printf("  {cyan}%s{reset}\n", line);
        }
        fossil_io_filesys_file_close(&log);
        return 0;
    }

    if (last) {
        while (undo_sublogic_read_line(&log, line, sizeof(line)) > 0) {
            char *trimmed = undo_sublogic_duplicate(line);
            if (trimmed) {
                undo_sublogic_trim(trimmed);
                if (trimmed[0] && trimmed[0] != '#' &&
                    (!file || fossil_io_cstring_contains(trimmed, file))) {
                    fossil_io_cstring_free(selected);
                    selected = trimmed;
                } else {
                    fossil_io_cstring_free(trimmed);
                }
            }
        }
    } else {
        while (undo_sublogic_read_line(&log, line, sizeof(line)) > 0) {
            char *trimmed = undo_sublogic_duplicate(line);
            if (!trimmed)
                continue;
            undo_sublogic_trim(trimmed);
            if (!trimmed[0] || trimmed[0] == '#' ||
                (file && !fossil_io_cstring_contains(trimmed, file))) {
                fossil_io_cstring_free(trimmed);
                continue;
            }

            if (interactive && !undo_sublogic_confirm(is_test)) {
                fossil_io_cstring_free(trimmed);
                continue;
            }

            if (undo_sublogic_apply_line(trimmed) == 0) {
                if (!is_test)
                    fossil_io_printf("Undid operation: %s\n", trimmed);
            } else if (!is_test) {
                fossil_io_fprintf(FOSSIL_STDERR, "Could not undo operation: %s\n", trimmed);
            }
            fossil_io_cstring_free(trimmed);
        }
        fossil_io_filesys_file_close(&log);
        return 0;
    }

    fossil_io_filesys_file_close(&log);
    if (!selected) {
        if (!is_test)
            fossil_io_printf("No matching undo operation found.\n");
        return 1;
    }

    if (interactive && !undo_sublogic_confirm(is_test)) {
        fossil_io_cstring_free(selected);
        return 0;
    }

    if (undo_sublogic_apply_line(selected) == 0) {
        if (!is_test)
            fossil_io_printf("Undid operation: %s\n", selected);
    } else {
        if (!is_test)
            fossil_io_fprintf(FOSSIL_STDERR, "Could not undo operation: %s\n", selected);
        fossil_io_cstring_free(selected);
        return 1;
    }

    fossil_io_cstring_free(selected);
    return 0;
}

int fossil_command_undo(int is_test, int help, int last, const char *file,
                        int interactive, int list)
{
    return undo_internal_impl(is_test, help, last, file, interactive, list);
}
