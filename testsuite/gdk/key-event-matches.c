/* Tests for gdk_key_event_matches() with non-Latin keyboard layouts.
 *
 * The tested function matches a key event against a shortcut keyval+modifiers.
 * It can return:
 *   GDK_KEY_MATCH_EXACT   – modifiers and keyval match exactly
 *   GDK_KEY_MATCH_PARTIAL – modifiers match, same physical key via keycode
 *                           (used when active layout is non-Latin)
 *   GDK_KEY_MATCH_NONE   – no match
 *
 * The fix in commit 40baca7867 changed the level comparison in the partial-
 * match path from `keys[i].level == ev_level` (comparing the shortcut keyval's
 * keymap-entry level against the event's level) to `shcut_level == ev_level`
 * (comparing whether the shortcut wants Shift against whether the event has
 * Shift pressed). This made Ctrl+Shift+<key> work with non-Latin layouts.
 *
 * Layout model used in these tests (all on keycode 38, i.e. the 'A' key):
 *
 *   group 0 – QWERTY (US):  level 0 → GDK_KEY_a,  level 1 → GDK_KEY_A
 *   group 1 – Hebrew:       level 0 → U+05E9 (shin ש),  level 1 → Latin A
 *   group 2 – Russian:      level 0 → U+0444 (Cyrillic ef ф),
 *                           level 1 → U+0424 (Cyrillic EF Ф)
 *   group 3 – Arabic:       level 0 → U+0634 (sheen ش),  level 1 → U+0650 (kasra ِ)
 *
 * A second unrelated keycode 99 is registered for 'z' (group 0) to allow
 * testing that wrong keycodes never produce a match.
 */

#include "config.h"

#include <gtk/gtk.h>

/* Private headers – only available with -DGTK_COMPILATION / libgtk_static_dep */
#include "gdk/gdkeventsprivate.h"
#include "gdk/gdkkeysprivate.h"
#include "gdk/gdkdisplayprivate.h"
#include "gdk/gdksurfaceprivate.h"
#include "gdk/gdkkeysyms.h"
#include "gdk/gdkframeclockidleprivate.h"

/* ── physical key constants ─────────────────────────────────────────────── */

#define KEYCODE_A       38   /* The physical 'A' key */
#define KEYCODE_Z       99   /* An unrelated key */
#define KEYCODE_EQUAL   21   /* The physical '=' key (produces '+' with Shift) */

/* ── mock keymap ────────────────────────────────────────────────────────── */

typedef struct _MockKeymap      MockKeymap;
typedef struct _MockKeymapClass MockKeymapClass;

#define MOCK_TYPE_KEYMAP  (mock_keymap_get_type ())
GType mock_keymap_get_type (void);

struct _MockKeymap
{
  GdkKeymap parent;
};

struct _MockKeymapClass
{
  GdkKeymapClass parent_class;
};

G_DEFINE_TYPE (MockKeymap, mock_keymap, GDK_TYPE_KEYMAP)

/*
 * The core of the mock: given a keyval, return every (keycode, group, level)
 * triple that produces it in our simulated four-group layout.
 */
static gboolean
mock_keymap_get_entries_for_keyval (GdkKeymap *keymap,
                                    guint      keyval,
                                    GArray    *array)
{
  /* Full layout table: { keycode, group, level, keyval } */
  static const struct { guint keycode; guint group; guint level; guint keyval; } layout[] =
  {
    /* group 0 – QWERTY */
    { KEYCODE_A, 0, 0, GDK_KEY_a },
    { KEYCODE_A, 0, 1, GDK_KEY_A },

    /* group 1 – Hebrew */
    { KEYCODE_A, 1, 0, GDK_KEY_hebrew_shin },
    { KEYCODE_A, 1, 1, GDK_KEY_A },

    /* group 2 – Russian */
    { KEYCODE_A, 2, 0, GDK_KEY_Cyrillic_ef },
    { KEYCODE_A, 2, 1, GDK_KEY_Cyrillic_EF },

    /* group 3 – Arabic (no case distinction) */
    { KEYCODE_A, 3, 0, GDK_KEY_Arabic_sheen },
    { KEYCODE_A, 3, 1, GDK_KEY_Arabic_kasra },

    /* group 0 – equal/plus key */
    { KEYCODE_EQUAL, 0, 0, GDK_KEY_equal },
    { KEYCODE_EQUAL, 0, 1, GDK_KEY_plus },

    /* group 0 – an unrelated key */
    { KEYCODE_Z, 0, 0, GDK_KEY_z },
    { KEYCODE_Z, 0, 1, GDK_KEY_Z },
  };

  gboolean found = FALSE;

  for (guint i = 0; i < G_N_ELEMENTS (layout); i++)
    {
      if (layout[i].keyval == keyval)
        {
          GdkKeymapKey key = { layout[i].keycode, layout[i].group, layout[i].level };
          g_array_append_val (array, key);
          found = TRUE;
        }
    }

  return found;
}

