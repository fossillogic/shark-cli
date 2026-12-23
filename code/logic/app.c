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
#include "fossil/code/app.h"
#include "fossil/code/magic.h"
#include "fossil/code/commands.h"
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

int FOSSIL_IO_VERBOSE = false; // Verbose output flag

// primary command handlers

void show_commands(char *app_name)
{
    fossil_io_printf("{blue}Usage: {cyan}%s{blue} <options>{reset}\n", app_name);
    fossil_io_printf("{blue}Options:{reset}\n");
    fossil_io_printf("{cyan}  --help      Display app help message.{reset}\n");
    fossil_io_printf("{cyan}  --version   Display app current version.{reset}\n");
    fossil_io_printf("{cyan}  --name      Display app name.{reset}\n");
    fossil_io_printf("{cyan}  --verbose   Enable verbose output for all commands.{reset}\n");
    fossil_io_printf("{cyan}  --color     Enable color for all output. ('enable',disable,auto){reset}\n\n");
    fossil_io_printf("{cyan}  --clear     Clear terminal or console output.{reset}\n");
    fossil_io_printf("{blue}Commands:{reset}\n");
    fossil_io_printf("{cyan}  help        Display help for Shark CLI or a specific command{reset}\n");
    fossil_io_printf("{cyan}              Short: -e, -a  |  Long: --examples, --ask{reset}\n");
    fossil_io_printf("{cyan}  show        Display files and directories{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -a, -l, -r, -t, -m, -s, -T, -d{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --all, --long, --human-readable, --recursive, --time, --match, --size, --type, --depth{reset}\n");
    fossil_io_printf("{cyan}  copy        Copy files or directories{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -r, -u, -p, -c, -P, -i, -f, -x, -I{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --recursive, --update, --parents, --checksum, --progress, --interactive, --force, --exclude, --include{reset}\n");
    fossil_io_printf("{cyan}  move        Move or rename files and directories{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -f, -i, -b, -a, -P, -x{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --force, --interactive, --backup, --atomic, --progress, --exclude{reset}\n");
    fossil_io_printf("{cyan}  swap        Atomically exchange two files or directories{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -f, -i, -b, -a, -t, -n{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --force, --interactive, --backup, --atomic, --temp, --no-cross-device{reset}\n");
    fossil_io_printf("{cyan}  delete      Delete files or directories (safe by default){reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -r, -f, -i, -t, -w, -s, -o, -l, -e{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --recursive, --force, --interactive, --trash, --wipe, --shred, --older-than, --larger-than, --empty{reset}\n");
    fossil_io_printf("{cyan}  create      Create new files or directories{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -p, -T, -m{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --parents, --type, --mode{reset}\n");
    fossil_io_printf("{cyan}  merge       Merge multiple files or directories{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -f, -i, -b, -s, -P, -x{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --force, --interactive, --backup, --strategy, --progress, --exclude{reset}\n");
    fossil_io_printf("{cyan}  search      Search for files by name or content{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -r, -n, -c, -i, -T, -s, -d{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --recursive, --name, --content, --ignore-case, --type, --size, --max-depth{reset}\n");
    fossil_io_printf("{cyan}  archive     Create, extract, or list archives{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -c, -x, -l, -f, -p, -C, -X{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --create, --extract, --list, --file, --progress, --compress, --exclude{reset}\n");
    fossil_io_printf("{cyan}  dedupe      Detect and handle duplicate files{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -d, -l, -i, -m{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --hash, --delete, --link, --interactive, --min-size{reset}\n");
    fossil_io_printf("{cyan}  undo        Revert previous file operations{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -l, -f, -i, -L{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --last, --file, --interactive, --list{reset}\n");
    fossil_io_printf("{cyan}  rename      Rename files or directories{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -f, -i, -b, -n{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --force, --interactive, --backup, --dry-run{reset}\n");
    fossil_io_printf("{cyan}  remove      Remove files or directories{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -r, -f, -i, -t, -w, -l, -e{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --recursive, --force, --interactive, --trash, --wipe, --larger-than, --empty{reset}\n");
    fossil_io_printf("{cyan}  rewrite     Rewrite file content{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -a, -b, -f, -e, -p{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --append, --backup, --force, --encoding, --permissions{reset}\n");
    fossil_io_printf("{cyan}  split      Split files or directories{reset}\n");
    fossil_io_printf("{cyan}              Short: -h, -l, -n, -b, -p, -r{reset}\n");
    fossil_io_printf("{cyan}              Long: --help, --testing, --lines, --number, --bytes, --prefix, --recursive{reset}\n");
    fossil_io_printf("{cyan}  tui         Open the interactive command palette{reset}\n");
    fossil_io_printf("{cyan}              Short: -h  |  Long: --help{reset}\n");
    exit(FOSSIL_IO_SUCCESS);
}

