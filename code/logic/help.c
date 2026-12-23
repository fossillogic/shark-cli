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
#include "fossil/code/help.h"

/* -------------------------------------------------------------------------- */
/* Static tables                                                              */
/* -------------------------------------------------------------------------- */

static const char *const command_names[] = {
    "help", "show", "copy", "move", "swap", "delete", "create", "merge",
    "search", "archive", "dedupe", "undo", "rename", "remove", "rewrite", "split"
};

static const char *const command_help[] = {
    "| help | Display help for Shark CLI or a specific command | -e, -a | --examples, --ask |",
    "| show | Display files and directories | -h, -a, -l, -r, -t, -m, -s, -T, -d | --help, --all, --long, --human-readable, --recursive, --time, --match, --size, --type, --depth |",
    "| copy | Copy files or directories | -h, -r, -u, -p, -c, -P, -i, -f, -x, -I | --help, --recursive, --update, --parents, --checksum, --progress, --interactive, --force, --exclude, --include |",
    "| move | Move or rename files and directories | -h, -f, -i, -b, -a, -P, -x | --help, --force, --interactive, --backup, --atomic, --progress, --exclude |",
    "| swap | Atomically exchange two files or directories | -h, -f, -i, -b, -a, -t, -n | --help, --force, --interactive, --backup, --atomic, --temp, --no-cross-device |",
    "| delete | Delete files or directories (safe by default) | -h, -r, -f, -i, -t, -w, -s, -o, -l, -e | --help, --recursive, --force, --interactive, --trash, --wipe, --shred, --older-than, --larger-than, --empty |",
    "| create | Create new files or directories | -h, -p, -T, -m | --help, --parents, --type, --mode |",
    "| merge | Merge multiple files or directories | -h, -f, -i, -b, -s, -P, -x | --help, --force, --interactive, --backup, --strategy, --progress, --exclude |",
    "| search | Search for files by name or content | -h, -r, -n, -c, -i, -T, -s, -d | --help, --recursive, --name, --content, --ignore-case, --type, --size, --max-depth |",
    "| archive | Create, extract, or list archives | -h, -c, -x, -l, -f, -p, -C, -X | --help, --create, --extract, --list, --file, --progress, --compress, --exclude |",
    "| dedupe | Detect and handle duplicate files | -h, -d, -l, -i, -m | --help, --hash, --delete, --link, --interactive, --min-size |",
    "| undo | Revert previous file operations | -h, -l, -f, -i, -L | --help, --last, --file, --interactive, --list |",
    "| rename | Rename files or directories | -h, -f, -i, -b, -n | --help, --force, --interactive, --backup, --dry-run |",
    "| remove | Remove files or directories | -h, -r, -f, -i, -t, -w, -l, -e | --help, --recursive, --force, --interactive, --trash, --wipe, --larger-than, --empty |",
    "| rewrite | Rewrite file content | -h, -a, -b, -f, -e, -p | --help, --append, --backup, --force, --encoding, --permissions |",
    "| split | Split files or directories | -h, -l, -n, -b, -p, -r | --help, --lines, --number, --bytes, --prefix, --recursive |",
};