static PangoDirection
mock_keymap_get_direction (GdkKeymap *keymap)
{
  return PANGO_DIRECTION_LTR;
}

static gboolean
mock_keymap_have_bidi_layouts (GdkKeymap *keymap)
{
  return FALSE;
}

static gboolean
mock_keymap_get_caps_lock_state (GdkKeymap *keymap)
{
  return FALSE;
}

static gboolean
mock_keymap_get_num_lock_state (GdkKeymap *keymap)
{
  return FALSE;
}

static gboolean
mock_keymap_get_scroll_lock_state (GdkKeymap *keymap)
{
  return FALSE;
}

static gboolean
mock_keymap_get_entries_for_keycode (GdkKeymap     *keymap,
                                     guint          hardware_keycode,
                                     GdkKeymapKey **keys,
                                     guint        **keyvals,
                                     int           *n_entries)
{
  *n_entries = 0;
  if (keys)   *keys   = NULL;
  if (keyvals) *keyvals = NULL;
  return FALSE;
}

static guint
mock_keymap_lookup_key (GdkKeymap          *keymap,
                        const GdkKeymapKey *key)
{
  return GDK_KEY_VoidSymbol;
}

static gboolean
mock_keymap_translate_keyboard_state (GdkKeymap       *keymap,
                                      guint            hardware_keycode,
                                      GdkModifierType  state,
                                      int              group,
                                      guint           *keyval,
                                      int             *effective_group,
                                      int             *level,
                                      GdkModifierType *consumed_modifiers)
{
  return FALSE;
}

static guint
mock_keymap_get_modifier_state (GdkKeymap *keymap)
{
  return 0;
}

static gint
mock_keymap_get_active_layout_index (GdkKeymap *keymap)
{
  return 0;
}

static gchar **
mock_keymap_get_layout_names (GdkKeymap *keymap)
{
  return NULL;
}

static void
mock_keymap_class_init (MockKeymapClass *klass)
{
  GdkKeymapClass *keymap_class = GDK_KEYMAP_CLASS (klass);

  keymap_class->get_direction            = mock_keymap_get_direction;
  keymap_class->have_bidi_layouts        = mock_keymap_have_bidi_layouts;
  keymap_class->get_caps_lock_state      = mock_keymap_get_caps_lock_state;
  keymap_class->get_num_lock_state       = mock_keymap_get_num_lock_state;
  keymap_class->get_scroll_lock_state    = mock_keymap_get_scroll_lock_state;
  keymap_class->get_entries_for_keyval   = mock_keymap_get_entries_for_keyval;
  keymap_class->get_entries_for_keycode  = mock_keymap_get_entries_for_keycode;
  keymap_class->lookup_key               = mock_keymap_lookup_key;
  keymap_class->translate_keyboard_state = mock_keymap_translate_keyboard_state;
  keymap_class->get_modifier_state       = mock_keymap_get_modifier_state;
  keymap_class->get_active_layout_index  = mock_keymap_get_active_layout_index;
  keymap_class->get_layout_names         = mock_keymap_get_layout_names;
}

static void
mock_keymap_init (MockKeymap *self)
{
}

/* ── mock display ───────────────────────────────────────────────────────── */

typedef struct _MockDisplay      MockDisplay;
typedef struct _MockDisplayClass MockDisplayClass;

#define MOCK_DISPLAY(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), mock_display_get_type (), MockDisplay))
#define MOCK_TYPE_DISPLAY  (mock_display_get_type ())
GType mock_display_get_type (void);

