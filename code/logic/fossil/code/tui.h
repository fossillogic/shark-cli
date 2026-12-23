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
#ifndef FOSSIL_APP_COMMAND_TUI_H
#define FOSSIL_APP_COMMAND_TUI_H

#include "common.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Non-zero when stdout is an interactive terminal (safe for Fi UI). */
int shark_tui_available(void);

/** @brief 0–100 progress bar via Fossil Fi (no-op when not a TTY). */
void shark_tui_progress(int percent);

/** @brief Finish a progress sequence (newline when progress was shown). */
void shark_tui_progress_done(void);

/**
 * @brief Yes/No confirm via Fi menu on TTY, else fgets [y/N].
 * @return 1 if confirmed, 0 otherwise. force skips the prompt.
 */
int shark_tui_confirm(const char *prompt, int force);

/** @brief Confirm with optional danger line printed first. */
int shark_tui_confirm_path(const char *path, int force, const char *danger);

/** @brief Print Safety Magic flags for a path (secrets, code, symlink, …). */
void shark_tui_show_danger(const char *path);

/**
 * @brief Interactive command palette powered by Fossil Fi.
 * @param help When non-zero, print usage and return.
 * @param argv0 Program name.
 */
int fossil_command_tui(int help, const char *argv0);

#ifdef __cplusplus
}
#endif

#endif /* FOSSIL_APP_COMMAND_TUI_H */
