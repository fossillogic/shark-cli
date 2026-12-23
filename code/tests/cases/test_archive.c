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


// * * * * * * * * * * * * * * * * * * * * * * * *
// * Fossil Logic Test Utilites
// * * * * * * * * * * * * * * * * * * * * * * * *
// Setup steps for things like test fixtures and
// mock objects are set here.
// * * * * * * * * * * * * * * * * * * * * * * * *

// Define the test suite and add test cases
FOSSIL_SUITE(c_archive_suite);

// Setup function for the test suite
FOSSIL_SETUP(c_archive_suite) {
    FOSSIL_SANITY_SYS_DELETE_FILE("fossil_archive_test.txt");
    FOSSIL_SANITY_SYS_DELETE_FILE("fossil_archive_test.tar");
    FOSSIL_SANITY_SYS_CREATE_FILE("fossil_archive_test.txt");
    FOSSIL_SANITY_SYS_WRITE_FILE("fossil_archive_test.txt",
                                  "Fossil archive sanity test fixture\n");
}

// Teardown function for the test suite
FOSSIL_TEARDOWN(c_archive_suite) {
    FOSSIL_SANITY_SYS_DELETE_FILE("fossil_archive_test.txt");
    FOSSIL_SANITY_SYS_DELETE_FILE("fossil_archive_test.tar");
}

// * * * * * * * * * * * * * * * * * * * * * * * *
// * Fossil Logic Test Cases
// * * * * * * * * * * * * * * * * * * * * * * * *
// The test cases below are provided as samples, inspired
// by the Meson build system's approach of using test cases
// as samples for library usage.
// * * * * * * * * * * * * * * * * * * * * * * * *

FOSSIL_TEST(c_test_archive_help) {
    FOSSIL_SUBCASE("help displays archive usage") {
        ASSUME_ITS_EQUAL_I32(fossil_command_archive(1, 1, 0, 0, 0, NULL,
                                                     0, NULL, NULL), 0);
    }
}

FOSSIL_TEST(c_test_archive_default_options) {
    FOSSIL_SUBCASE("no action selected") {
        ASSUME_ITS_EQUAL_I32(fossil_command_archive(1, 0, 0, 0, 0, NULL,
                                                     0, NULL, NULL), 0);
    }
    FOSSIL_SUBCASE("empty archive filename") {
        ASSUME_ITS_EQUAL_I32(fossil_command_archive(1, 0, 0, 0, 0, "",
                                                     0, NULL, NULL), 1);
    }
}

FOSSIL_TEST(c_test_archive_create) {
    FOSSIL_SUBCASE("create archive with filename") {
        ASSUME_ITS_EQUAL_I32(fossil_command_archive(1, 0, 1, 0, 0,
                                                     "fossil_archive_test.tar",
                                                     0, NULL, NULL), 0);
    }
    FOSSIL_SUBCASE("create with progress enabled") {
        ASSUME_ITS_EQUAL_I32(fossil_command_archive(1, 0, 1, 0, 0,
                                                     "fossil_archive_test.tar",
                                                     1, NULL, NULL), 0);
    }
}

FOSSIL_TEST(c_test_archive_extract) {
    FOSSIL_SUBCASE("extract archive by filename") {
        ASSUME_ITS_EQUAL_I32(fossil_command_archive(1, 0, 0, 1, 0,
                                                     "fossil_archive_test.tar",
                                                     0, NULL, NULL), 0);
    }
    FOSSIL_SUBCASE("extract with progress enabled") {
        ASSUME_ITS_EQUAL_I32(fossil_command_archive(1, 0, 0, 1, 0,
                                                     "fossil_archive_test.tar",
                                                     1, NULL, NULL), 0);
    }
}

FOSSIL_TEST(c_test_archive_list) {
    FOSSIL_SUBCASE("list archive entries") {
        ASSUME_ITS_EQUAL_I32(fossil_command_archive(1, 0, 0, 0, 1,
                                                     "fossil_archive_test.tar",
                                                     0, NULL, NULL), 0);
    }
    FOSSIL_SUBCASE("list with progress enabled") {
        ASSUME_ITS_EQUAL_I32(fossil_command_archive(1, 0, 0, 0, 1,
                                                     "fossil_archive_test.tar",
                                                     1, NULL, NULL), 0);
    }
}

FOSSIL_TEST(c_test_archive_compression_and_exclude) {
    FOSSIL_SUBCASE("create with compression setting") {
        ASSUME_ITS_EQUAL_I32(fossil_command_archive(1, 0, 1, 0, 0,
                                                     "fossil_archive_test.tar",
                                                     0, "gzip", NULL), 0);
    }
    FOSSIL_SUBCASE("create while excluding matching paths") {
        ASSUME_ITS_EQUAL_I32(fossil_command_archive(1, 0, 1, 0, 0,
                                                     "fossil_archive_test.tar",
                                                     0, NULL, "*.tmp"), 0);
    }
    FOSSIL_SUBCASE("compression and exclusion together") {
        ASSUME_ITS_EQUAL_I32(fossil_command_archive(1, 0, 1, 0, 0,
                                                     "fossil_archive_test.tar",
                                                     1, "gzip", "*.tmp"), 0);
    }
}

// * * * * * * * * * * * * * * * * * * * * * * * *
// * Fossil Logic Test Pool
// * * * * * * * * * * * * * * * * * * * * * * * *

FOSSIL_TEST_GROUP(c_archive_tests) {
    FOSSIL_ADD_TEST(c_archive_suite, c_test_archive_help);
    FOSSIL_ADD_TEST(c_archive_suite, c_test_archive_default_options);
    FOSSIL_ADD_TEST(c_archive_suite, c_test_archive_create);
    FOSSIL_ADD_TEST(c_archive_suite, c_test_archive_extract);
    FOSSIL_ADD_TEST(c_archive_suite, c_test_archive_list);
    FOSSIL_ADD_TEST(c_archive_suite, c_test_archive_compression_and_exclude);

    FOSSIL_ADD_SUITE(c_archive_suite);
}