struct _MockDisplay
{
  GdkDisplay  parent;
  GdkKeymap  *keymap;
};

struct _MockDisplayClass
{
  GdkDisplayClass parent_class;
};

G_DEFINE_TYPE (MockDisplay, mock_display, GDK_TYPE_DISPLAY)

static GdkKeymap *
mock_display_get_keymap (GdkDisplay *display)
{
  return MOCK_DISPLAY (display)->keymap;
}

/* Minimal stubs for required pure-virtual vfuncs */
static const char *
mock_display_get_name (GdkDisplay *display)
{
  return "mock-display";
}

static void
mock_display_beep (GdkDisplay *display) {}

static void
mock_display_sync (GdkDisplay *display) {}

static void
mock_display_flush (GdkDisplay *display) {}

static void
mock_display_queue_events (GdkDisplay *display) {}

static gulong
mock_display_get_next_serial (GdkDisplay *display)
{
  return 0;
}

static GdkSeat *
mock_display_get_default_seat (GdkDisplay *display)
{
  return NULL;
}

static GListModel *
mock_display_get_monitors (GdkDisplay *display)
{
  return G_LIST_MODEL (g_list_store_new (GDK_TYPE_MONITOR));
}

static GdkMonitor *
mock_display_get_monitor_at_surface (GdkDisplay *display,
                                     GdkSurface *surface)
{
  return NULL;
}

static gboolean
mock_display_get_setting (GdkDisplay *display,
                          const char *name,
                          GValue     *value)
{
  return FALSE;
}

static GdkAppLaunchContext *
mock_display_get_app_launch_context (GdkDisplay *display)
{
  return NULL;
}

static void
mock_display_class_init (MockDisplayClass *klass)
{
  GdkDisplayClass *display_class = GDK_DISPLAY_CLASS (klass);

  display_class->get_keymap              = mock_display_get_keymap;
  display_class->get_name                = mock_display_get_name;
  display_class->beep                    = mock_display_beep;
  display_class->sync                    = mock_display_sync;
  display_class->flush                   = mock_display_flush;
  display_class->queue_events            = mock_display_queue_events;
  display_class->get_next_serial         = mock_display_get_next_serial;
  display_class->get_default_seat        = mock_display_get_default_seat;
  display_class->get_monitors            = mock_display_get_monitors;
  display_class->get_monitor_at_surface  = mock_display_get_monitor_at_surface;
  display_class->get_setting             = mock_display_get_setting;
  display_class->get_app_launch_context  = mock_display_get_app_launch_context;
}

static void
mock_display_init (MockDisplay *self)
{
  self->keymap = g_object_new (mock_keymap_get_type (),
                               "display", self,
                               NULL);
}

/* ── mock surface (concrete GdkSurface subclass) ───────────────────── */

typedef struct _MockSurface      MockSurface;
typedef struct _MockSurfaceClass MockSurfaceClass;

#define MOCK_TYPE_SURFACE  (mock_surface_get_type ())
GType mock_surface_get_type (void);

struct _MockSurface
{
  GdkSurface parent;
};

struct _MockSurfaceClass
{
  GdkSurfaceClass parent_class;
};

G_DEFINE_TYPE (MockSurface, mock_surface, GDK_TYPE_SURFACE)

static void
mock_surface_hide (GdkSurface *surface)
{
}

static void
mock_surface_get_geometry (GdkSurface *surface,
                            int        *x,
                            int        *y,
                            int        *width,
                            int        *height)
{
  if (x)      *x      = 0;
  if (y)      *y      = 0;
  if (width)  *width  = 1;
  if (height) *height = 1;
}

static void
mock_surface_get_root_coords (GdkSurface *surface,
                               int         x,
                               int         y,
                               int        *root_x,
                               int        *root_y)
{
  if (root_x) *root_x = x;
  if (root_y) *root_y = y;
}

static gboolean
mock_surface_get_device_state (GdkSurface      *surface,
                                GdkDevice       *device,
                                double          *x,
                                double          *y,
                                GdkModifierType *mask)
{
  return FALSE;
}

static void
mock_surface_set_input_region (GdkSurface     *surface,
                                cairo_region_t *shape_region)
{
}

