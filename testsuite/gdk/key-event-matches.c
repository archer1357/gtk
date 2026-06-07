#include "config.h"
#include <gtk/gtk.h>
#include <gdk/gdk.h>

#define GDK_COMPILATION
#include "mockdisplay.h"

/* --- Tests --- */
static MockDisplay *mock_disp;

static void
test_us_ctrl_n (void)
{
    /* QWERTY US layout (0), physical N key (12) -> 'n' */
    GdkEvent *event = create_mock_event (mock_disp, 12, GDK_CONTROL_MASK, GDK_KEY_n, 0, 0, 0);
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_n, GDK_CONTROL_MASK), ==, GDK_KEY_MATCH_EXACT);
    destroy_mock_event (event);
}

static void
test_ru_shift_n_consumed (void)
{
    /* RUSSIAN layout (1), physical N key (12).
     * User presses Shift+N. 
     * Shift is CONSUMED by the Russian layout to produce uppercase Cyrillic TE ('Т'). */
    GdkEvent *event = create_mock_event (mock_disp, 12, 
                                         GDK_SHIFT_MASK,                    /* Actual state */
                                         GDK_KEY_Cyrillic_TE,               /* Shifted result */
                                         1, 1, GDK_SHIFT_MASK);             /* Consumed shift */
    
    /* We expect this to match PARTIAL so that applications like Blender can receive Shift+N 
     * when focus is not in a text box. Text input is protected by the widget consuming the event. */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_n, GDK_SHIFT_MASK), ==, GDK_KEY_MATCH_PARTIAL);
    destroy_mock_event (event);
}

static void
test_ru_ctrl_shift_n_consumed (void)
{
    /* RUSSIAN layout (1), physical N key (12).
     * User presses Ctrl+Shift+N. 
     * Shift is CONSUMED by the Russian layout to produce uppercase Cyrillic TE ('Т'). */
    GdkEvent *event = create_mock_event (mock_disp, 12, 
                                         GDK_CONTROL_MASK | GDK_SHIFT_MASK, /* Actual state */
                                         GDK_KEY_Cyrillic_TE,               /* Shifted result */
                                         1, 1, GDK_SHIFT_MASK);             /* Consumed shift */
    
    /* We expect this to match Ctrl+Shift+N via the QWERTY fallback layer */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_n, GDK_CONTROL_MASK | GDK_SHIFT_MASK), ==, GDK_KEY_MATCH_PARTIAL);
    destroy_mock_event (event);
}

static void
test_hebrew_ctrl_n (void)
{
    /* HEBREW layout (2), physical N key (12) -> 'מ' (Mem) */
    GdkEvent *event = create_mock_event (mock_disp, 12, GDK_CONTROL_MASK, GDK_KEY_hebrew_mem, 2, 0, 0);
    
    /* Matches Ctrl+N via QWERTY fallback */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_n, GDK_CONTROL_MASK), ==, GDK_KEY_MATCH_PARTIAL);
    destroy_mock_event (event);
}

static void
test_azerty_ctrl_a_regression (void)
{
    /* AZERTY layout (5), physical Q key (10) -> 'a' */
    GdkEvent *event = create_mock_event (mock_disp, 10, GDK_CONTROL_MASK, GDK_KEY_a, 5, 0, 0);
    
    /* Must match Ctrl+A exactly */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_a, GDK_CONTROL_MASK), ==, GDK_KEY_MATCH_EXACT);
    
    /* MUST NOT MATCH Ctrl+Q! AZERTY has 'q' on the physical A key. If the fallback was broken, 
     * it would look at QWERTY for keycode 10 and mistakenly trigger Ctrl+Q here. */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_q, GDK_CONTROL_MASK), ==, GDK_KEY_MATCH_NONE);
    destroy_mock_event (event);
}

static void
test_arabic_azerty_fallback_ctrl_q (void)
{
    /* Simulate a user with ONLY AZERTY (5) and Arabic (4) configured. */
    MockKeymap *mk = (MockKeymap *) mock_disp->keymap;
    guint old_mask = mk->active_groups_mask;
    mk->active_groups_mask = (1 << 5) | (1 << 4);

    /* ARABIC layout (4), physical A key (11).
     * On Arabic, physical A produces 'ش' (Sheen) but in our mock we mapped it strictly based on the real keyboard */
    /* wait, in the mock data: { 11, 4, 0, GDK_KEY_Arabic_sheen } */
    GdkEvent *event = create_mock_event (mock_disp, 11, GDK_CONTROL_MASK, GDK_KEY_Arabic_sheen, 4, 0, 0);
    
    /* It should gracefully fall back to AZERTY and successfully trigger Ctrl+Q */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_q, GDK_CONTROL_MASK), ==, GDK_KEY_MATCH_PARTIAL);
    
    /* It MUST NOT trigger Ctrl+A. (Physical A key on AZERTY is Q, Physical Q key is A). */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_a, GDK_CONTROL_MASK), ==, GDK_KEY_MATCH_NONE);
    
    destroy_mock_event (event);
    mk->active_groups_mask = old_mask;
}

static void
test_us_intl_ctrl_a (void)
{
    /* US-Intl layout (3), physical A key (11) -> 'a' */
    GdkEvent *event = create_mock_event (mock_disp, 11, GDK_CONTROL_MASK, GDK_KEY_a, 3, 0, 0);
    
    /* Should match Ctrl+A exactly */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_a, GDK_CONTROL_MASK), ==, GDK_KEY_MATCH_EXACT);
    destroy_mock_event (event);
}

