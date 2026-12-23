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
#include "fossil/code/tui.h"
#include "fossil/code/magic.h"
#include "fossil/code/commands.h"

#include "fossil/fi/framework.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#include <process.h>
#define shark_isatty _isatty
#define SHARK_STDOUT_FILENO 1
#else
#include <unistd.h>
#include <sys/wait.h>
#define shark_isatty isatty
#define SHARK_STDOUT_FILENO STDOUT_FILENO
#endif

/* -------------------------------------------------------------------------- */
/* Limits                                                                     */
/* -------------------------------------------------------------------------- */

#define SHARK_TUI_MAX_ARGS     64
#define SHARK_TUI_ARG_LEN     512
#define SHARK_TUI_LINE_LEN   1024
#define SHARK_TUI_STATUS_LEN  160

/* -------------------------------------------------------------------------- */
/* Fossil Fi session (alt-screen + raw + double buffer)                       */
/* -------------------------------------------------------------------------- */

typedef struct {
    fossil_fi_terminal_t term;
    fossil_fi_screen_t   screen;
    int                  active;
} shark_fi_session_t;

static shark_fi_session_t g_session;
static int                g_progress_active;

static int shark_fi_session_begin(void)
{
    if (g_session.active)
        return 0;

    memset(&g_session, 0, sizeof(g_session));
    if (fossil_fi_terminal_init(&g_session.term) != 0)
        return -1;
    if (fossil_fi_terminal_set_raw(&g_session.term, true) != 0)
        goto fail;
    if (fossil_fi_terminal_set_alt_screen(&g_session.term, true) != 0)
        goto fail;
    if (fossil_fi_screen_create(&g_session.screen, &g_session.term) != 0)
        goto fail;

    g_session.active = 1;
    return 0;

fail:
    fossil_fi_terminal_set_alt_screen(&g_session.term, false);
    fossil_fi_terminal_set_raw(&g_session.term, false);
    fossil_fi_terminal_shutdown(&g_session.term);
    memset(&g_session, 0, sizeof(g_session));
    return -1;
}

static void shark_fi_session_end(void)
{
    if (!g_session.active)
        return;

    fossil_fi_screen_destroy(&g_session.screen);
    fossil_fi_terminal_set_alt_screen(&g_session.term, false);
    fossil_fi_terminal_set_raw(&g_session.term, false);
    fossil_fi_terminal_shutdown(&g_session.term);
    memset(&g_session, 0, sizeof(g_session));
}

/*
 * Fully tear down the Fi session so fossil_io / confirms / child processes
 * see a normal terminal. Call shark_fi_session_begin() again to return.
 */
static void shark_fi_session_suspend(void)
{
    shark_fi_session_end();
}

static int shark_fi_session_resume(void)
{
    return shark_fi_session_begin();
}

/* -------------------------------------------------------------------------- */
/* TTY + progress + confirm (public API)                                      */
/* -------------------------------------------------------------------------- */

int shark_tui_available(void)
{
    return shark_isatty(SHARK_STDOUT_FILENO) ? 1 : 0;
}

void shark_tui_progress(int percent)
{
    if (!shark_tui_available())
        return;
    if (percent < 0)
        percent = 0;
    if (percent > 100)
        percent = 100;
    /* Compatibility adapter — fine for non-fullscreen command paths. */
    fossil_fi_widget_show_progress(percent);
    g_progress_active = 1;
}

void shark_tui_progress_done(void)
{
    if (!g_progress_active)
        return;
    fossil_fi_widget_show_progress(100);
    fputc('\n', stdout);
    fflush(stdout);
    g_progress_active = 0;
}

static void shark_tui_trim(char *s)
{
    char *end;
    if (!s)
        return;
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r')
        memmove(s, s + 1, strlen(s));
    end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' ||
                       end[-1] == '\n' || end[-1] == '\r'))
        *--end = '\0';
}

static int shark_tui_confirm_fgets(const char *prompt)
{
    char line[32];
    fossil_io_printf("{cyan}%s [y/N]:{reset} ", prompt ? prompt : "Confirm?");
    if (!fgets(line, sizeof(line), stdin))
        return 0;
    return (line[0] == 'y' || line[0] == 'Y');
}

/**
 * Modal Yes/No/Cancel-style dialog on a Fi session.
 * Returns 1 for OK/Yes, 0 for Cancel/No/Esc/failure.
 */
