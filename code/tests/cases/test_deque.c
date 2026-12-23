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
#include <fossil/maip/framework.h>

#include "fossil/code/commands.h"
#include <stdlib.h>


// * * * * * * * * * * * * * * * * * * * * * * * *
// * Fossil Logic Test Utilites
// * * * * * * * * * * * * * * * * * * * * * * * *
// Setup steps for things like test fixtures and
// mock objects are set here.
// * * * * * * * * * * * * * * * * * * * * * * * *

// Define the test suite and add test cases
FOSSIL_SUITE(c_deque_suite);

// Setup function for the test suite
FOSSIL_SETUP(c_deque_suite) {
    FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_a.txt");
    FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_b.txt");
}

// Teardown function for the test suite
FOSSIL_TEARDOWN(c_deque_suite) {
    FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_a.txt");
    FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_b.txt");
}

// * * * * * * * * * * * * * * * * * * * * * * * *
// * Fossil Logic Test Cases
// * * * * * * * * * * * * * * * * * * * * * * * *
// The test cases below are provided as samples, inspired
// by the Meson build system's approach of using test cases
// as samples for library usage.
// * * * * * * * * * * * * * * * * * * * * * * * *

FOSSIL_TEST(c_test_dedupe_help) {
    FOSSIL_SUBCASE("help skips duplicate detection") {
        ASSUME_ITS_EQUAL_I32(FOSSIL_SANITY_SYS_CREATE_FILE("fossil_dedupe_a.txt"), 0);
        ASSUME_ITS_EQUAL_I32(fossil_command_dedupe(1, 1, 1, 1, 1, 1,
                                                    "1K"), 0);
        ASSUME_ITS_EQUAL_I32(FOSSIL_SANITY_SYS_FILE_EXISTS("fossil_dedupe_a.txt"), 1);
        FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_a.txt");
    }
}

FOSSIL_TEST(c_test_dedupe_default_options) {
    FOSSIL_SUBCASE("default options without hashing or actions") {
        ASSUME_ITS_EQUAL_I32(FOSSIL_SANITY_SYS_WRITE_FILE("fossil_dedupe_a.txt", "same"), 0);
        ASSUME_ITS_EQUAL_I32(fossil_command_dedupe(1, 0, 0, 0, 0, 0,
                                                    NULL), 0);
        ASSUME_ITS_EQUAL_I32(FOSSIL_SANITY_SYS_FILE_EXISTS("fossil_dedupe_a.txt"), 1);
        FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_a.txt");
    }
    FOSSIL_SUBCASE("null minimum size") {
        ASSUME_ITS_EQUAL_I32(FOSSIL_SANITY_SYS_WRITE_FILE("fossil_dedupe_a.txt", "data"), 0);
        ASSUME_ITS_EQUAL_I32(fossil_command_dedupe(1, 0, 1, 0, 0, 0,
                                                    NULL), 0);
        FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_a.txt");
    }
}

FOSSIL_TEST(c_test_dedupe_hashing) {
    FOSSIL_SUBCASE("hash-based duplicate detection") {
        ASSUME_ITS_EQUAL_I32(FOSSIL_SANITY_SYS_WRITE_FILE("fossil_dedupe_a.txt", "duplicate"), 0);
        ASSUME_ITS_EQUAL_I32(FOSSIL_SANITY_SYS_WRITE_FILE("fossil_dedupe_b.txt", "duplicate"), 0);
        ASSUME_ITS_EQUAL_I32(fossil_command_dedupe(1, 0, 1, 0, 0, 0,
                                                    NULL), 0);
        FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_a.txt");
        FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_b.txt");
    }
}

FOSSIL_TEST(c_test_dedupe_delete) {
    FOSSIL_SUBCASE("delete duplicate files") {
        ASSUME_ITS_EQUAL_I32(FOSSIL_SANITY_SYS_CREATE_FILE("fossil_dedupe_a.txt"), 0);
        ASSUME_ITS_EQUAL_I32(fossil_command_dedupe(1, 0, 1, 1, 0, 0,
                                                    NULL), 0);
        FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_a.txt");
    }
}

FOSSIL_TEST(c_test_dedupe_link) {
    FOSSIL_SUBCASE("replace duplicates with links") {
        ASSUME_ITS_EQUAL_I32(FOSSIL_SANITY_SYS_CREATE_FILE("fossil_dedupe_a.txt"), 0);
        ASSUME_ITS_EQUAL_I32(fossil_command_dedupe(1, 0, 1, 0, 1, 0,
                                                    NULL), 0);
        FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_a.txt");
    }
}

FOSSIL_TEST(c_test_dedupe_interactive) {
    FOSSIL_SUBCASE("ask before handling duplicates") {
        ASSUME_ITS_EQUAL_I32(FOSSIL_SANITY_SYS_CREATE_FILE("fossil_dedupe_a.txt"), 0);
        ASSUME_ITS_EQUAL_I32(fossil_command_dedupe(1, 0, 1, 0, 0, 1,
                                                    NULL), 0);
        FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_a.txt");
    }
}

FOSSIL_TEST(c_test_dedupe_min_size) {
    FOSSIL_SUBCASE("minimum size with common suffix") {
        ASSUME_ITS_EQUAL_I32(FOSSIL_SANITY_SYS_WRITE_FILE("fossil_dedupe_a.txt", "minimum-size"), 0);
        ASSUME_ITS_EQUAL_I32(fossil_command_dedupe(1, 0, 1, 0, 0, 0,
                                                    "1K"), 0);
        FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_a.txt");
    }
    FOSSIL_SUBCASE("minimum size with comparison operator") {
        ASSUME_ITS_EQUAL_I32(FOSSIL_SANITY_SYS_WRITE_FILE("fossil_dedupe_a.txt", "large-size"), 0);
        ASSUME_ITS_EQUAL_I32(fossil_command_dedupe(1, 0, 0, 0, 0, 0,
                                                    ">=10M"), 0);
        FOSSIL_SANITY_SYS_DELETE_FILE("fossil_dedupe_a.txt");
    }
}

// * * * * * * * * * * * * * * * * * * * * * * * *
// * Fossil Logic Test Pool
// * * * * * * * * * * * * * * * * * * * * * * * *

FOSSIL_TEST_GROUP(c_dedupe_tests) {
    FOSSIL_ADD_TEST(c_deque_suite, c_test_dedupe_help);
    FOSSIL_ADD_TEST(c_deque_suite, c_test_dedupe_default_options);
    FOSSIL_ADD_TEST(c_deque_suite, c_test_dedupe_hashing);
    FOSSIL_ADD_TEST(c_deque_suite, c_test_dedupe_delete);
    FOSSIL_ADD_TEST(c_deque_suite, c_test_dedupe_link);
    FOSSIL_ADD_TEST(c_deque_suite, c_test_dedupe_interactive);
    FOSSIL_ADD_TEST(c_deque_suite, c_test_dedupe_min_size);

    FOSSIL_ADD_SUITE(c_deque_suite);
}