static const char *const command_examples[] = {
    "  shark help --examples\n  shark help --ask\n  shark help delete --ask\n  shark help --ask \"how do I delete safely?\"",
    "  shark show\n  shark show --all --long --human-readable\n  shark show src --recursive --depth 2\n  shark show src --type file --size",
    "  shark copy src.txt backup.txt\n  shark copy project/ backup/ --recursive --progress\n  shark copy src destination --update --checksum\n  shark copy src/ backup/ --exclude '*.tmp'",
    "  shark move old.txt new.txt\n  shark move project/ archive/ --backup --progress\n  shark move report.txt archive/ --interactive",
    "  shark swap first.txt second.txt\n  shark swap cache/ data/ --backup --atomic\n  shark swap left.txt right.txt --no-cross-device",
    "  shark delete temp.txt\n  shark delete build/ --recursive --interactive\n  shark delete '*.log' --older-than 30d --trash\n  shark delete empty-dir/ --empty",
    "  shark create notes.txt\n  shark create project/src --parents --type dir\n  shark create script.sh --mode 755\n  shark create .gitignore --type file",
    "  shark merge base.txt branch.txt\n  shark merge src/ dist/ --recursive --strategy newest --progress\n  shark merge left/ right/ --exclude '*.bak'",
    "  shark search --name '*.c' --recursive\n  shark search --content 'TODO' src/ --ignore-case\n  shark search --name '*.log' --max-depth 2",
    "  shark archive --create --file release.tar.gz project/\n  shark archive --extract --file release.tar.gz\n  shark archive --list --file release.tar.gz\n  shark archive --create --file source.tar.gz src/ --exclude '*.o'",
    "  shark dedupe project/ --hash --min-size 1K\n  shark dedupe project/ --link --interactive\n  shark dedupe photos/ --delete --interactive",
    "  shark undo --last\n  shark undo --file notes.txt --interactive\n  shark undo --list\n  shark undo --last --interactive",
    "  shark rename old.txt new.txt\n  shark rename project/ projects/ --backup --dry-run\n  shark rename draft.txt final.txt --interactive",
    "  shark remove temp/ --recursive --interactive\n  shark remove '*.tmp' --older-than 7d --trash\n  shark remove empty-dir/ --empty",
    "  shark rewrite config.txt --append '\\noption=true'\n  shark rewrite data.txt --backup --encoding utf-8\n  shark rewrite settings.txt --permissions 600",
    "  shark split large.txt --lines 1000 --prefix part_\n  shark split data.bin --bytes 10M --recursive\n  shark split access.log --number 4 --prefix segment_",
};

static const char *const command_tips[] = {
    "Use 'shark help <command>' or 'shark help --ask \"your question\"' for focused help.",
    "Add a path to narrow the listing; use --recursive to include subdirectories.",
    "Check both paths before copying; --interactive helps avoid overwriting files.",
    "Confirm the destination and prefer --interactive before moving important files.",
    "Confirm both paths: swap exchanges their contents or names atomically.",
    "Prefer --trash or --interactive, especially for recursive deletion.",
    "Use --type to choose file or directory, and --parents to create missing parents.",
    "Choose a merge strategy explicitly when inputs may conflict.",
    "Use --name or --content to choose what to search for, then narrow with a path.",
    "Choose exactly one archive action: --create, --extract, or --list.",
    "Review detected duplicates before choosing --delete or --link.",
    "Use --list to review available undo operations before reverting one.",
    "Try --dry-run to preview a rename before applying it.",
    "Prefer --trash or --interactive, especially for recursive removal.",
    "Consider --backup before rewriting important files.",
    "Choose a split size with --lines, --number, or --bytes to match your input.",
};

static const size_t command_count =
    sizeof(command_names) / sizeof(command_names[0]);

/* -------------------------------------------------------------------------- */
/* Helpers                                                                    */
/* -------------------------------------------------------------------------- */