static void
mock_surface_destroy (GdkSurface *surface,
                       gboolean    foreign_destroy)
{
}

static void
mock_surface_class_init (MockSurfaceClass *klass)
{
  GdkSurfaceClass *surface_class = GDK_SURFACE_CLASS (klass);

  surface_class->hide              = mock_surface_hide;
  surface_class->get_geometry      = mock_surface_get_geometry;
  surface_class->get_root_coords   = mock_surface_get_root_coords;
  surface_class->get_device_state  = mock_surface_get_device_state;
  surface_class->set_input_region  = mock_surface_set_input_region;
  surface_class->destroy           = mock_surface_destroy;
}

static void
mock_surface_init (MockSurface *self)
{
}

/* ── test fixture ──────────────────────────────────────────────────────── */

typedef struct
{
  GdkDisplay *display;
  GdkSurface *surface;
} Fixture;

static void
fixture_setup (Fixture *f, gconstpointer data)
{
  GdkFrameClock *frame_clock;
  f->display = g_object_new (mock_display_get_type (), NULL);

  frame_clock = _gdk_frame_clock_idle_new ();
  /* GdkSurface requires "display" and "frame-clock" to be set at construction time. */
  f->surface = g_object_new (MOCK_TYPE_SURFACE,
                              "display", f->display,
                              "frame-clock", frame_clock,
                              NULL);
  g_object_unref (frame_clock);
}

static void
fixture_teardown (Fixture *f, gconstpointer data)
{
  gdk_surface_destroy (f->surface);
  g_object_unref (f->display);
}

/* ── event builder helper ───────────────────────────────────────────────── */

/*
 * build_key_event:
 * @surface:   the surface (carries the display, needed by gdk_event_get_display)
 * @keycode:   hardware keycode
 * @state:     modifier state (GDK_CONTROL_MASK | GDK_SHIFT_MASK | …)
 * @group:     active keyboard group (0 = QWERTY, 1 = Hebrew, 2 = Russian, 3 = Arabic)
 * @level:     modifier level (0 = unshifted, 1 = shifted)
 * @keyval:    the translated keysym that the backend produced for this combination
 * @consumed:  modifier bits that were consumed during translation (usually Shift when level=1)
 *
 * translated[0] carries the full-state translation; translated[1] (no_lock) is
 * what gdk_key_event_matches() actually reads. We set both to the same values
 * for simplicity – the lock state doesn't affect these tests.
 */
static GdkEvent *
build_key_event (GdkSurface      *surface,
                 guint            keycode,
                 GdkModifierType  state,
                 guint            group,
                 guint            level,
                 guint            keyval,
                 GdkModifierType  consumed)
{
  GdkTranslatedKey tr = {
    .keyval   = keyval,
    .consumed = consumed,
    .layout   = group,
    .level    = level,
  };

  return gdk_key_event_new (GDK_KEY_PRESS,
                             surface,
                             NULL,    /* device – not needed for matching */
                             0,       /* time */
                             keycode,
                             state,
                             FALSE,   /* is_modifier */
                             &tr,     /* translated  (full state) */
                             &tr,     /* no_lock     (same – no CapsLock testing) */
                             NULL);   /* compose_sequence */
}

/* ── helpers for test assertions ────────────────────────────────────────── */

#define assert_matches(event, keyval, mods, expected) \
  G_STMT_START { \
    GdkKeyMatch _result = gdk_key_event_matches ((event), (keyval), (mods)); \
    if (_result != (expected)) \
      g_error ("%s:%d: expected %s got %s for shortcut %s+0x%x", \
               __FILE__, __LINE__, \
               key_match_name (expected), key_match_name (_result), \
               gdk_keyval_name (keyval), (guint)(mods)); \
  } G_STMT_END

static const char *
key_match_name (GdkKeyMatch m)
{
  switch (m)
    {
    case GDK_KEY_MATCH_NONE:    return "NONE";
    case GDK_KEY_MATCH_PARTIAL: return "PARTIAL";
    case GDK_KEY_MATCH_EXACT:   return "EXACT";
    default:                    return "?";
    }
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 1. QWERTY (Latin) baseline
 * ═══════════════════════════════════════════════════════════════════════════ */

/* 1.1  Ctrl+A pressed on QWERTY → exact match for <Ctrl>a shortcut */
static void
test_qwerty_ctrl_a_exact (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK,
                                   0, 0,          /* group=QWERTY, level=unshifted */
                                   GDK_KEY_a,
                                   0);            /* nothing consumed */
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_EXACT);
  gdk_event_unref (ev);
}

