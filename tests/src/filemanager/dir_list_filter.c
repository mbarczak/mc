/*
   src/filemanager - tests for dir_list_filter()

   Copyright (C) 2026
   Free Software Foundation, Inc.

   This file is part of the Midnight Commander.

   The Midnight Commander is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, either version 3 of the License,
   or (at your option) any later version.

   The Midnight Commander is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#define TEST_SUITE_NAME "/src/filemanager"

#include "tests/mctest.h"

#include "lib/strutil.h"

#include "src/filemanager/dir.h"

/* --------------------------------------------------------------------------------------------- */

static void
setup (void)
{
    str_init_strings (NULL);
}

static void
teardown (void)
{
    str_uninit_strings ();
}

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_filter_and_unfilter)
{
    // given
    dir_list list = { .list = g_new0 (file_entry_t, 5), .size = 5, .len = 5 };
    dir_list hidden = { .list = NULL };
    const char *names[] = { "..", "foo", "bar", "marked", "a_foo_b" };
    mc_search_t *search = mc_search_new ("*foo*", NULL);
    int i;

    for (i = 0; i < 5; i++)
        list.list[i].fname = g_string_new (names[i]);
    list.list[3].f.marked = 1;
    search->search_type = MC_SEARCH_T_GLOB;
    search->is_entire_line = TRUE;

    // when
    dir_list_filter (&list, search, &hidden);

    // then
    ck_assert_int_eq (list.len, 4);
    mctest_assert_str_eq (list.list[0].fname->str, "..");
    mctest_assert_str_eq (list.list[1].fname->str, "foo");
    mctest_assert_str_eq (list.list[2].fname->str, "marked");
    mctest_assert_str_eq (list.list[3].fname->str, "a_foo_b");
    ck_assert_int_eq (hidden.len, 1);
    mctest_assert_str_eq (hidden.list[0].fname->str, "bar");

    // when
    dir_list_unfilter (&list, &hidden);

    // then
    ck_assert_int_eq (list.len, 5);
    mctest_assert_str_eq (list.list[4].fname->str, "bar");
    ck_assert_int_eq (hidden.len, 0);

    mc_search_free (search);
    dir_list_free_list (&list);
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

int
main (void)
{
    TCase *tc_core;

    tc_core = tcase_create ("Core");

    tcase_add_checked_fixture (tc_core, setup, teardown);

    // Add new tests here: ***************
    tcase_add_test (tc_core, test_filter_and_unfilter);
    // ***********************************

    return mctest_run_all (tc_core);
}

/* --------------------------------------------------------------------------------------------- */