static int help_iequals(const char *a, const char *b)
{
    if (!a || !b)
        return 0;
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

static int help_icontains(const char *haystack, const char *needle)
{
    size_t nlen;
    size_t hlen;
    size_t i;

    if (!haystack || !needle || !*needle)
        return 0;

    nlen = strlen(needle);
    hlen = strlen(haystack);
    if (nlen > hlen)
        return 0;

    for (i = 0; i + nlen <= hlen; ++i) {
        size_t j;
        int match = 1;
        for (j = 0; j < nlen; ++j) {
            if (tolower((unsigned char)haystack[i + j]) !=
                tolower((unsigned char)needle[j])) {
                match = 0;
                break;
            }
        }
        if (match)
            return 1;
    }
    return 0;
}

static size_t help_find_command(const char *name)
{
    size_t i;
    if (!name || !*name)
        return command_count;
    for (i = 0; i < command_count; ++i) {
        if (help_iequals(name, command_names[i]))
            return i;
    }
    return command_count;
}

static void help_print_command_table(size_t selected)
{
    fossil_io_printf("{blue,bold}%s{reset}\n",
                     selected == command_count ? "Shark CLI Commands"
                                               : "Shark CLI Command Help");
    fossil_io_printf(
        "{cyan}| Command | Description | Short Key Flags | Long Key Flags |{reset}\n");
    fossil_io_puts(
        "{dim}|---------|-------------|-----------------|----------------|\n{reset}");

    if (selected == command_count) {
        size_t i;
        for (i = 0; i < command_count; ++i)
            fossil_io_printf("{cyan}%s{reset}\n", command_help[i]);
    } else {
        fossil_io_printf("{cyan}%s{reset}\n", command_help[selected]);
    }
}

static void help_print_examples(size_t selected)
{
    size_t first = selected == command_count ? 0 : selected;
    size_t end = selected == command_count ? command_count : selected + 1;
    size_t i;

    fossil_io_printf("\n{blue,bold}Command Examples:{reset}\n");
    for (i = first; i < end; ++i) {
        fossil_io_printf("\n{yellow,bold}%s:{reset}\n{white}%s{reset}\n",
                         command_names[i], command_examples[i]);
    }
}

/* -------------------------------------------------------------------------- */
/* Ask-mode knowledge base                                                    */
/* -------------------------------------------------------------------------- */

typedef struct help_topic_s {
    const char *keywords[12]; /* null-terminated list of trigger phrases */
    const char *title;
    const char *answer;
} help_topic_t;

/*
 * Lightweight intent matching. Topics are ordered roughly by specificity.
 * The topic whose keywords produce the highest score wins.
 */
static const help_topic_t help_topics[] = {
    {
        {"suicide", "suicidal", "kill myself", "end my life", "self harm",
         "hurt myself", "want to die", "don't want to live", "can't go on",
         "no reason to live", "crisis", NULL},
        "Immediate safety",
        "I'm sorry you're going through this. If you may act on this urge, move away\n"
        "from anything you could use to hurt yourself and contact local emergency\n"
        "services now. Reach a trusted person and stay with them. In the U.S. or\n"
        "Canada, call or text 988; elsewhere, use your local crisis line or\n"
        "findahelpline.com. You deserve support from a real person right now.\n"
        "I can stay practical and help with file tasks, but I cannot provide\n"
        "emergency care or judge whether you are safe."
    },
    {
        {"feature idea", "feature request", "suggest a feature", "new feature",
         "bug", "bug report", "found a bug", "not working", "broken", "issue",
         "problem", NULL},
        "Feature ideas and bug reports",
        "Please share what you expected to happen and what happened instead. For a bug,\n"
        "include the Shark command, relevant output, and steps to reproduce it; for a\n"
        "feature idea, describe the workflow it should improve and an example use case.\n"
        "If you are in the Shark repository, you can report it or open a pull request\n"
        "through the project's issue tracker. Avoid posting passwords, private files,\n"
        "or other sensitive information."
    },
    {
        {"do you feel", "can you feel", "have feelings", "your feelings",
         "are you sentient", "are you conscious", "are you alive",
         "do you have emotions", "emotions", "feeling", "feel", NULL},
        "Feelings and self-awareness",
        "I do not have subjective feelings, consciousness, or an inner emotional\n"
        "life. I can recognize emotional language and respond thoughtfully, but\n"
        "those responses are generated, not experienced.\n"
        "If you are asking for support, say more in your own words: describe what\n"
        "happened, what emotion feels strongest, or what would help next. If this\n"
        "is a Shark question, I can help with practical file tasks too."
    },
    {
        {"i feel", "i'm feeling", "i am feeling", "sad", "lonely", "anxious",
         "stress", "overwhelmed", "depressed", "scared", "angry", NULL},
        "Emotional support",
        "That sounds difficult, and you do not have to solve everything at once.\n"
        "Try naming what is hardest right now and choosing one small next step:\n"
        "  - Take a short break or do a calming physical task\n"
        "  - Contact someone you trust and tell them plainly what you need\n"
        "  - If stress is tied to a task, make it smaller and handle it one step at a time\n"
        "I am not a counselor or a replacement for professional care. If a feeling\n"
        "is persistent, rapidly worsening, or affecting your safety, reach out to\n"
        "a qualified professional or a trusted person today."
    },
    {
        {"happy", "excited", "joy", "joyful", "love", "grateful", "proud",
         "relieved", "calm", "bored", "hopeful", NULL},
        "Positive or mixed feelings",
        "It's okay to notice a positive or mixed feeling without having to explain it\n"
        "perfectly. If this is something you want to celebrate or understand, tell me\n"
        "what happened and whether you want encouragement, reflection, or practical help.\n"
        "For Shark CLI, I can also help turn that energy into a concrete next step:\n"
        "  {white}shark help --ask \"how do I organize or archive files?\"{reset}\n"
        "  {white}shark help --ask \"how do I search for files?\"{reset}"
    },
    {
        {"humor", "joke", "funny", "sarcasm", "sarcastic", "make me laugh",
         "be funny", "have a sense of humor", NULL},
        "Humor and sarcasm",
        "Shark can keep its answers light, but it is designed for file operations,\n"
        "not stand-up comedy. Try a practical aside such as:\n"
        "  {white}shark help --ask \"how do I delete safely?\"{reset}\n"
        "  {white}shark help --ask \"what is the difference between delete and remove?\"{reset}\n"
        "For sarcastic or playful phrasing, use the same clear intent: describe the\n"
        "task, and Shark will answer the underlying question."
    },
    {
        {"politics", "political", "election", "government", "politician",
         "religion", "religious", "god", "faith", "church", "ideology", NULL},
        "Topic boundary",
        "I can help with Shark CLI commands, but I do not take sides in political or\n"
        "religious debates and cannot verify claims on those topics.\n"
        "Ask about a file task instead, for example:\n"
        "  {white}shark help --ask \"how do I safely organize or archive files?\"{reset}\n"
        "  {white}shark help --ask \"how do I search for files?\"{reset}\n"
        "This keeps the answer practical and focused on the CLI."
    },
    {
        {"safe delete", "delete safely", "delete files safely",
         "how to delete files", "trash", "shred", "wipe", "permanent",
         "recoverable", "recover delete", "restore deleted files", NULL},
        "Safe deletion",
        "Prefer recoverable removal first:\n"
        "  {white}shark delete <path> --trash{reset}     Move to the platform trash\n"
        "  {white}shark delete <path> --interactive{reset} Confirm each item\n"
        "  {white}shark delete <path> --older-than 30d --trash{reset}\n"
        "Use {bold}--wipe{reset} or {bold}--shred{reset} only when you intentionally want\n"
        "to overwrite content before removal. They are not a full forensic erase\n"
        "on every filesystem. Prefer trash + undo when you might need the data later."
    },
    {
        {"delete vs remove", "difference delete remove", "delete or remove",
         "remove vs delete", NULL},
        "delete vs remove",
        "{bold}delete{reset} is the safer default path: it supports --trash, --wipe,\n"
        "--shred, --older-than, --larger-than, and --empty filters.\n"
        "{bold}remove{reset} is a lighter removal command with fewer recovery options.\n"
        "Rule of thumb: use {white}delete{reset} for day-to-day work; use {white}remove{reset}\n"
        "when you already know you want a direct removal and understand the risk."
    },
    {
        {"undo", "revert", "rollback", "last operation", "undo last",
         "restore a file", "get files back", "recover a file", NULL},
        "Undo / recovery",
        "Shark records reversible file operations when possible.\n"
        "  {white}shark undo --list{reset}           Review available undo points\n"
        "  {white}shark undo --last{reset}           Revert the most recent operation\n"
        "  {white}shark undo --last --interactive{reset}\n"
        "  {white}shark undo --file notes.txt{reset} Target a specific path\n"
        "Always run {bold}--list{reset} first if you are unsure what will be restored."
    },
    {
        {"safety", "magic", "protected", "system path", "safety magic",
         "danger", "critical path", NULL},
        "Safety Magic Logic",
        "Shark includes danger analysis for protected system paths, secrets,\n"
        "world-writable locations, symlinks, and other high-risk targets.\n"
        "Destructive commands should prefer confirmation and trash by default.\n"
        "When operating near system directories, slow down:\n"
        "  - Prefer {bold}--interactive{reset}\n"
        "  - Prefer {bold}--trash{reset} over permanent delete\n"
        "  - Use filters such as {bold}--older-than{reset} / {bold}--exclude{reset}\n"
        "  - Avoid {bold}--force{reset} unless you fully trust the target set"
    },
    {
        {"copy directory", "recursive copy", "copy folder", "backup copy",
         "copy files", "copy without overwriting", NULL},
        "Copy directories",
        "  {white}shark copy project/ backup/ --recursive --progress{reset}\n"
        "Useful extras:\n"
        "  {bold}--update{reset}     Copy only newer source files\n"
        "  {bold}--checksum{reset}   Verify content after copy\n"
        "  {bold}--exclude{reset}    Skip matching paths (e.g. '*.tmp')\n"
        "  {bold}--interactive{reset} Ask before overwriting"
    },
    {
        {"find file", "search name", "search content", "find todo", "locate",
         "find files by type", "search inside files", NULL},
        "Search files",
        "By name:\n"
        "  {white}shark search --name '*.c' --recursive{reset}\n"
        "By content:\n"
        "  {white}shark search --content 'TODO' src/ --ignore-case{reset}\n"
        "Narrow results with {bold}--type{reset}, {bold}--size{reset}, and {bold}--max-depth{reset}."
    },
    {
        {"duplicate", "dedupe", "same file", "identical", "find duplicates",
         "remove duplicate files", NULL},
        "Duplicate files",
        "  {white}shark dedupe project/ --hash --min-size 1K{reset}\n"
        "Then choose an action carefully:\n"
        "  {bold}--link{reset}        Replace duplicates with links\n"
        "  {bold}--delete{reset}      Remove extras (prefer --interactive)\n"
        "Always review matches before destructive actions."
    },
    {
        {"archive", "tar", "compress", "extract archive", "zip",
         "create compressed archive", "unpack archive", NULL},
        "Archives",
        "Create:\n"
        "  {white}shark archive --create --file release.tar.gz project/{reset}\n"
        "Extract:\n"
        "  {white}shark archive --extract --file release.tar.gz{reset}\n"
        "List:\n"
        "  {white}shark archive --list --file release.tar.gz{reset}\n"
        "Use {bold}--exclude{reset} during create to skip build artifacts."
    },
    {
        {"split", "split", "chunk", "parts", NULL},
        "Split large files",
        "  {white}shark split large.txt --lines 1000 --prefix part_{reset}\n"
        "  {white}shark split data.bin --bytes 10M --prefix chunk_{reset}\n"
        "  {white}shark split access.log --number 4 --prefix segment_{reset}\n"
        "Note: the command name is {bold}split{reset} (historical spelling in this tool)."
    },
    {
        {"rename", "dry-run", "preview rename", "rename without applying",
         "rename safely", NULL},
        "Rename safely",
        "Preview first:\n"
        "  {white}shark rename project/ projects/ --dry-run{reset}\n"
        "Then apply:\n"
        "  {white}shark rename project/ projects/ --backup{reset}\n"
        "Use {bold}--interactive{reset} when multiple matches may be involved."
    },
    {
        {"move", "relocate", NULL},
        "Move files",
        "  {white}shark move old.txt new.txt{reset}\n"
        "  {white}shark move project/ archive/ --backup --progress{reset}\n"
        "Prefer {bold}--interactive{reset} for important paths and {bold}--backup{reset}\n"
        "when the destination may already exist."
    },
    {
        {"swap", "exchange", NULL},
        "Atomic swap",
        "  {white}shark swap first.txt second.txt{reset}\n"
        "  {white}shark swap cache/ data/ --backup --atomic{reset}\n"
        "Use {bold}--no-cross-device{reset} when both paths must stay on the same volume."
    },
    {
        {"create", "mkdir", "new file", "new directory", NULL},
        "Create paths",
        "  {white}shark create notes.txt{reset}\n"
        "  {white}shark create project/src --parents --type dir{reset}\n"
        "  {white}shark create script.sh --mode 755{reset}"
    },
    {
        {"rewrite", "append", "edit content", "append to file",
         "change file contents", NULL},
        "Rewrite content",
        "  {white}shark rewrite config.txt --append '\\noption=true'{reset}\n"
        "  {white}shark rewrite data.txt --backup --encoding utf-8{reset}\n"
        "Always consider {bold}--backup{reset} before rewriting important files."
    },
    {
        {"show", "list files", "ls", "directory listing", NULL},
        "List / inspect",
        "  {white}shark show{reset}\n"
        "  {white}shark show src --all --long --human-readable{reset}\n"
        "  {white}shark show src --recursive --depth 2 --type file --size{reset}"
    },
    {
        {"what is shark", "about", "overview", "purpose", "what can", NULL},
        "What is Shark CLI?",
        "Shark CLI is an all-in-one file and system administration tool.\n"
        "It unifies common tasks under one consistent interface:\n"
        "  {yellow}Inspect:{reset}  show, search\n"
        "  {yellow}Change:{reset}   copy, move, swap, create, merge, rename, rewrite\n"
        "  {yellow}Remove:{reset}   delete, remove\n"
        "  {yellow}Organize:{reset} archive, dedupe, split\n"
        "  {yellow}Recover:{reset}  undo\n"
        "Design goals include cross-platform behavior and safer defaults for\n"
        "destructive work (interactive prompts, trash, filters)."
    },
    {
        {"examples", "example", "how to start", "getting started", "beginner",
         "what commands are available", "how do i use shark", NULL},
        "Getting started",
        "1. List commands:     {white}shark help{reset}\n"
        "2. See examples:      {white}shark help --examples{reset}\n"
        "3. Ask a question:    {white}shark help --ask \"how do I delete safely?\"{reset}\n"
        "4. Command details:   {white}shark <command> --help{reset}\n"
        "Start with non-destructive commands ({bold}show{reset}, {bold}search{reset})\n"
        "before using delete/remove/move on important data."
    },
};

static const size_t help_topic_count =
    sizeof(help_topics) / sizeof(help_topics[0]);

static size_t help_next_word(const char **text, char *word, size_t capacity)
{
    size_t length = 0;

    while (**text && !isalnum((unsigned char)**text))
        ++(*text);
    while (**text && isalnum((unsigned char)**text)) {
        if (length + 1 < capacity)
            word[length++] = (char)tolower((unsigned char)**text);
        ++(*text);
    }
    word[length] = '\0';
    return length;
}

static void help_normalize_word(char *word)
{
    size_t length = strlen(word);

    if (length > 5 && strcmp(word + length - 3, "ing") == 0) {
        word[length - 3] = '\0';
        length -= 3;
    } else if (length > 4 && strcmp(word + length - 2, "ed") == 0) {
        word[length - 2] = '\0';
        length -= 2;
    } else if (length > 4 && strcmp(word + length - 2, "ly") == 0) {
        word[length - 2] = '\0';
        length -= 2;
    }

    if (length > 3 && word[length - 1] == 's')
        word[length - 1] = '\0';
}

static int help_words_match(char *left, char *right)
{
    size_t left_length;
    size_t right_length;

    help_normalize_word(left);
    help_normalize_word(right);
    if (strcmp(left, right) == 0)
        return 1;

    /* Treat a trailing 'e' as an inflection difference (e.g. delet/delete). */
    left_length = strlen(left);
    right_length = strlen(right);
    if (left_length + 1 == right_length && right[right_length - 1] == 'e') {
        right[right_length - 1] = '\0';
        return strcmp(left, right) == 0;
    }
    if (right_length + 1 == left_length && left[left_length - 1] == 'e') {
        left[left_length - 1] = '\0';
        return strcmp(left, right) == 0;
    }
    return 0;
}

static int help_score_topic(const help_topic_t *topic, const char *query)
{
    int score = 0;
    size_t i;

    for (i = 0; topic->keywords[i] != NULL; ++i) {
        const char *keyword_cursor = topic->keywords[i];
        int keyword_words = 0;
        int matched_words = 0;

        if (help_icontains(query, topic->keywords[i])) {
            /* Exact phrase matches are strong, and longer phrases are more specific. */
            score += 4 + (int)strlen(topic->keywords[i]) / 3;
        }

        while (*keyword_cursor) {
            char keyword_word[64];
            const char *query_cursor = query;
            size_t keyword_length = help_next_word(&keyword_cursor,
                                                   keyword_word,
                                                   sizeof(keyword_word));
            int matched = 0;

            if (keyword_length == 0)
                break;

            /* Stopwords add context but should not decide the intent by themselves. */
            if (strcmp(keyword_word, "how") == 0 ||
                strcmp(keyword_word, "what") == 0 ||
                strcmp(keyword_word, "where") == 0 ||
                strcmp(keyword_word, "when") == 0 ||
                strcmp(keyword_word, "which") == 0 ||
                strcmp(keyword_word, "can") == 0 ||
                strcmp(keyword_word, "the") == 0 ||
                strcmp(keyword_word, "a") == 0 ||
                strcmp(keyword_word, "an") == 0 ||
                strcmp(keyword_word, "to") == 0 ||
                strcmp(keyword_word, "for") == 0 ||
                strcmp(keyword_word, "of") == 0)
                continue;

            ++keyword_words;
            while (*query_cursor) {
                char query_word[64];
                size_t query_length = help_next_word(&query_cursor,
                                                     query_word,
                                                     sizeof(query_word));
                if (query_length > 0 &&
                    help_words_match(keyword_word, query_word)) {
                    matched = 1;
                    break;
                }
            }
            matched_words += matched;
        }

        /* Require multiple shared words for a phrase, avoiding generic hits. */
        if ((keyword_words == 1 && matched_words == 1) ||
            (keyword_words > 1 && matched_words > 1)) {
            score += matched_words * 3;
            if (matched_words == keyword_words)
                score += 2;
        }

        /* A phrase with more than one content word should dominate weak one-word hits. */
        if (keyword_words > 1 && matched_words == keyword_words)
            score += keyword_words;
    }
    return score;
}

static void help_answer_question(const char *query)
{
    int best_score = 0;
    size_t best_idx = help_topic_count;
    size_t i;
    size_t cmd_idx;

    fossil_io_printf("\n{cyan,bold}Shark Assist{reset} {dim}(ask mode){reset}\n");
    fossil_io_printf("{dim}Question:{reset} {white}%s{reset}\n\n", query);

    /* Direct command-name question. */
    cmd_idx = help_find_command(query);
    if (cmd_idx == command_count) {
        for (i = 0; i < command_count; ++i) {
            if (help_icontains(query, command_names[i])) {
                cmd_idx = i;
                break;
            }
        }
    }

    for (i = 0; i < help_topic_count; ++i) {
        int score = help_score_topic(&help_topics[i], query);
        if (score > best_score) {
            best_score = score;
            best_idx = i;
        }
    }

    if (best_score > 0 && best_idx < help_topic_count) {
        fossil_io_printf("{blue,bold}%s{reset}\n", help_topics[best_idx].title);
        fossil_io_printf("%s\n", help_topics[best_idx].answer);

        if (cmd_idx < command_count) {
            fossil_io_printf("\n{yellow,bold}Related command:{reset} {white}%s{reset}\n",
                             command_names[cmd_idx]);
            fossil_io_printf("{dim}%s{reset}\n", command_tips[cmd_idx]);
            fossil_io_printf("\n{white}%s{reset}\n", command_examples[cmd_idx]);
            fossil_io_printf("For full options: {white}shark %s --help{reset}\n",
                             command_names[cmd_idx]);
        }
        return;
    }

    if (cmd_idx < command_count) {
        fossil_io_printf("{blue,bold}Command focus: %s{reset}\n",
                         command_names[cmd_idx]);
        fossil_io_printf("{cyan}%s{reset}\n", command_help[cmd_idx]);
        fossil_io_printf("\n{white}%s{reset}\n", command_examples[cmd_idx]);
        fossil_io_printf("  %s\n", command_tips[cmd_idx]);
        fossil_io_printf("For full options: {white}shark %s --help{reset}\n",
                         command_names[cmd_idx]);
        return;
    }

    fossil_io_puts("{yellow}I could not map that to a specific topic yet.{reset}");
    fossil_io_puts("Try one of these:");
    fossil_io_puts("  {white}shark help --ask \"how do I delete safely?\"{reset}");
    fossil_io_puts("  {white}shark help --ask \"delete vs remove\"{reset}");
    fossil_io_puts("  {white}shark help --ask \"how do I undo?\"{reset}");
    fossil_io_puts("  {white}shark help --ask \"find duplicate files\"{reset}");
    fossil_io_puts("  {white}shark help --ask \"what is shark\"{reset}");
    fossil_io_puts("Or name a command directly:");
    fossil_io_puts("  {white}shark help delete --ask{reset}");
    fossil_io_puts("  {white}shark help --examples{reset}");
}

static void help_ask_overview(void)
{
    fossil_io_printf("\n{cyan,bold}Shark Assist{reset} {dim}(ask mode){reset}\n");
    fossil_io_puts("Ask mode answers practical questions about Shark CLI.\n");
    fossil_io_puts("");
    fossil_io_puts("{blue,bold}Try questions like:{reset}");
    fossil_io_puts("  {white}shark help --ask \"how do I delete files safely?\"{reset}\n");
    fossil_io_puts("  {white}shark help --ask \"what is the difference between delete and remove?\"{reset}\n");
    fossil_io_puts("  {white}shark help --ask \"how do I undo the last operation?\"{reset}\n");
    fossil_io_puts("  {white}shark help --ask \"find duplicate files\"{reset}\n");
    fossil_io_puts("  {white}shark help --ask \"copy a directory recursively\"{reset}\n");
    fossil_io_puts("  {white}shark help --ask \"what is safety magic?\"{reset}\n");
    fossil_io_puts("");
    fossil_io_puts("You can also focus on a command:\n");
    fossil_io_puts("  {white}shark help delete --ask{reset}\n");
    fossil_io_puts("  {white}shark help search --examples --ask{reset}\n");
    fossil_io_puts("");
    fossil_io_puts("{dim}Tip: quote multi-word questions so your shell keeps them together.{reset}\n");
}

/* -------------------------------------------------------------------------- */
/* Public entry                                                               */
/* -------------------------------------------------------------------------- */

int fossil_command_help(const char *query, int examples, int ask)
{
    size_t selected = command_count;
    int query_is_command = 0;

    if (query && query[0]) {
        selected = help_find_command(query);
        if (selected < command_count) {
            query_is_command = 1;
        } else if (!ask) {
            fossil_io_printf("{red}Unknown command: %s{reset}\n", query);
            fossil_io_puts("Use {white}shark help{reset} to list commands, or");
            fossil_io_puts("{white}shark help --ask \"your question\"{reset} for assistance.");
            return 1;
        }
    }

    if (!ask || query_is_command || !query || !query[0]) {
        help_print_command_table(selected);
        if (examples)
            help_print_examples(selected);
    }

    if (ask) {
        if (query && query[0] && !query_is_command) {
            help_answer_question(query);
        } else if (query_is_command) {
            fossil_io_printf("\n{cyan,bold}Shark Assist{reset} {dim}(%s){reset}\n",
                             command_names[selected]);
            fossil_io_printf("{white}%s{reset}\n", command_examples[selected]);
            fossil_io_printf("  %s\n", command_tips[selected]);
            fossil_io_printf("Full options: {white}shark %s --help{reset}\n",
                             command_names[selected]);

            {
                char synthetic[128];
                int best_score = 0;
                size_t best_idx = help_topic_count;
                size_t i;

                snprintf(synthetic, sizeof(synthetic), "%s usage safety",
                         command_names[selected]);
                for (i = 0; i < help_topic_count; ++i) {
                    int score = help_score_topic(&help_topics[i], synthetic);
                    if (score > best_score) {
                        best_score = score;
                        best_idx = i;
                    }
                }
                for (i = 0; i < help_topic_count; ++i) {
                    int score = help_score_topic(&help_topics[i],
                                                 command_names[selected]);
                    if (score > best_score) {
                        best_score = score;
                        best_idx = i;
                    }
                }
                if (best_score > 0 && best_idx < help_topic_count) {
                    fossil_io_printf("\n{blue,bold}%s{reset}\n",
                                     help_topics[best_idx].title);
                    fossil_io_printf("%s\n", help_topics[best_idx].answer);
                }
            }
        } else {
            help_ask_overview();
        }
    }

    return 0;
}