static int shark_tui_modal_dialog(const char *title, const char *message,
                                  fossil_fi_dialog_buttons_t buttons)
{
    fossil_fi_widget_t dlg;
    fossil_fi_event_t ev;
    int rows, cols, w, h, x, y;
    int own_session = 0;
    int accepted = 0;

    if (!shark_tui_available())
        return shark_tui_confirm_fgets(message ? message : title);

    if (!g_session.active) {
        if (shark_fi_session_begin() != 0)
            return shark_tui_confirm_fgets(message ? message : title);
        own_session = 1;
    }

    rows = g_session.screen.rows;
    cols = g_session.screen.cols;
    w = cols > 60 ? 50 : (cols > 20 ? cols - 4 : cols);
    h = 9;
    if (h > rows - 2)
        h = rows > 5 ? rows - 2 : rows;
    x = (cols - w) / 2;
    y = (rows - h) / 2;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;

    memset(&dlg, 0, sizeof(dlg));
    if (fossil_fi_widget_dialog_create(&dlg, x, y, w, h, title, message,
                                       buttons, true) != 0) {
        if (own_session)
            shark_fi_session_end();
        return shark_tui_confirm_fgets(message ? message : title);
    }
    dlg.focused = true;

    for (;;) {
        fossil_fi_screen_clear(&g_session.screen, NULL);
        {
            fossil_fi_style_t st;
            fossil_fi_style_reset(&st);
            st.attrs |= FOSSIL_FI_ATTR_BOLD;
            fossil_fi_screen_puts(&g_session.screen, 0, 2, "Shark", &st);
        }
        fossil_fi_widget_draw(&dlg, &g_session.screen);
        fossil_fi_screen_refresh(&g_session.screen);

        if (!fossil_fi_event_wait(&g_session.term, &ev, -1))
            continue;
        if (!fossil_fi_widget_handle_event(&dlg, &ev)) {
            if (ev.type == FOSSIL_FI_EVENT_KEY &&
                ev.data.key.key == FOSSIL_FI_KEY_ESC) {
                dlg.data.dialog.result = FOSSIL_FI_DIALOG_RESULT_CANCEL;
            } else {
                continue;
            }
        }
        if (dlg.data.dialog.result != FOSSIL_FI_DIALOG_RESULT_NONE)
            break;
    }

    accepted = (dlg.data.dialog.result == FOSSIL_FI_DIALOG_RESULT_OK ||
                dlg.data.dialog.result == FOSSIL_FI_DIALOG_RESULT_YES);

    fossil_fi_widget_destroy(&dlg);
    if (own_session)
        shark_fi_session_end();
    return accepted;
}

/**
 * Modal prompt; copies result into out on OK. Returns 0 on OK, -1 cancel.
 */
static int shark_tui_modal_prompt(const char *message, const char *def,
                                  char *out, size_t out_sz)
{
    fossil_fi_widget_t pr;
    fossil_fi_event_t ev;
    int rows, cols, w, h, x, y;
    int own_session = 0;
    int rc = -1;

    if (!out || out_sz == 0)
        return -1;
    out[0] = '\0';

    if (!shark_tui_available()) {
        fossil_io_printf("{cyan}%s{reset} ", message ? message : ">");
        if (!fgets(out, (int)out_sz, stdin))
            return -1;
        shark_tui_trim(out);
        return out[0] ? 0 : -1;
    }

    if (!g_session.active) {
        if (shark_fi_session_begin() != 0) {
            fossil_io_printf("{cyan}%s{reset} ", message ? message : ">");
            if (!fgets(out, (int)out_sz, stdin))
                return -1;
            shark_tui_trim(out);
            return out[0] ? 0 : -1;
        }
        own_session = 1;
    }

    rows = g_session.screen.rows;
    cols = g_session.screen.cols;
    w = cols > 60 ? 50 : (cols > 14 ? cols - 4 : cols);
    h = 7;
    if (h > rows - 2)
        h = rows > 5 ? rows - 2 : 5;
    x = (cols - w) / 2;
    y = (rows - h) / 2;
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;

    memset(&pr, 0, sizeof(pr));
    if (fossil_fi_widget_prompt_create(&pr, x, y, w, h, message, def,
                                       false) != 0) {
        if (own_session)
            shark_fi_session_end();
        return -1;
    }
    pr.focused = true;

    for (;;) {
        fossil_fi_screen_clear(&g_session.screen, NULL);
        fossil_fi_widget_draw(&pr, &g_session.screen);
        fossil_fi_screen_refresh(&g_session.screen);

        if (!fossil_fi_event_wait(&g_session.term, &ev, -1))
            continue;
        if (!fossil_fi_widget_handle_event(&pr, &ev)) {
            if (ev.type == FOSSIL_FI_EVENT_KEY &&
                ev.data.key.key == FOSSIL_FI_KEY_ESC) {
                pr.data.prompt.result = FOSSIL_FI_DIALOG_RESULT_CANCEL;
            } else {
                continue;
            }
        }
        if (pr.data.prompt.result != FOSSIL_FI_DIALOG_RESULT_NONE)
            break;
    }

    if (pr.data.prompt.result == FOSSIL_FI_DIALOG_RESULT_OK &&
        pr.data.prompt.buffer) {
        snprintf(out, out_sz, "%s", pr.data.prompt.buffer);
        shark_tui_trim(out);
        rc = out[0] ? 0 : -1;
    }

    fossil_fi_widget_destroy(&pr);
    if (own_session)
        shark_fi_session_end();
    return rc;
}

/**
 * Full-screen list picker (arrow keys + Enter / Esc).
 * Returns selected index or -1.
 */