void show_version(void)
{
    fossil_io_printf("{blue}%s version %s{reset}\n", FOSSIL_APP_NAME, FOSSIL_APP_VERSION);
    exit(FOSSIL_IO_SUCCESS);
}

void show_name(void)
{
    fossil_io_printf("{blue}App Name: {cyan}%s{reset}\n", FOSSIL_APP_NAME);
    exit(FOSSIL_IO_SUCCESS);
}

static int arg_is(const char *arg, const char *short_name, const char *long_name)
{
    return arg != NULL && ((short_name && fossil_io_cstring_compare(arg, short_name) == 0) ||
                           (long_name && fossil_io_cstring_compare(arg, long_name) == 0));
}

static const char *option_value(int argc, char **argv, int *index)
{
    if (*index + 1 >= argc || argv[*index + 1] == NULL)
        return NULL;
    ++(*index);
    return argv[*index];
}

static int check_dangerous_targets(int argc, char **argv, int command_index, int *force)
{
    const char *paths[8];
    int path_count = 0;

    for (int i = command_index + 1; i < argc; ++i)
    {
        if (argv[i] == NULL)
            continue;

        if (arg_is(argv[i], "-f", "--force"))
        {
            *force = 1;
        }
        else if (arg_is(argv[i], "-o", "--older-than") ||
                 arg_is(argv[i], "-l", "--larger-than") ||
                 arg_is(argv[i], "-m", "--match") ||
                 arg_is(argv[i], "-s", "--size") ||
                 arg_is(argv[i], "-T", "--type") ||
                 arg_is(argv[i], "-d", "--depth") ||
                 arg_is(argv[i], "-x", "--exclude") ||
                 arg_is(argv[i], "-I", "--include") ||
                 arg_is(argv[i], "-t", "--temp") ||
                 arg_is(argv[i], "-s", "--strategy") ||
                 arg_is(argv[i], "-n", "--name") ||
                 arg_is(argv[i], "-c", "--content") ||
                 arg_is(argv[i], "-f", "--file") ||
                 arg_is(argv[i], "-C", "--compress") ||
                 arg_is(argv[i], "-m", "--min-size") ||
                 arg_is(argv[i], "-e", "--encoding") ||
                 arg_is(argv[i], "-l", "--lines") ||
                 arg_is(argv[i], "-b", "--bytes") ||
                 arg_is(argv[i], "-p", "--prefix") ||
                 arg_is(argv[i], "-m", "--mode"))
        {
            if (i + 1 < argc)
                ++i;
        }
        else if (argv[i][0] != '-' && path_count < 8)
        {
            paths[path_count++] = argv[i];
        }
        else if (argv[i][0] != '-')
        {
            fossil_io_printf("{red}Operation blocked: too many target paths to analyze safely.{reset}\n");
            return 0;
        }
    }

    if (path_count == 0)
        return 1;

    fossil_ti_danger_report_t report = {0};
    fossil_it_magic_danger_report(paths, path_count, &report);
    if (report.warning_required)
    {
        fossil_io_printf("{yellow}Warning: target paths have elevated filesystem risk (level %d).{reset}\n",
                         (int)report.overall_level);
        for (int i = 0; i < report.item_count; ++i)
        {
            const fossil_ti_danger_item_t *item = &report.items[i];
            if (item->level >= FOSSIL_TI_DANGER_HIGH)
                fossil_io_printf("{yellow}  %s: danger level %d%s%s%s{reset}\n",
                                 item->target_path, (int)item->level,
                                 item->contains_vcs ? ", contains VCS data" : "",
                                 item->contains_secrets ? ", contains secrets" : "",
                                 item->contains_code ? ", contains code" : "");
        }
    }

    if (report.block_recommended)
    {
        fossil_io_printf("{red}Operation blocked by filesystem danger analysis; --force cannot override protected-path safety checks.{reset}\n");
        return 0;
    }
    return 1;
}