/* 1.2  Ctrl+Shift+A on QWERTY (level 1, keyval A) → exact for <Ctrl><Shift>a */
static void
test_qwerty_ctrl_shift_a_exact (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK,
                                   0, 1,          /* group=QWERTY, level=shifted */
                                   GDK_KEY_A,
                                   GDK_SHIFT_MASK); /* Shift consumed */
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GDK_KEY_MATCH_EXACT);
  gdk_event_unref (ev);
}

/* 1.3  Ctrl+Shift+Alt+A on QWERTY → exact for <Ctrl><Shift><Alt>a */
static void
test_qwerty_ctrl_shift_alt_a_exact (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK,
                                   0, 1,
                                   GDK_KEY_A,
                                   GDK_SHIFT_MASK);
  assert_matches (ev, GDK_KEY_a,
                  GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK,
                  GDK_KEY_MATCH_EXACT);
  gdk_event_unref (ev);
}

/* 1.4  Ctrl+Shift pressed but shortcut is Ctrl+a (no Shift) → NONE */
static void
test_qwerty_ctrl_shift_vs_ctrl_a_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK,
                                   0, 1,
                                   GDK_KEY_A,
                                   GDK_SHIFT_MASK);
  /* Shortcut is Ctrl+a, but event has Shift pressed (and not consumed) */
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* 1.5  Only Ctrl pressed, shortcut expects Ctrl+Shift+a → NONE */
static void
test_qwerty_ctrl_vs_ctrl_shift_a_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK,
                                   0, 0,
                                   GDK_KEY_a,
                                   0);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* 1.6  Ctrl+Alt pressed, shortcut is Ctrl+a → NONE (extra Alt) */
static void
test_qwerty_ctrl_alt_vs_ctrl_a_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_ALT_MASK,
                                   0, 0,
                                   GDK_KEY_a,
                                   0);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 2. Hebrew layout
 * ═══════════════════════════════════════════════════════════════════════════ */

/* 2.1  Ctrl + physical A key in Hebrew (shin, unshifted) → PARTIAL for <Ctrl>a */
static void
test_hebrew_ctrl_a_partial (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK,
                                   1, 0,              /* group=Hebrew, unshifted */
                                   GDK_KEY_hebrew_shin,
                                   0);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_PARTIAL);
  gdk_event_unref (ev);
}

/* 2.2  Ctrl+Shift + physical A in Hebrew (Latin A, level 1) → EXACT for <Ctrl><Shift>a
 * This is the main regression test: the old code compared keys[i].level (= 0,
 * because 'a' lives at level 0) against ev_level (= 1), so it returned NONE. */
static void
test_hebrew_ctrl_shift_a_partial (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK,
                                   1, 1,              /* group=Hebrew, shifted */
                                   GDK_KEY_A,
                                   GDK_SHIFT_MASK);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GDK_KEY_MATCH_EXACT);
  gdk_event_unref (ev);
}

/* 2.3  Ctrl+Shift+Alt + physical A in Hebrew → EXACT for <Ctrl><Shift><Alt>a */
static void
test_hebrew_ctrl_shift_alt_a_partial (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK,
                                   1, 1,
                                   GDK_KEY_A,
                                   GDK_SHIFT_MASK);
  assert_matches (ev, GDK_KEY_a,
                  GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK,
                  GDK_KEY_MATCH_EXACT);
  gdk_event_unref (ev);
}

/* 2.4  Ctrl+Shift + Hebrew, shortcut is Ctrl+a (no Shift) → NONE */
static void
test_hebrew_ctrl_shift_vs_ctrl_a_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK,
                                   1, 1,
                                   GDK_KEY_A,
                                   GDK_SHIFT_MASK);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* 2.5  Only Ctrl, shortcut expects Ctrl+Shift+a → NONE */