static int shark_tui_modal_pick(const char *title, const char **labels, int count)
{
    fossil_fi_event_t ev;
    int selected = 0;
    int own_session = 0;
    int top = 0;

    if (count <= 0 || !labels)
        return -1;

    if (!shark_tui_available()) {
        int i;
        char line[32];
        fossil_io_printf("{blue,bold}%s{reset}\n", title ? title : "Choose:");
        for (i = 0; i < count; ++i)
            fossil_io_printf("  {white}%d{reset}) %s\n", i + 1, labels[i]);
        fossil_io_printf("{cyan}Number (blank=cancel):{reset} ");
        if (!fgets(line, sizeof(line), stdin))
            return -1;
        i = atoi(line);
        if (i < 1 || i > count)
            return -1;
        return i - 1;
    }

    if (!g_session.active) {
        if (shark_fi_session_begin() != 0)
            return fossil_fi_widget_display_menu(title, labels, count);
        own_session = 1;
    }

    for (;;) {
        int rows = g_session.screen.rows;
        int cols = g_session.screen.cols;
        int list_top = 2;
        int list_h = rows - 4;
        int i;
        fossil_fi_style_t normal, focus, dim, bold;
        fossil_fi_widget_t frame;

        if (list_h < 3)
            list_h = 3;
        if (selected < top)
            top = selected;
        if (selected >= top + list_h)
            top = selected - list_h + 1;

        fossil_fi_style_reset(&normal);
        fossil_fi_style_reset(&focus);
        fossil_fi_style_reset(&dim);
        fossil_fi_style_reset(&bold);
        focus.attrs |= FOSSIL_FI_ATTR_REVERSE | FOSSIL_FI_ATTR_BOLD;
        dim.attrs |= FOSSIL_FI_ATTR_DIM;
        bold.attrs |= FOSSIL_FI_ATTR_BOLD;

        fossil_fi_screen_clear(&g_session.screen, NULL);

        memset(&frame, 0, sizeof(frame));
        frame.x = 0;
        frame.y = 0;
        frame.width = cols;
        frame.height = rows;
        fossil_fi_widget_draw_frame_ex(&g_session.screen, &frame, &normal,
                                       FOSSIL_FI_FRAME_DOUBLE, true);

        fossil_fi_screen_puts(&g_session.screen, 1, 2,
                              title ? title : "Choose", &bold);

        for (i = 0; i < list_h && (top + i) < count; ++i) {
            int idx = top + i;
            char line[256];
            const fossil_fi_style_t *st = (idx == selected) ? &focus : &normal;
            snprintf(line, sizeof(line), " %s ",
                     labels[idx] ? labels[idx] : "");
            fossil_fi_screen_puts(&g_session.screen, list_top + i, 2, line, st);
        }

        fossil_fi_screen_puts(&g_session.screen, rows - 2, 2,
                              "Up/Down move  Enter select  Esc cancel", &dim);
        fossil_fi_screen_refresh(&g_session.screen);

        if (!fossil_fi_event_wait(&g_session.term, &ev, -1))
            continue;
        if (ev.type != FOSSIL_FI_EVENT_KEY)
            continue;

        switch (ev.data.key.key) {
        case FOSSIL_FI_KEY_UP:
            if (selected > 0)
                --selected;
            break;
        case FOSSIL_FI_KEY_DOWN:
            if (selected + 1 < count)
                ++selected;
            break;
        case FOSSIL_FI_KEY_HOME:
            selected = 0;
            break;
        case FOSSIL_FI_KEY_END:
            selected = count - 1;
            break;
        case FOSSIL_FI_KEY_ENTER:
            if (own_session)
                shark_fi_session_end();
            return selected;
        case FOSSIL_FI_KEY_ESC:
            if (own_session)
                shark_fi_session_end();
            return -1;
        case FOSSIL_FI_KEY_CHAR:
            if (ev.data.key.codepoint == (uint32_t)'q' ||
                ev.data.key.codepoint == (uint32_t)'Q') {
                if (own_session)
                    shark_fi_session_end();
                return -1;
            }
            break;
        default:
            break;
        }
    }
}

int shark_tui_confirm(const char *prompt, int force)
{
    if (force)
        return 1;
    if (shark_tui_available()) {
        return shark_tui_modal_dialog("Confirm",
                                      prompt ? prompt : "Are you sure?",
                                      FOSSIL_FI_DIALOG_YES_NO);
    }
    return shark_tui_confirm_fgets(prompt);
}

int shark_tui_confirm_path(const char *path, int force, const char *danger)
{
    char prompt[SHARK_TUI_LINE_LEN];
    if (force)
        return 1;
    if (danger && *danger)
        fossil_io_printf("{yellow}%s{reset}\n", danger);
    snprintf(prompt, sizeof(prompt), "%s", path ? path : "?");
    return shark_tui_confirm(prompt, 0);
}

