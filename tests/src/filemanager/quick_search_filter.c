/*
   src/filemanager - tests for quick search in the "Show only matches" mode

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

/* The real functions require initialized terminal and skin. */
#define tty_print_string tty_print_string__mock
#define tty_setcolor     tty_setcolor__mock
#include "src/filemanager/panel.c"

#include "src/vfs/local/local.c"

/* --------------------------------------------------------------------------------------------- */

static WPanel *panel;
static char *test_dir;
static const char *files[] = { "Foo1", "alpha", "foo2.c", "zeta" };

/* --------------------------------------------------------------------------------------------- */

/* @Mock */
void
tty_print_string (const char *s)
{
    (void) s;
}

/* @Mock */
void
tty_setcolor (int color)
{
    (void) color;
}

/* --------------------------------------------------------------------------------------------- */

static cb_ret_t
no_draw (Widget *w, Widget *sender, widget_msg_t msg, int parm, void *data)
{
    (void) w;
    (void) sender;
    (void) msg;
    (void) parm;
    (void) data;

    return MSG_HANDLED;
}

/* --------------------------------------------------------------------------------------------- */

static void
setup (void)
{
    size_t i;

    str_init_strings ("UTF-8");
    vfs_init ();
    vfs_init_localfs ();
    vfs_setup_work_dir ();

    test_dir = g_dir_make_tmp ("mc-quick-search-XXXXXX", NULL);
    ck_assert_ptr_nonnull (test_dir);
    for (i = 0; i < G_N_ELEMENTS (files); i++)
    {
        char *path = g_build_filename (test_dir, files[i], (char *) NULL);

        ck_assert (g_file_set_contents (path, "", 0, NULL));
        g_free (path);
    }

    panels_options.show_mini_info = FALSE;
    panels_options.qsearch_filter = TRUE;
    panels_options.qsearch_mode = QSEARCH_CASE_INSENSITIVE;

    panel = g_new0 (WPanel, 1);
    WIDGET (panel)->callback = no_draw;
    WIDGET (panel)->rect.lines = 20;
    WIDGET (panel)->rect.cols = 1;  // too narrow to paint files
    panel->list_cols = 1;
    panel->sort_field = panel_get_field_by_id ("name");
    panel->sort_info.case_sensitive = TRUE;
    panel->quick_search.buffer = g_string_new ("");
    panel->quick_search.prev_buffer = g_string_new ("");
    panel->cwd_vpath = vfs_path_from_str (test_dir);
    ck_assert_int_eq (mc_chdir (panel->cwd_vpath), 0);
    panel_reload (panel);
}

/* --------------------------------------------------------------------------------------------- */

static void
teardown (void)
{
    size_t i;

    for (i = 0; i < G_N_ELEMENTS (files); i++)
        unlink (files[i]);
    ck_assert_int_eq (chdir ("/"), 0);
    rmdir (test_dir);
    g_free (test_dir);

    dir_list_free_list (&panel->dir);
    dir_list_free_list (&panel->quick_search.hidden);
    vfs_path_free (panel->cwd_vpath, TRUE);
    g_string_free (panel->quick_search.buffer, TRUE);
    g_string_free (panel->quick_search.prev_buffer, TRUE);
    g_free (panel);

    vfs_shut ();
    str_uninit_strings ();
}

/* --------------------------------------------------------------------------------------------- */

static void
type (const char *keys)
{
    if (!panel->quick_search.active)
        start_search (panel);
    for (; *keys != '\0'; keys++)
        do_search (panel, (unsigned char) *keys);
}

/* --------------------------------------------------------------------------------------------- */