static void
test_hebrew_ctrl_vs_ctrl_shift_a_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK,
                                   1, 0,
                                   GDK_KEY_hebrew_shin,
                                   0);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* 2.6  Ctrl+Alt in Hebrew, shortcut is Ctrl+a → NONE (extra Alt) */
static void
test_hebrew_ctrl_alt_vs_ctrl_a_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_ALT_MASK,
                                   1, 0,
                                   GDK_KEY_hebrew_shin,
                                   0);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 3. Russian layout
 * ═══════════════════════════════════════════════════════════════════════════ */

/* 3.1  Ctrl + physical A in Russian (ef, unshifted) → PARTIAL for <Ctrl>a */
static void
test_russian_ctrl_a_partial (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK,
                                   2, 0,              /* group=Russian, unshifted */
                                   GDK_KEY_Cyrillic_ef,
                                   0);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_PARTIAL);
  gdk_event_unref (ev);
}

/* 3.2  Ctrl+Shift + physical A in Russian (EF, shifted) → PARTIAL for <Ctrl><Shift>a
 * Regression test: old code failed here. */
static void
test_russian_ctrl_shift_a_partial (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK,
                                   2, 1,
                                   GDK_KEY_Cyrillic_EF,
                                   GDK_SHIFT_MASK);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GDK_KEY_MATCH_PARTIAL);
  gdk_event_unref (ev);
}

/* 3.3  Ctrl+Shift+Alt + physical A in Russian → PARTIAL for <Ctrl><Shift><Alt>a */
static void
test_russian_ctrl_shift_alt_a_partial (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK,
                                   2, 1,
                                   GDK_KEY_Cyrillic_EF,
                                   GDK_SHIFT_MASK);
  assert_matches (ev, GDK_KEY_a,
                  GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK,
                  GDK_KEY_MATCH_PARTIAL);
  gdk_event_unref (ev);
}

/* 3.4  Ctrl+Shift in Russian, shortcut is Ctrl+a → NONE */
static void
test_russian_ctrl_shift_vs_ctrl_a_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK,
                                   2, 1,
                                   GDK_KEY_Cyrillic_EF,
                                   GDK_SHIFT_MASK);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* 3.5  Only Ctrl in Russian, shortcut expects Ctrl+Shift+a → NONE */
static void
test_russian_ctrl_vs_ctrl_shift_a_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK,
                                   2, 0,
                                   GDK_KEY_Cyrillic_ef,
                                   0);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* 3.6  Ctrl+Alt in Russian, shortcut is Ctrl+a → NONE */
static void
test_russian_ctrl_alt_vs_ctrl_a_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_ALT_MASK,
                                   2, 0,
                                   GDK_KEY_Cyrillic_ef,
                                   0);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 4. Arabic layout
 * ═══════════════════════════════════════════════════════════════════════════ */

/* 4.1  Ctrl + physical A in Arabic (sheen, unshifted) → PARTIAL for <Ctrl>a */
static void
test_arabic_ctrl_a_partial (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK,
                                   3, 0,              /* group=Arabic, unshifted */
                                   GDK_KEY_Arabic_sheen,
                                   0);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_PARTIAL);
  gdk_event_unref (ev);
}

/* 4.2  Ctrl+Shift + physical A in Arabic (kasra) → PARTIAL for <Ctrl><Shift>a
 * Regression test: old code failed here. */
static void
test_arabic_ctrl_shift_a_partial (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK,
                                   3, 1,              /* level=1 because Shift was pressed */
                                   GDK_KEY_Arabic_kasra,
                                   GDK_SHIFT_MASK);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GDK_KEY_MATCH_PARTIAL);
  gdk_event_unref (ev);
}

/* 4.3  Ctrl+Shift+Alt + physical A in Arabic → PARTIAL for <Ctrl><Shift><Alt>a */
static void
test_arabic_ctrl_shift_alt_a_partial (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK,
                                   3, 1,
                                   GDK_KEY_Arabic_kasra,
                                   GDK_SHIFT_MASK);
  assert_matches (ev, GDK_KEY_a,
                  GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK,
                  GDK_KEY_MATCH_PARTIAL);
  gdk_event_unref (ev);
}