static void
test_hebrew_plain_n (void)
{
    /* HEBREW layout (2), physical N key (12) -> 'מ' (Mem)
     * No modifiers are pressed. */
    GdkEvent *event = create_mock_event (mock_disp, 12, 0, GDK_KEY_hebrew_mem, 2, 0, 0);
    
    /* Plain shortcut 'n' matches PARTIAL to support single-key shortcuts in non-text contexts. */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_n, 0), ==, GDK_KEY_MATCH_PARTIAL);
    destroy_mock_event (event);
}

static void
test_nonlatin_only_fallback (void)
{
    /* Simulate a user with ONLY Russian (1) and Hebrew (2) configured. */
    MockKeymap *mk = (MockKeymap *) mock_disp->keymap;
    guint old_mask = mk->active_groups_mask;
    mk->active_groups_mask = (1 << 1) | (1 << 2);

    /* RUSSIAN layout (1), physical N key (12) -> 'т' (Te). */
    GdkEvent *event = create_mock_event (mock_disp, 12, GDK_CONTROL_MASK, GDK_KEY_Cyrillic_te, 1, 0, 0);
    
    /* Ctrl+N should NOT match, because the user doesn't have any Latin layout where keycode 12 is 'n'. */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_n, GDK_CONTROL_MASK), ==, GDK_KEY_MATCH_NONE);
    
    destroy_mock_event (event);
    mk->active_groups_mask = old_mask;
}

static void
test_four_layouts_fallback (void)
{
    /* QWERTY (0), Russian (1), Hebrew (2), Arabic (4) configured. */
    MockKeymap *mk = (MockKeymap *) mock_disp->keymap;
    guint old_mask = mk->active_groups_mask;
    mk->active_groups_mask = (1 << 0) | (1 << 1) | (1 << 2) | (1 << 4);

    /* HEBREW layout (2) is active, physical A key (11) -> 'ש' (Shin). */
    GdkEvent *event = create_mock_event (mock_disp, 11, GDK_CONTROL_MASK | GDK_ALT_MASK, GDK_KEY_hebrew_shin, 2, 0, 0);
    
    /* Should match Ctrl+Alt+A via QWERTY fallback */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_a, GDK_CONTROL_MASK | GDK_ALT_MASK), ==, GDK_KEY_MATCH_PARTIAL);
    
    destroy_mock_event (event);
    mk->active_groups_mask = old_mask;
}

static void
test_modifiers_alt (void)
{
    /* RUSSIAN layout (1), physical A key (11) -> 'ф' (Ef). User presses Alt+A. */
    GdkEvent *event = create_mock_event (mock_disp, 11, GDK_ALT_MASK, GDK_KEY_Cyrillic_ef, 1, 0, 0);
    
    /* Matches Alt+A via QWERTY fallback because Alt is an accelerator modifier. */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_a, GDK_ALT_MASK), ==, GDK_KEY_MATCH_PARTIAL);
    destroy_mock_event (event);
}

static void
test_modifiers_super (void)
{
    /* HEBREW layout (2), physical N key (12) -> 'מ' (Mem). User presses Super+N. */
    GdkEvent *event = create_mock_event (mock_disp, 12, GDK_SUPER_MASK, GDK_KEY_hebrew_mem, 2, 0, 0);
    
    /* Matches Super+N via QWERTY fallback because Super is an accelerator modifier. */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_n, GDK_SUPER_MASK), ==, GDK_KEY_MATCH_PARTIAL);
    destroy_mock_event (event);
}

static void
test_russian_plain_a (void)
{
    /* RUSSIAN layout (1), physical A key (11) -> 'ф' (Ef). No modifiers. */
    GdkEvent *event = create_mock_event (mock_disp, 11, 0, GDK_KEY_Cyrillic_ef, 1, 0, 0);
    
    /* Plain 'a' matches PARTIAL to support single-key shortcuts in non-text contexts. */
    g_assert_cmpint (gdk_key_event_matches (event, GDK_KEY_a, 0), ==, GDK_KEY_MATCH_PARTIAL);
    destroy_mock_event (event);
}

int
main (int argc, char *argv[])
{
  g_test_init (&argc, &argv, NULL);
  gtk_init ();

  mock_disp = g_object_new (mock_display_get_type (), NULL);
  mock_disp->keymap = g_object_new (mock_keymap_get_type (), NULL);

  g_test_add_func ("/gdkevents/key_matches/us_ctrl_n", test_us_ctrl_n);
  g_test_add_func ("/gdkevents/key_matches/ru_shift_n_consumed", test_ru_shift_n_consumed);
  g_test_add_func ("/gdkevents/key_matches/ru_ctrl_shift_n_consumed", test_ru_ctrl_shift_n_consumed);
  g_test_add_func ("/gdkevents/key_matches/hebrew_ctrl_n", test_hebrew_ctrl_n);
  g_test_add_func ("/gdkevents/key_matches/azerty_ctrl_a_regression", test_azerty_ctrl_a_regression);
  g_test_add_func ("/gdkevents/key_matches/arabic_azerty_fallback_ctrl_q", test_arabic_azerty_fallback_ctrl_q);
  g_test_add_func ("/gdkevents/key_matches/us_intl_ctrl_a", test_us_intl_ctrl_a);
  g_test_add_func ("/gdkevents/key_matches/hebrew_plain_n", test_hebrew_plain_n);
  g_test_add_func ("/gdkevents/key_matches/nonlatin_only_fallback", test_nonlatin_only_fallback);
  g_test_add_func ("/gdkevents/key_matches/four_layouts_fallback", test_four_layouts_fallback);
  g_test_add_func ("/gdkevents/key_matches/modifiers_alt", test_modifiers_alt);
  g_test_add_func ("/gdkevents/key_matches/modifiers_super", test_modifiers_super);
  g_test_add_func ("/gdkevents/key_matches/russian_plain_a", test_russian_plain_a);

  return g_test_run ();
}