void shark_tui_show_danger(const char *path)
{
    fossil_ti_danger_item_t item;

    if (!path || !*path)
        return;

    memset(&item, 0, sizeof(item));
    fossil_it_magic_danger_analyze(path, &item);

    if (item.level <= FOSSIL_TI_DANGER_NONE &&
        !item.contains_secrets && !item.world_writable && !item.is_symlink &&
        !item.contains_code && !item.contains_vcs && !item.suspicious_extension)
        return;

    fossil_io_printf("{yellow,bold}Safety:{reset} %s\n", path);
    if (item.contains_secrets)
        fossil_io_printf("  {red}may contain secrets{reset}\n");
    if (item.contains_code)
        fossil_io_printf("  {yellow}appears to be source/code{reset}\n");
    if (item.contains_vcs)
        fossil_io_printf("  {yellow}version control metadata{reset}\n");
    if (item.world_writable)
        fossil_io_printf("  {yellow}world-writable{reset}\n");
    if (item.is_symlink)
        fossil_io_printf("  {yellow}symlink{reset}\n");
    if (item.suspicious_extension)
        fossil_io_printf("  {yellow}suspicious extension{reset}\n");
    if (item.large_size)
        fossil_io_printf("  {dim}large target{reset}\n");
    if (item.level >= FOSSIL_TI_DANGER_HIGH)
        fossil_io_printf("  {red,bold}danger level: high/critical{reset}\n");
}

/* -------------------------------------------------------------------------- */
/* Input helpers                                                              */
/* -------------------------------------------------------------------------- */

static int shark_tui_read_line(const char *prompt, char *out, size_t out_sz)
{
    return shark_tui_modal_prompt(prompt, "", out, out_sz);
}

static int shark_tui_pick(const char *prompt, const char **labels, int count)
{
    return shark_tui_modal_pick(prompt, labels, count);
}

static int shark_tui_toggle(const char *name, int current)
{
    char prompt[256];
    const char *labels[] = { "Off", "On", "Leave as-is" };
    int idx;

    snprintf(prompt, sizeof(prompt), "%s (currently %s)",
             name, current ? "On" : "Off");
    idx = shark_tui_pick(prompt, labels, 3);
    if (idx == 0)
        return 0;
    if (idx == 1)
        return 1;
    return current;
}

/* -------------------------------------------------------------------------- */
/* Argv builder + exec                                                        */
/* -------------------------------------------------------------------------- */

typedef struct {
    char storage[SHARK_TUI_MAX_ARGS][SHARK_TUI_ARG_LEN];
    char *argv[SHARK_TUI_MAX_ARGS + 1];
    int argc;
} shark_tui_argv_t;

static void shark_tui_argv_init(shark_tui_argv_t *a, const char *argv0)
{
    memset(a, 0, sizeof(*a));
    snprintf(a->storage[0], SHARK_TUI_ARG_LEN, "%s",
             argv0 && *argv0 ? argv0 : "shark");
    a->argv[0] = a->storage[0];
    a->argc = 1;
}

static int shark_tui_argv_push(shark_tui_argv_t *a, const char *token)
{
    if (!token || !*token)
        return 0;
    if (a->argc >= SHARK_TUI_MAX_ARGS)
        return -1;
    snprintf(a->storage[a->argc], SHARK_TUI_ARG_LEN, "%s", token);
    a->argv[a->argc] = a->storage[a->argc];
    a->argc++;
    a->argv[a->argc] = NULL;
    return 0;
}

static int shark_tui_argv_push_flag(shark_tui_argv_t *a, int enabled, const char *flag)
{
    return enabled ? shark_tui_argv_push(a, flag) : 0;
}

static void shark_tui_argv_print(const shark_tui_argv_t *a)
{
    int i;
    fossil_io_printf("{blue,bold}Command:{reset}");
    for (i = 0; i < a->argc; ++i)
        fossil_io_printf(" {white}%s{reset}", a->argv[i]);
    fossil_io_puts("");
}

/**
 * Preview, confirm, optionally show danger on path args, then exec.
 */
static int shark_tui_run_argv(shark_tui_argv_t *a, int show_danger_on_paths)
{
    int i;
    int was_active = g_session.active;

    if (a->argc < 2) {
        fossil_io_puts("{red}tui: nothing to run{reset}");
        return 1;
    }

    /* Leave alt-screen so Safety Magic output and the child are visible. */
    if (was_active)
        shark_fi_session_suspend();

    if (show_danger_on_paths) {
        for (i = 2; i < a->argc; ++i) {
            if (a->argv[i][0] == '-')
                continue;
            shark_tui_show_danger(a->argv[i]);
        }
    }

    shark_tui_argv_print(a);
    if (!shark_tui_confirm("Run this command?", 0)) {
        fossil_io_puts("{dim}cancelled{reset}");
        if (was_active)
            shark_fi_session_resume();
        return 0;
    }

#ifdef _WIN32
    {
        intptr_t rc = _spawnvp(_P_WAIT, a->argv[0], (const char *const *)a->argv);
        if (was_active)
            shark_fi_session_resume();
        if (rc < 0) {
            fossil_io_printf("{red}tui: failed to spawn %s{reset}\n", a->argv[0]);
            return 1;
        }
        return (int)rc;
    }
#else
    {
        pid_t pid = fork();
        if (pid < 0) {
            fossil_io_puts("{red}tui: fork failed{reset}");
            if (was_active)
                shark_fi_session_resume();
            return 1;
        }
        if (pid == 0) {
            execvp(a->argv[0], a->argv);
            _exit(127);
        }
        {
            int status = 0;
            if (waitpid(pid, &status, 0) < 0) {
                if (was_active)
                    shark_fi_session_resume();
                return 1;
            }
            if (was_active)
                shark_fi_session_resume();
            if (WIFEXITED(status))
                return WEXITSTATUS(status);
            return 1;
        }
    }
#endif
}