/* 4.4  Ctrl+Shift in Arabic, shortcut is Ctrl+a → NONE */
static void
test_arabic_ctrl_shift_vs_ctrl_a_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK,
                                   3, 1,
                                   GDK_KEY_Arabic_sheen,
                                   GDK_SHIFT_MASK);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* 4.5  Only Ctrl in Arabic, shortcut expects Ctrl+Shift+a → NONE */
static void
test_arabic_ctrl_vs_ctrl_shift_a_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK,
                                   3, 0,
                                   GDK_KEY_Arabic_kasra,
                                   0);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * 5. Cross-layout edge cases
 * ═══════════════════════════════════════════════════════════════════════════ */

/* 5.1  Wrong physical key in Hebrew → NONE (keycode 99 doesn't map to 'a') */
static void
test_wrong_keycode_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_Z,        /* wrong physical key */
                                   GDK_CONTROL_MASK,
                                   1, 0,
                                   GDK_KEY_hebrew_shin,   /* pretend shin on wrong key */
                                   0);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* 5.2  No modifiers at all → NONE for <Ctrl>a */
static void
test_no_modifiers_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   0,               /* no modifiers */
                                   0, 0,
                                   GDK_KEY_a,
                                   0);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* 5.3  Shift consumed by translation on QWERTY: <Ctrl>plus should still be EXACT
 * even if Shift was pressed, because 'plus' implies the Shift. */
static void
test_qwerty_shift_consumed_ctrl_plus_exact (Fixture *f, gconstpointer data)
{
  /* Ctrl+Shift pressed, producing 'plus'. Shift is consumed. */
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_EQUAL,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK,
                                   0, 1,
                                   GDK_KEY_plus,
                                   GDK_SHIFT_MASK);  /* Shift consumed */
  /* Shortcut is <Ctrl>plus. Modifier check ignores the consumed Shift.
   * ev_keyval == shcut_keyval_shifted (both are 'plus'). So EXACT. */
  assert_matches (ev, GDK_KEY_plus, GDK_CONTROL_MASK, GDK_KEY_MATCH_EXACT);
  gdk_event_unref (ev);
}

/* 5.4  CapsLock on (GDK_LOCK_MASK set): the function strips it, match still works */
static void
test_qwerty_caps_lock_ignored (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK | GDK_LOCK_MASK, /* CapsLock on */
                                   0, 0,
                                   GDK_KEY_a,
                                   0);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK, GDK_KEY_MATCH_EXACT);
  gdk_event_unref (ev);
}

/* 5.5  Hebrew: wrong keycode → NONE even with correct modifiers */
static void
test_hebrew_wrong_keycode_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_Z,
                                   GDK_CONTROL_MASK | GDK_SHIFT_MASK,
                                   1, 1,
                                   GDK_KEY_hebrew_shin,
                                   GDK_SHIFT_MASK);
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

/* 5.6  Russian: Ctrl+A → NONE for <Ctrl><Shift>a (level mismatch) */
static void
test_russian_unshifted_vs_shifted_shortcut_none (Fixture *f, gconstpointer data)
{
  GdkEvent *ev = build_key_event (f->surface,
                                   KEYCODE_A,
                                   GDK_CONTROL_MASK,
                                   2, 0,
                                   GDK_KEY_Cyrillic_ef,
                                   0);
  /* shcut_level = 1 (Shift in shortcut), ev_level = 0 → no match */
  assert_matches (ev, GDK_KEY_a, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GDK_KEY_MATCH_NONE);
  gdk_event_unref (ev);
}