// main entry point for the application

bool app_entry(int argc, char **argv)
{
    const char *valid_commands[] = {
        "help", "show", "copy", "move", "swap", "delete", "create", "merge",
        "search", "archive", "dedupe", "undo", "rename",
        "remove", "rewrite", "split", "tui",
        "--help", "--version", "--name", "--verbose", "--color", "--clear"};
    const int num_commands = sizeof(valid_commands) / sizeof(valid_commands[0]);

    for (int32_t i = 1; i < argc; ++i)
    {
        if (argv[i] == NULL)
            continue;

        if (fossil_io_cstring_compare(argv[i], "--help") == 0)
        {
            show_commands(argv[0]);
        }
        else if (fossil_io_cstring_compare(argv[i], "--version") == 0)
        {
            show_version();
        }
        else if (fossil_io_cstring_compare(argv[i], "--name") == 0)
        {
            show_name();
        }
        else if (fossil_io_cstring_compare(argv[i], "--verbose") == 0)
        {
            FOSSIL_IO_VERBOSE = true;
            fossil_io_printf("{blue}Verbose mode enabled{reset}\n");
        }
        else if (fossil_io_cstring_compare(argv[i], "--color") == 0)
        {
            if (i + 1 < argc && argv[i + 1] != NULL)
            {
                if (fossil_io_cstring_compare(argv[i + 1], "enable") == 0)
                    FOSSIL_IO_COLOR_ENABLE = true;
                else if (fossil_io_cstring_compare(argv[i + 1], "disable") == 0)
                    FOSSIL_IO_COLOR_ENABLE = false;
                else if (fossil_io_cstring_compare(argv[i + 1], "auto") == 0)
                    FOSSIL_IO_COLOR_ENABLE = isatty(STDOUT_FILENO);
                ++i;
            }
        }
        else if (fossil_io_cstring_compare(argv[i], "--clear") == 0)
        {
            fossil_io_printf("\033[H\033[J");
        }
        else if (arg_is(argv[i], NULL, "help") || arg_is(argv[i], NULL, "show") ||
                 arg_is(argv[i], NULL, "copy") || arg_is(argv[i], NULL, "move") ||
                 arg_is(argv[i], NULL, "swap") || arg_is(argv[i], NULL, "delete") ||
                 arg_is(argv[i], NULL, "create") || arg_is(argv[i], NULL, "merge") ||
                 arg_is(argv[i], NULL, "search") || arg_is(argv[i], NULL, "archive") ||
                 arg_is(argv[i], NULL, "dedupe") || arg_is(argv[i], NULL, "undo") ||
                 arg_is(argv[i], NULL, "rename") ||
                 arg_is(argv[i], NULL, "remove") || arg_is(argv[i], NULL, "rewrite") ||
                 arg_is(argv[i], NULL, "split") || arg_is(argv[i], NULL, "tui"))
        {
            const char *command = argv[i];

            if (arg_is(command, NULL, "help"))
            {
                int examples = 0, ask = 0;
                char *subcommand = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-e", "--examples"))
                        examples = 1;
                    else if (arg_is(argv[j], "-a", "--ask"))
                        ask = 1;
                    else if (subcommand == NULL)
                        subcommand = argv[j];
                }
                fossil_command_help(subcommand, examples, ask);
            }
            else if (arg_is(command, NULL, "show"))
            {
                int help = 0, all = 0, long_format = 0, human = 0, testing = 0, recursive = 0, time = 0, depth = 0;
                const char *match = NULL, *size = NULL, *type = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-a", "--all"))
                        all = 1;
                    else if (arg_is(argv[j], "-l", "--long"))
                        long_format = 1;
                    else if (arg_is(argv[j], "-r", "--recursive"))
                        recursive = 1;
                    else if (arg_is(argv[j], "-t", "--time"))
                        time = 1;
                    else if (arg_is(argv[j], NULL, "--human-readable") || arg_is(argv[j], NULL, "human-readable"))
                        human = 1;
                    else if (arg_is(argv[j], "-m", "--match") || arg_is(argv[j], NULL, "--match"))
                        match = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-s", "--size"))
                        size = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-T", "--type"))
                        type = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-d", "--depth"))
                    {
                        const char *v = option_value(argc, argv, &j);
                        if (v)
                            depth = atoi(v);
                    }
                }
                fossil_command_show(testing, help, all, long_format, human, recursive, time, match, size, type, depth);
            }
            else if (arg_is(command, NULL, "copy"))
            {
                int testing = 0, help = 0, recursive = 0, update = 0, parents = 0, checksum = 0, progress = 0, interactive = 0, force = 0;
                const char *exclude = NULL, *include = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-r", "--recursive"))
                        recursive = 1;
                    else if (arg_is(argv[j], "-u", "--update"))
                        update = 1;
                    else if (arg_is(argv[j], "-p", "--parents"))
                        parents = 1;
                    else if (arg_is(argv[j], "-c", "--checksum"))
                        checksum = 1;
                    else if (arg_is(argv[j], "-P", "--progress"))
                        progress = 1;
                    else if (arg_is(argv[j], "-i", "--interactive"))
                        interactive = 1;
                    else if (arg_is(argv[j], "-f", "--force"))
                        force = 1;
                    else if (arg_is(argv[j], "-x", "--exclude"))
                        exclude = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-I", "--include"))
                        include = option_value(argc, argv, &j);
                }
                if (!check_dangerous_targets(argc, argv, i, &force))
                    return false;
                fossil_command_copy(testing, help, recursive, update, parents, checksum, progress, interactive, force, exclude, include);
            }
            else if (arg_is(command, NULL, "move"))
            {
                int testing = 0, help = 0, force = 0, interactive = 0, backup = 0, atomic = 0, progress = 0;
                const char *exclude = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-f", "--force"))
                        force = 1;
                    else if (arg_is(argv[j], "-i", "--interactive"))
                        interactive = 1;
                    else if (arg_is(argv[j], "-b", "--backup"))
                        backup = 1;
                    else if (arg_is(argv[j], "-a", "--atomic"))
                        atomic = 1;
                    else if (arg_is(argv[j], "-P", "--progress"))
                        progress = 1;
                    else if (arg_is(argv[j], "-x", "--exclude"))
                        exclude = option_value(argc, argv, &j);
                }
                if (!check_dangerous_targets(argc, argv, i, &force))
                    return false;
                fossil_command_move(testing, help, force, interactive, backup, atomic, progress, exclude);
            }
            else if (arg_is(command, NULL, "swap"))
            {
                int testing = 0, help = 0, force = 0, interactive = 0, backup = 0, atomic = 0, no_cross = 0;
                const char *temp = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-f", "--force"))
                        force = 1;
                    else if (arg_is(argv[j], "-i", "--interactive"))
                        interactive = 1;
                    else if (arg_is(argv[j], "-b", "--backup"))
                        backup = 1;
                    else if (arg_is(argv[j], "-a", "--atomic"))
                        atomic = 1;
                    else if (arg_is(argv[j], "-t", "--temp"))
                        temp = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-n", "--no-cross-device"))
                        no_cross = 1;
                }
                if (!check_dangerous_targets(argc, argv, i, &force))
                    return false;
                fossil_command_swap(testing, help, force, interactive, backup, atomic, temp, no_cross);
            }
            else if (arg_is(command, NULL, "delete"))
            {
                int testing = 0, help = 0, recursive = 0, force = 0, interactive = 0, trash = 0, wipe = 0, shred = 0, empty = 0;
                const char *older = NULL, *larger = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-r", "--recursive"))
                        recursive = 1;
                    else if (arg_is(argv[j], "-f", "--force"))
                        force = 1;
                    else if (arg_is(argv[j], "-i", "--interactive"))
                        interactive = 1;
                    else if (arg_is(argv[j], "-t", "--trash"))
                        trash = 1;
                    else if (arg_is(argv[j], "-w", "--wipe"))
                        wipe = 1;
                    else if (arg_is(argv[j], "-s", "--shred"))
                        shred = 1;
                    else if (arg_is(argv[j], "-o", "--older-than"))
                        older = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-l", "--larger-than"))
                        larger = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-e", "--empty"))
                        empty = 1;
                }
                if (!check_dangerous_targets(argc, argv, i, &force))
                    return false;
                fossil_command_delete(testing, help, recursive, force, interactive, trash, wipe, shred, older, larger, empty);
            }
            else if (arg_is(command, NULL, "create"))
            {
                int testing = 0, help = 0, parents = 0;
                const char *type = NULL, *mode = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-p", "--parents"))
                        parents = 1;
                    else if (arg_is(argv[j], "-T", "--type"))
                        type = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-m", "--mode"))
                        mode = option_value(argc, argv, &j);
                }
                fossil_command_create(testing, help, parents, type, mode);
            }
            else if (arg_is(command, NULL, "merge"))
            {
                int testing = 0, help = 0, force = 0, interactive = 0, backup = 0, progress = 0;
                const char *strategy = NULL, *exclude = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-f", "--force"))
                        force = 1;
                    else if (arg_is(argv[j], "-i", "--interactive"))
                        interactive = 1;
                    else if (arg_is(argv[j], "-b", "--backup"))
                        backup = 1;
                    else if (arg_is(argv[j], "-s", "--strategy"))
                        strategy = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-P", "--progress"))
                        progress = 1;
                    else if (arg_is(argv[j], "-x", "--exclude"))
                        exclude = option_value(argc, argv, &j);
                }
                if (!check_dangerous_targets(argc, argv, i, &force))
                    return false;
                fossil_command_merge(testing, help, force, interactive, backup, strategy, progress, exclude);
            }
            else if (arg_is(command, NULL, "search"))
            {
                int help = 0, recursive = 0, ignore = 0, max_depth = 0, testing = 0;
                const char *name = NULL, *content = NULL, *type = NULL, *size = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], "-r", "--recursive"))
                        recursive = 1;
                    else if (arg_is(argv[j], "-n", "--name"))
                        name = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-c", "--content"))
                        content = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-i", "--ignore-case"))
                        ignore = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-T", "--type"))
                        type = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-s", "--size"))
                        size = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-d", "--max-depth"))
                    {
                        const char *value = option_value(argc, argv, &j);
                        if (value)
                        {
                            char *end = NULL;
                            long depth = strtol(value, &end, 10);
                            if (end != value && *end == '\0')
                                max_depth = (int)depth;
                        }
                    }
                }
                fossil_command_search(testing, help, recursive, name, content, ignore, type, size, max_depth);
            }
            else if (arg_is(command, NULL, "archive"))
            {
                int testing = 0, help = 0, create = 0, extract = 0, list = 0, progress = 0;
                const char *file = NULL, *compress = NULL, *exclude = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-c", "--create"))
                        create = 1;
                    else if (arg_is(argv[j], "-x", "--extract"))
                        extract = 1;
                    else if (arg_is(argv[j], "-l", "--list"))
                        list = 1;
                    else if (arg_is(argv[j], "-f", "--file"))
                        file = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-p", "--progress"))
                        progress = 1;
                    else if (arg_is(argv[j], "-C", "--compress"))
                        compress = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-X", "--exclude"))
                        exclude = option_value(argc, argv, &j);
                }
                fossil_command_archive(testing, help, create, extract, list, file, progress, compress, exclude);
            }
            else if (arg_is(command, NULL, "dedupe"))
            {
                int testing = 0, help = 0, hash = 0, delete_files = 0, link = 0, interactive = 0;
                const char *min_size = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-d", "--delete"))
                        delete_files = 1;
                    else if (arg_is(argv[j], NULL, "--hash") || arg_is(argv[j], "-H", NULL))
                        hash = 1;
                    else if (arg_is(argv[j], "-l", "--link"))
                        link = 1;
                    else if (arg_is(argv[j], "-i", "--interactive"))
                        interactive = 1;
                    else if (arg_is(argv[j], "-m", "--min-size"))
                        min_size = option_value(argc, argv, &j);
                }
                fossil_command_dedupe(testing, help, hash, delete_files, link, interactive, min_size);
            }
            else if (arg_is(command, NULL, "undo"))
            {
                int testing = 0, help = 0, last = 0, interactive = 0, list = 0;
                const char *file = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-l", "--last"))
                        last = 1;
                    else if (arg_is(argv[j], "-f", "--file"))
                        file = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-i", "--interactive"))
                        interactive = 1;
                    else if (arg_is(argv[j], "-L", "--list"))
                        list = 1;
                }
                fossil_command_undo(testing, help, last, file, interactive, list);
            }
            else if (arg_is(command, NULL, "rename"))
            {
                int testing = 0, help = 0, force = 0, interactive = 0, backup = 0, dry = 0;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-f", "--force"))
                        force = 1;
                    else if (arg_is(argv[j], "-i", "--interactive"))
                        interactive = 1;
                    else if (arg_is(argv[j], "-b", "--backup"))
                        backup = 1;
                    else if (arg_is(argv[j], "-n", "--dry-run"))
                        dry = 1;
                }
                if (!check_dangerous_targets(argc, argv, i, &force))
                    return false;
                fossil_command_rename(testing, help, force, interactive, backup, dry);
            }
            else if (arg_is(command, NULL, "remove"))
            {
                int testing = 0, help = 0, recursive = 0, force = 0, interactive = 0, trash = 0, wipe = 0, empty = 0;
                const char *larger = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-r", "--recursive"))
                        recursive = 1;
                    else if (arg_is(argv[j], "-f", "--force"))
                        force = 1;
                    else if (arg_is(argv[j], "-i", "--interactive"))
                        interactive = 1;
                    else if (arg_is(argv[j], "-t", "--trash"))
                        trash = 1;
                    else if (arg_is(argv[j], "-w", "--wipe"))
                        wipe = 1;
                    else if (arg_is(argv[j], "-l", "--larger-than"))
                        larger = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-e", "--empty"))
                        empty = 1;
                }
                if (!check_dangerous_targets(argc, argv, i, &force))
                    return false;
                fossil_command_remove(testing, help, recursive, force, interactive, trash, wipe, larger, empty);
            }
            else if (arg_is(command, NULL, "rewrite"))
            {
                int testing = 0, help = 0, append = 0, backup = 0, force = 0, permissions = 0;
                const char *encoding = NULL;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-a", "--append"))
                        append = 1;
                    else if (arg_is(argv[j], "-b", "--backup"))
                        backup = 1;
                    else if (arg_is(argv[j], "-f", "--force"))
                        force = 1;
                    else if (arg_is(argv[j], "-e", "--encoding"))
                        encoding = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-p", "--permissions"))
                        permissions = 1;
                }
                if (!check_dangerous_targets(argc, argv, i, &force))
                    return false;
                fossil_command_rewrite(testing, help, append, backup, force, encoding, permissions);
            }
            else if (arg_is(command, NULL, "split"))
            {
                const char *lines = NULL, *bytes = NULL, *prefix = NULL;
                int testing = 0, number = 0, recursive = 0, help = 0;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                    else if (arg_is(argv[j], NULL, "--testing"))
                        testing = 1;
                    else if (arg_is(argv[j], "-l", "--lines"))
                        lines = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-n", "--number"))
                        number = 1;
                    else if (arg_is(argv[j], "-b", "--bytes"))
                        bytes = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-p", "--prefix"))
                        prefix = option_value(argc, argv, &j);
                    else if (arg_is(argv[j], "-r", "--recursive"))
                        recursive = 1;
                }
                fossil_command_splite(testing, help, lines, number, bytes, prefix, recursive);
            }
            else if (arg_is(command, NULL, "tui"))
            {
                int help = 0;
                for (int j = i + 1; j < argc; ++j)
                {
                    if (arg_is(argv[j], "-h", "--help"))
                        help = 1;
                }
                fossil_command_tui(help, argv[0]);
            }
            i = argc;
        }
        //
        else
        {
            fossil_ti_reason_t reason = {0};
            const char *suggested = fossil_it_magic_suggest_command(argv[i], valid_commands, num_commands, &reason);
            fossil_ti_autorecovery_t recovery = {0};
            fossil_it_magic_autorecovery_token(argv[i], valid_commands, num_commands, &recovery);
            if (suggested)
                fossil_io_printf("{red}Unknown command: %s{reset}\n{yellow}Did you mean: %s? (confidence %.2f){reset}\n",
                                 argv[i], suggested, recovery.first_best_confidence);
            else
            {
                fossil_io_printf("{red}Unknown command: %s{reset}\n", argv[i]);
                if (access(argv[i], F_OK) != 0)
                {
                    fossil_ti_path_suggestion_set_t paths = {0};
                    fossil_it_magic_path_suggest(argv[i], ".", &paths);
                    for (int j = 0; j < paths.count && j < 3; ++j)
                        fossil_io_printf("{yellow}Possible path: %s (similarity %.2f){reset}\n",
                                         paths.list[j].candidate_path, paths.list[j].similarity_score);
                }
            }
            return false;
        }
    }
    return true;
}