static void
assert_panel (const char *expected_files, const char *expected_current)
{
    GString *actual = g_string_new ("");
    int i;

    for (i = 0; i < panel->dir.len; i++)
        g_string_append_printf (actual, "%s%s", i == 0 ? "" : " ", panel->dir.list[i].fname->str);

    mctest_assert_str_eq (actual->str, expected_files);
    mctest_assert_str_eq (panel_current_entry (panel)->fname->str, expected_current);
    g_string_free (actual, TRUE);
}

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_typing_narrows_and_backspace_widens)
{
    type ("foo");
    assert_panel (".. Foo1 foo2.c", "Foo1");

    type ("2");
    assert_panel (".. foo2.c", "foo2.c");

    // no such file: the character is not accepted
    type ("x");
    mctest_assert_str_eq (panel->quick_search.buffer->str, "foo2");
    assert_panel (".. foo2.c", "foo2.c");

    do_search (panel, KEY_BACKSPACE);
    assert_panel (".. Foo1 foo2.c", "foo2.c");
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_matches_inside_of_name)
{
    type ("ph");
    assert_panel (".. alpha", "alpha");
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_case_sensitive)
{
    panels_options.qsearch_mode = QSEARCH_CASE_SENSITIVE;

    type ("foo");
    assert_panel (".. foo2.c", "foo2.c");
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_dotdot_can_be_found)
{
    panel_set_current_by_name (panel, "zeta");

    type ("..");
    assert_panel ("..", "..");
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_marked_file_is_not_hidden)
{
    do_file_mark (panel, panel->dir.len - 1, 1);

    type ("foo");
    assert_panel (".. Foo1 foo2.c zeta", "Foo1");
    ck_assert_int_eq (panel->marked, 1);

    stop_search (panel);
    ck_assert_int_eq (panel->marked, 1);
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_filter_survives_commands_and_reload)
{
    type ("foo");

    panel_execute_cmd (panel, CK_Down);
    assert_panel (".. Foo1 foo2.c", "foo2.c");

    ck_assert_int_eq (unlink ("Foo1"), 0);
    panel_reload (panel);
    assert_panel (".. foo2.c", "foo2.c");
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_stop_restores_files_and_keeps_current)
{
    type ("foo2");

    panel_execute_cmd (panel, CK_SearchStop);
    ck_assert_int_eq (panel->quick_search.active, FALSE);
    assert_panel (".. Foo1 alpha foo2.c zeta", "foo2.c");
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

/* The next command must not get another file if the current one was deleted by someone else. */
START_TEST (test_stop_keeps_current_if_file_disappeared)
{
    type ("foo2");
    ck_assert_int_eq (unlink ("foo2.c"), 0);

    stop_search (panel);
    mctest_assert_str_eq (panel_current_entry (panel)->fname->str, "foo2.c");
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_recall)
{
    type ("foo");
    panel_clean_dir (panel);
    panel_reload (panel);

    start_search (panel);
    start_search (panel);
    assert_panel (".. Foo1 foo2.c", "Foo1");

    // recalled string doesn't match any more
    stop_search (panel);
    ck_assert_int_eq (unlink ("Foo1"), 0);
    ck_assert_int_eq (unlink ("foo2.c"), 0);
    panel_reload (panel);
    start_search (panel);
    start_search (panel);
    mctest_assert_str_eq (panel->quick_search.buffer->str, "");
    ck_assert_int_eq (panel->dir.len, 3);
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

/* The root directory has no "..", thus the panel can be empty. */
START_TEST (test_empty_panel)
{
    dir_list_clean (&panel->dir);
    panel->current = -1;

    type ("foo");
    ck_assert_int_eq (panel->dir.len, 0);
    ck_assert_int_eq (panel->current, -1);
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_option_is_off)
{
    panels_options.qsearch_filter = FALSE;

    // jumps to the name that starts with the typed characters, hides nothing
    type ("foo2");
    assert_panel (".. Foo1 alpha foo2.c zeta", "foo2.c");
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
    tcase_add_test (tc_core, test_typing_narrows_and_backspace_widens);
    tcase_add_test (tc_core, test_matches_inside_of_name);
    tcase_add_test (tc_core, test_case_sensitive);
    tcase_add_test (tc_core, test_dotdot_can_be_found);
    tcase_add_test (tc_core, test_marked_file_is_not_hidden);
    tcase_add_test (tc_core, test_filter_survives_commands_and_reload);
    tcase_add_test (tc_core, test_stop_restores_files_and_keeps_current);
    tcase_add_test (tc_core, test_stop_keeps_current_if_file_disappeared);
    tcase_add_test (tc_core, test_recall);
    tcase_add_test (tc_core, test_empty_panel);
    tcase_add_test (tc_core, test_option_is_off);
    // ***********************************

    return mctest_run_all (tc_core);
}

/* --------------------------------------------------------------------------------------------- */