int
main (int argc, char *argv[])
{
  (g_test_init) (&argc, &argv, NULL);

  /* We need GDK initialised so that GdkEvent types are registered. */
  gtk_init ();

#define ADD_TEST(path, func) \
  g_test_add ((path), Fixture, NULL, fixture_setup, (func), fixture_teardown)

  /* 1. QWERTY baseline */
  ADD_TEST ("/key-event-matches/qwerty/ctrl-a/exact",                 test_qwerty_ctrl_a_exact);
  ADD_TEST ("/key-event-matches/qwerty/ctrl-shift-a/exact",           test_qwerty_ctrl_shift_a_exact);
  ADD_TEST ("/key-event-matches/qwerty/ctrl-shift-alt-a/exact",       test_qwerty_ctrl_shift_alt_a_exact);
  ADD_TEST ("/key-event-matches/qwerty/ctrl-shift-vs-ctrl-a/none",    test_qwerty_ctrl_shift_vs_ctrl_a_none);
  ADD_TEST ("/key-event-matches/qwerty/ctrl-vs-ctrl-shift-a/none",    test_qwerty_ctrl_vs_ctrl_shift_a_none);
  ADD_TEST ("/key-event-matches/qwerty/ctrl-alt-vs-ctrl-a/none",      test_qwerty_ctrl_alt_vs_ctrl_a_none);

  /* 2. Hebrew */
  ADD_TEST ("/key-event-matches/hebrew/ctrl-a/partial",               test_hebrew_ctrl_a_partial);
  ADD_TEST ("/key-event-matches/hebrew/ctrl-shift-a/exact",           test_hebrew_ctrl_shift_a_partial);
  ADD_TEST ("/key-event-matches/hebrew/ctrl-shift-alt-a/exact",       test_hebrew_ctrl_shift_alt_a_partial);
  ADD_TEST ("/key-event-matches/hebrew/ctrl-shift-vs-ctrl-a/none",    test_hebrew_ctrl_shift_vs_ctrl_a_none);
  ADD_TEST ("/key-event-matches/hebrew/ctrl-vs-ctrl-shift-a/none",    test_hebrew_ctrl_vs_ctrl_shift_a_none);
  ADD_TEST ("/key-event-matches/hebrew/ctrl-alt-vs-ctrl-a/none",      test_hebrew_ctrl_alt_vs_ctrl_a_none);

  /* 3. Russian */
  ADD_TEST ("/key-event-matches/russian/ctrl-a/partial",              test_russian_ctrl_a_partial);
  ADD_TEST ("/key-event-matches/russian/ctrl-shift-a/partial",        test_russian_ctrl_shift_a_partial);
  ADD_TEST ("/key-event-matches/russian/ctrl-shift-alt-a/partial",    test_russian_ctrl_shift_alt_a_partial);
  ADD_TEST ("/key-event-matches/russian/ctrl-shift-vs-ctrl-a/none",   test_russian_ctrl_shift_vs_ctrl_a_none);
  ADD_TEST ("/key-event-matches/russian/ctrl-vs-ctrl-shift-a/none",   test_russian_ctrl_vs_ctrl_shift_a_none);
  ADD_TEST ("/key-event-matches/russian/ctrl-alt-vs-ctrl-a/none",     test_russian_ctrl_alt_vs_ctrl_a_none);

  /* 4. Arabic */
  ADD_TEST ("/key-event-matches/arabic/ctrl-a/partial",               test_arabic_ctrl_a_partial);
  ADD_TEST ("/key-event-matches/arabic/ctrl-shift-a/partial",         test_arabic_ctrl_shift_a_partial);
  ADD_TEST ("/key-event-matches/arabic/ctrl-shift-alt-a/partial",     test_arabic_ctrl_shift_alt_a_partial);
  ADD_TEST ("/key-event-matches/arabic/ctrl-shift-vs-ctrl-a/none",    test_arabic_ctrl_shift_vs_ctrl_a_none);
  ADD_TEST ("/key-event-matches/arabic/ctrl-vs-ctrl-shift-a/none",    test_arabic_ctrl_vs_ctrl_shift_a_none);

  /* 5. Edge cases */
  ADD_TEST ("/key-event-matches/edge/wrong-keycode/none",             test_wrong_keycode_none);
  ADD_TEST ("/key-event-matches/edge/no-modifiers/none",              test_no_modifiers_none);
  ADD_TEST ("/key-event-matches/edge/shift-consumed-ctrl-plus/exact", test_qwerty_shift_consumed_ctrl_plus_exact);
  ADD_TEST ("/key-event-matches/edge/caps-lock-ignored/exact",        test_qwerty_caps_lock_ignored);
  ADD_TEST ("/key-event-matches/edge/hebrew-wrong-keycode/none",      test_hebrew_wrong_keycode_none);
  ADD_TEST ("/key-event-matches/edge/russian-level-mismatch/none",    test_russian_unshifted_vs_shifted_shortcut_none);

#undef ADD_TEST

  return g_test_run ();
}