static int shark_tui_need_paths(shark_tui_argv_t *a, const char *prompt, int min_count)
{
    int added = 0;
    fossil_io_printf("{dim}%s — empty line ends list{reset}\n",
                     prompt ? prompt : "Paths");
    for (;;) {
        char line[SHARK_TUI_LINE_LEN];
        if (shark_tui_read_line(added ? "next path:" : "path:", line,
                                sizeof(line)) != 0) {
            if (added >= min_count)
                return 0;
            fossil_io_puts("{dim}cancelled{reset}");
            return -1;
        }
        if (shark_tui_argv_push(a, line) != 0)
            return -1;
        ++added;
        /* After min_count, offer done via empty cancel path — user Esc ends. */
        if (min_count > 0 && added >= min_count) {
            const char *more[] = { "Add another path", "Done" };
            int c = shark_tui_pick("More paths?", more, 2);
            if (c != 0)
                return 0;
        }
    }
}

/* -------------------------------------------------------------------------- */
/* Wizards                                                                    */
/* -------------------------------------------------------------------------- */

static int wizard_help(const char *argv0)
{
    shark_tui_argv_t a;
    const char *topics[] = {
        "General help", "show", "search", "copy", "move", "delete",
        "merge", "archive", "undo", "rename", "Cancel"
    };
    int c = shark_tui_pick("help — topic", topics, 11);
    if (c < 0 || c == 10)
        return 0;
    shark_tui_argv_init(&a, argv0);
    shark_tui_argv_push(&a, "help");
    if (c > 0)
        shark_tui_argv_push(&a, topics[c]);
    return shark_tui_run_argv(&a, 0);
}

static int wizard_show(const char *argv0)
{
    shark_tui_argv_t a;
    int long_fmt = 0, human = 1, all = 0, recursive = 0, classify = 0;
    int editing = 1;

    shark_tui_argv_init(&a, argv0);
    shark_tui_argv_push(&a, "show");

    while (editing) {
        const char *items[] = {
            "Toggle --long",
            "Toggle --human",
            "Toggle --all",
            "Toggle --recursive",
            "Toggle --classify",
            "Add path(s) and run",
            "Cancel"
        };
        int c = shark_tui_pick("show — options", items, 7);
        if (c < 0 || c == 6)
            return 0;
        switch (c) {
        case 0: long_fmt = shark_tui_toggle("--long", long_fmt); break;
        case 1: human = shark_tui_toggle("--human", human); break;
        case 2: all = shark_tui_toggle("--all", all); break;
        case 3: recursive = shark_tui_toggle("--recursive", recursive); break;
        case 4: classify = shark_tui_toggle("--classify", classify); break;
        case 5: editing = 0; break;
        }
    }

    shark_tui_argv_push_flag(&a, long_fmt, "--long");
    shark_tui_argv_push_flag(&a, human, "--human");
    shark_tui_argv_push_flag(&a, all, "--all");
    shark_tui_argv_push_flag(&a, recursive, "--recursive");
    shark_tui_argv_push_flag(&a, classify, "--classify");
    if (shark_tui_need_paths(&a, "Paths (optional)", 0) != 0)
        return 0;
    return shark_tui_run_argv(&a, 0);
}

static int wizard_search(const char *argv0)
{
    shark_tui_argv_t a;
    int recursive = 1, ignore_case = 0;
    char name[SHARK_TUI_ARG_LEN] = {0};
    char content[SHARK_TUI_ARG_LEN] = {0};
    char type[SHARK_TUI_ARG_LEN] = {0};
    char size[SHARK_TUI_ARG_LEN] = {0};
    char depth[SHARK_TUI_ARG_LEN] = {0};
    int editing = 1;

    shark_tui_argv_init(&a, argv0);
    shark_tui_argv_push(&a, "search");

    while (editing) {
        const char *items[] = {
            "Toggle --recursive",
            "Toggle --ignore-case",
            "Set --name PATTERN",
            "Set --content TEXT",
            "Set --type FILTER",
            "Set --size FILTER",
            "Set --max-depth N",
            "Add start path(s) and run",
            "Cancel"
        };
        int c = shark_tui_pick("search — options", items, 9);
        if (c < 0 || c == 8)
            return 0;
        switch (c) {
        case 0: recursive = shark_tui_toggle("--recursive", recursive); break;
        case 1: ignore_case = shark_tui_toggle("--ignore-case", ignore_case); break;
        case 2:
            if (shark_tui_read_line("--name:", name, sizeof(name)) != 0)
                name[0] = '\0';
            break;
        case 3:
            if (shark_tui_read_line("--content:", content, sizeof(content)) != 0)
                content[0] = '\0';
            break;
        case 4:
            if (shark_tui_read_line("--type:", type, sizeof(type)) != 0)
                type[0] = '\0';
            break;
        case 5:
            if (shark_tui_read_line("--size:", size, sizeof(size)) != 0)
                size[0] = '\0';
            break;
        case 6:
            if (shark_tui_read_line("--max-depth:", depth, sizeof(depth)) != 0)
                depth[0] = '\0';
            break;
        case 7:
            editing = 0;
            break;
        }
    }

    if (!name[0] && !content[0]) {
        fossil_io_puts("{red}search: set --name and/or --content first{reset}");
        return 0;
    }

    shark_tui_argv_push_flag(&a, recursive, "--recursive");
    shark_tui_argv_push_flag(&a, ignore_case, "--ignore-case");
    if (name[0]) {
        shark_tui_argv_push(&a, "--name");
        shark_tui_argv_push(&a, name);
    }
    if (content[0]) {
        shark_tui_argv_push(&a, "--content");
        shark_tui_argv_push(&a, content);
    }
    if (type[0]) {
        shark_tui_argv_push(&a, "--type");
        shark_tui_argv_push(&a, type);
    }
    if (size[0]) {
        shark_tui_argv_push(&a, "--size");
        shark_tui_argv_push(&a, size);
    }
    if (depth[0]) {
        shark_tui_argv_push(&a, "--max-depth");
        shark_tui_argv_push(&a, depth);
    }
    if (shark_tui_need_paths(&a, "Start directories (optional)", 0) != 0)
        return 0;
    return shark_tui_run_argv(&a, 0);
}

static int wizard_copy(const char *argv0)
{
    shark_tui_argv_t a;
    int recursive = 0, update = 0, parents = 0, checksum = 0;
    int progress = 1, interactive = 0, force = 0;
    char exclude[SHARK_TUI_ARG_LEN] = {0};
    char include[SHARK_TUI_ARG_LEN] = {0};
    int editing = 1;

    shark_tui_argv_init(&a, argv0);
    shark_tui_argv_push(&a, "copy");

    while (editing) {
        const char *items[] = {
            "Toggle --recursive",
            "Toggle --update",
            "Toggle --parents",
            "Toggle --checksum",
            "Toggle --progress",
            "Toggle --interactive",
            "Toggle --force",
            "Set --exclude PATTERN",
            "Set --include PATTERN",
            "Add SOURCE... DEST and run",
            "Cancel"
        };
        int c = shark_tui_pick("copy — options", items, 11);
        if (c < 0 || c == 10)
            return 0;
        switch (c) {
        case 0: recursive = shark_tui_toggle("--recursive", recursive); break;
        case 1: update = shark_tui_toggle("--update", update); break;
        case 2: parents = shark_tui_toggle("--parents", parents); break;
        case 3: checksum = shark_tui_toggle("--checksum", checksum); break;
        case 4: progress = shark_tui_toggle("--progress", progress); break;
        case 5: interactive = shark_tui_toggle("--interactive", interactive); break;
        case 6: force = shark_tui_toggle("--force", force); break;
        case 7:
            if (shark_tui_read_line("--exclude:", exclude, sizeof(exclude)) != 0)
                exclude[0] = '\0';
            break;
        case 8:
            if (shark_tui_read_line("--include:", include, sizeof(include)) != 0)
                include[0] = '\0';
            break;
        case 9:
            editing = 0;
            break;
        }
    }

    shark_tui_argv_push_flag(&a, recursive, "--recursive");
    shark_tui_argv_push_flag(&a, update, "--update");
    shark_tui_argv_push_flag(&a, parents, "--parents");
    shark_tui_argv_push_flag(&a, checksum, "--checksum");
    shark_tui_argv_push_flag(&a, progress, "--progress");
    shark_tui_argv_push_flag(&a, interactive, "--interactive");
    shark_tui_argv_push_flag(&a, force, "--force");
    if (exclude[0]) {
        shark_tui_argv_push(&a, "--exclude");
        shark_tui_argv_push(&a, exclude);
    }
    if (include[0]) {
        shark_tui_argv_push(&a, "--include");
        shark_tui_argv_push(&a, include);
    }
    if (shark_tui_need_paths(&a, "Sources then DESTINATION", 2) != 0)
        return 0;
    return shark_tui_run_argv(&a, 1);
}

static int wizard_move(const char *argv0)
{
    shark_tui_argv_t a;
    int force = 0, interactive = 0, backup = 0, atomic = 0, progress = 0;
    char exclude[SHARK_TUI_ARG_LEN] = {0};
    int editing = 1;

    shark_tui_argv_init(&a, argv0);
    shark_tui_argv_push(&a, "move");

    while (editing) {
        const char *items[] = {
            "Toggle --force",
            "Toggle --interactive",
            "Toggle --backup",
            "Toggle --atomic",
            "Toggle --progress",
            "Set --exclude PATTERN",
            "Add SOURCE... DEST and run",
            "Cancel"
        };
        int c = shark_tui_pick("move — options", items, 8);
        if (c < 0 || c == 7)
            return 0;
        switch (c) {
        case 0: force = shark_tui_toggle("--force", force); break;
        case 1: interactive = shark_tui_toggle("--interactive", interactive); break;
        case 2: backup = shark_tui_toggle("--backup", backup); break;
        case 3: atomic = shark_tui_toggle("--atomic", atomic); break;
        case 4: progress = shark_tui_toggle("--progress", progress); break;
        case 5:
            if (shark_tui_read_line("--exclude:", exclude, sizeof(exclude)) != 0)
                exclude[0] = '\0';
            break;
        case 6:
            editing = 0;
            break;
        }
    }

    shark_tui_argv_push_flag(&a, force, "--force");
    shark_tui_argv_push_flag(&a, interactive, "--interactive");
    shark_tui_argv_push_flag(&a, backup, "--backup");
    shark_tui_argv_push_flag(&a, atomic, "--atomic");
    shark_tui_argv_push_flag(&a, progress, "--progress");
    if (exclude[0]) {
        shark_tui_argv_push(&a, "--exclude");
        shark_tui_argv_push(&a, exclude);
    }
    if (shark_tui_need_paths(&a, "Sources then DESTINATION", 2) != 0)
        return 0;
    return shark_tui_run_argv(&a, 1);
}

static int wizard_delete(const char *argv0)
{
    shark_tui_argv_t a;
    int recursive = 0, force = 0, interactive = 1;
    int trash = 0, wipe = 0, shred = 0, empty = 0;
    char older[SHARK_TUI_ARG_LEN] = {0};
    char larger[SHARK_TUI_ARG_LEN] = {0};
    int editing = 1;

    shark_tui_argv_init(&a, argv0);
    shark_tui_argv_push(&a, "delete");

    while (editing) {
        const char *items[] = {
            "Toggle --recursive",
            "Toggle --force",
            "Toggle --interactive",
            "Toggle --trash",
            "Toggle --wipe",
            "Toggle --shred",
            "Toggle --empty",
            "Set --older-than SPEC",
            "Set --larger-than SPEC",
            "Add path(s) and run",
            "Cancel"
        };
        int c = shark_tui_pick("delete — options", items, 11);
        if (c < 0 || c == 10)
            return 0;
        switch (c) {
        case 0: recursive = shark_tui_toggle("--recursive", recursive); break;
        case 1: force = shark_tui_toggle("--force", force); break;
        case 2: interactive = shark_tui_toggle("--interactive", interactive); break;
        case 3: trash = shark_tui_toggle("--trash", trash); break;
        case 4: wipe = shark_tui_toggle("--wipe", wipe); break;
        case 5: shred = shark_tui_toggle("--shred", shred); break;
        case 6: empty = shark_tui_toggle("--empty", empty); break;
        case 7:
            if (shark_tui_read_line("--older-than:", older, sizeof(older)) != 0)
                older[0] = '\0';
            break;
        case 8:
            if (shark_tui_read_line("--larger-than:", larger, sizeof(larger)) != 0)
                larger[0] = '\0';
            break;
        case 9:
            editing = 0;
            break;
        }
    }

    shark_tui_argv_push_flag(&a, recursive, "--recursive");
    shark_tui_argv_push_flag(&a, force, "--force");
    shark_tui_argv_push_flag(&a, interactive, "--interactive");
    shark_tui_argv_push_flag(&a, trash, "--trash");
    shark_tui_argv_push_flag(&a, wipe, "--wipe");
    shark_tui_argv_push_flag(&a, shred, "--shred");
    shark_tui_argv_push_flag(&a, empty, "--empty");
    if (older[0]) {
        shark_tui_argv_push(&a, "--older-than");
        shark_tui_argv_push(&a, older);
    }
    if (larger[0]) {
        shark_tui_argv_push(&a, "--larger-than");
        shark_tui_argv_push(&a, larger);
    }
    if (shark_tui_need_paths(&a, "Paths to delete", 1) != 0)
        return 0;
    return shark_tui_run_argv(&a, 1);
}

static int wizard_merge(const char *argv0)
{
    shark_tui_argv_t a;
    int force = 0, backup = 0;
    int editing = 1;

    shark_tui_argv_init(&a, argv0);
    shark_tui_argv_push(&a, "merge");

    while (editing) {
        const char *items[] = {
            "Toggle --force",
            "Toggle --backup",
            "Add inputs and run",
            "Cancel"
        };
        int c = shark_tui_pick("merge — options", items, 4);
        if (c < 0 || c == 3)
            return 0;
        switch (c) {
        case 0: force = shark_tui_toggle("--force", force); break;
        case 1: backup = shark_tui_toggle("--backup", backup); break;
        case 2: editing = 0; break;
        }
    }

    shark_tui_argv_push_flag(&a, force, "--force");
    shark_tui_argv_push_flag(&a, backup, "--backup");
    if (shark_tui_need_paths(&a, "Inputs then OUTPUT", 2) != 0)
        return 0;
    return shark_tui_run_argv(&a, 1);
}

static int wizard_archive(const char *argv0)
{
    shark_tui_argv_t a;
    int compress = 1, extract = 0, list_only = 0;
    char format[SHARK_TUI_ARG_LEN] = {0};
    int editing = 1;

    shark_tui_argv_init(&a, argv0);
    shark_tui_argv_push(&a, "archive");

    while (editing) {
        const char *items[] = {
            "Toggle --compress",
            "Toggle --extract",
            "Toggle --list",
            "Set --format TYPE",
            "Add paths / archive and run",
            "Cancel"
        };
        int c = shark_tui_pick("archive — options", items, 6);
        if (c < 0 || c == 5)
            return 0;
        switch (c) {
        case 0: compress = shark_tui_toggle("--compress", compress); break;
        case 1: extract = shark_tui_toggle("--extract", extract); break;
        case 2: list_only = shark_tui_toggle("--list", list_only); break;
        case 3:
            if (shark_tui_read_line("--format:", format, sizeof(format)) != 0)
                format[0] = '\0';
            break;
        case 4:
            editing = 0;
            break;
        }
    }

    shark_tui_argv_push_flag(&a, compress, "--compress");
    shark_tui_argv_push_flag(&a, extract, "--extract");
    shark_tui_argv_push_flag(&a, list_only, "--list");
    if (format[0]) {
        shark_tui_argv_push(&a, "--format");
        shark_tui_argv_push(&a, format);
    }
    if (shark_tui_need_paths(&a, "Archive / member paths", 1) != 0)
        return 0;
    return shark_tui_run_argv(&a, 0);
}

static int wizard_undo(const char *argv0)
{
    shark_tui_argv_t a;
    int list_only = 0;
    int editing = 1;

    shark_tui_argv_init(&a, argv0);
    shark_tui_argv_push(&a, "undo");

    while (editing) {
        const char *items[] = {
            "Toggle --list",
            "Run undo",
            "Cancel"
        };
        int c = shark_tui_pick("undo — options", items, 3);
        if (c < 0 || c == 2)
            return 0;
        switch (c) {
        case 0: list_only = shark_tui_toggle("--list", list_only); break;
        case 1: editing = 0; break;
        }
    }

    shark_tui_argv_push_flag(&a, list_only, "--list");
    return shark_tui_run_argv(&a, 0);
}

static int wizard_rename(const char *argv0)
{
    shark_tui_argv_t a;
    char from[SHARK_TUI_ARG_LEN];
    char to[SHARK_TUI_ARG_LEN];

    shark_tui_argv_init(&a, argv0);
    shark_tui_argv_push(&a, "rename");

    if (shark_tui_read_line("From path:", from, sizeof(from)) != 0)
        return 0;
    if (shark_tui_read_line("To path:", to, sizeof(to)) != 0)
        return 0;
    shark_tui_argv_push(&a, from);
    shark_tui_argv_push(&a, to);
    return shark_tui_run_argv(&a, 1);
}

/* -------------------------------------------------------------------------- */
/* Full-screen command palette                                                */
/* -------------------------------------------------------------------------- */

static int shark_tui_palette(const char *argv0)
{
    static const char *labels[] = {
        "Help",
        "Show",
        "Search",
        "Copy",
        "Move",
        "Delete",
        "Merge",
        "Archive",
        "Undo",
        "Rename",
        "Quit"
    };
    static const int n = (int)(sizeof(labels) / sizeof(labels[0]));

    if (shark_fi_session_begin() != 0) {
        fossil_io_puts("{red}tui: failed to start Fossil Fi session{reset}");
        return 1;
    }

    for (;;) {
        int choice = shark_tui_modal_pick("Shark command palette", labels, n);

        if (choice < 0 || choice == n - 1) {
            shark_fi_session_end();
            fossil_io_puts("{dim}tui: exit{reset}");
            return 0;
        }

        /* Run wizard outside pure-draw loop state; session may suspend on exec. */
        switch (choice) {
        case 0: wizard_help(argv0); break;
        case 1: wizard_show(argv0); break;
        case 2: wizard_search(argv0); break;
        case 3: wizard_copy(argv0); break;
        case 4: wizard_move(argv0); break;
        case 5: wizard_delete(argv0); break;
        case 6: wizard_merge(argv0); break;
        case 7: wizard_archive(argv0); break;
        case 8: wizard_undo(argv0); break;
        case 9: wizard_rename(argv0); break;
        default: break;
        }

        if (!g_session.active) {
            if (shark_fi_session_begin() != 0)
                return 0;
        }
    }
}

int fossil_command_tui(int help, const char *argv0)
{
    static const char usage[] =
        "{blue,bold}Usage:{reset} shark tui [options]\n"
        "  {cyan}-h, --help{reset}   Show this help\n"
        "\n"
        "{blue,bold}What works:{reset}\n"
        "  Full-screen Fossil Fi palette with double-line frames.\n"
        "  Modal list pickers (arrows), dialogs, and text prompts.\n"
        "  Wizards for help, show, search, copy, move, delete,\n"
        "  merge, archive, undo, rename — flag toggles, path entry,\n"
        "  Safety Magic path checks, command preview, confirm-to-run.\n"
        "  Run uses the real shark binary so argv-based engines get operands.\n"
        "\n"
        "{blue,bold}Shared helpers (other commands):{reset}\n"
        "  shark_tui_progress / shark_tui_confirm / shark_tui_show_danger\n"
        "\n"
        "{blue,bold}Requires:{reset} Fossil Fi v1.0.1+, interactive TTY\n";

    if (help) {
        fossil_io_puts(usage);
        return 0;
    }

    if (!shark_tui_available()) {
        fossil_io_printf("{red}tui: stdout is not a terminal{reset}\n");
        fossil_io_puts("Use standard shark commands in scripts and pipes.");
        return 1;
    }

    return shark_tui_palette(argv0 && *argv0 ? argv0 : "shark");
}
