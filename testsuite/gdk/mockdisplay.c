#include "config.h"
#include <gtk/gtk.h>
#include "mockdisplay.h"

/* --- Mock Data --- */
typedef struct {
  guint keycode;
  int group;
  int level;
  guint keyval;
} MockKeyEntry;

static MockKeyEntry mock_keys[] = {
  /* Physical Key 'N' (Bottom row, right) 
   * On QWERTY: 'n'
   * On Russian: 'т' (Te)
   * On Hebrew: 'מ' (Mem)
   * On US-Intl: 'n'
   * On Arabic: 'ى' (Alef Maksura)
   */
  { 12, 0, 0, GDK_KEY_n },
  { 12, 0, 1, GDK_KEY_N },
  { 12, 1, 0, GDK_KEY_Cyrillic_te },
  { 12, 1, 1, GDK_KEY_Cyrillic_TE },
  { 12, 2, 0, GDK_KEY_hebrew_mem },
  { 12, 2, 1, GDK_KEY_hebrew_mem },
  { 12, 3, 0, GDK_KEY_n }, /* US-Intl (Group 3) */
  { 12, 3, 1, GDK_KEY_N },
  { 12, 4, 0, GDK_KEY_Arabic_alefmaksura }, /* Arabic (Group 4) */
  { 12, 4, 1, GDK_KEY_Arabic_alefmaksura },

  /* Physical Key 'Q' (Top row, left) 
   * On QWERTY: 'q'
   * On Russian: 'й' (Short I)
   * On Hebrew: '/' (Slash) - Verified via uploaded image
   * On US-Intl: 'q'
   * On AZERTY: 'a'
   */
  { 10, 0, 0, GDK_KEY_q },
  { 10, 0, 1, GDK_KEY_Q },
  { 10, 1, 0, GDK_KEY_Cyrillic_shorti },
  { 10, 1, 1, GDK_KEY_Cyrillic_SHORTI },
  { 10, 2, 0, GDK_KEY_slash },
  { 10, 2, 1, GDK_KEY_slash },
  { 10, 3, 0, GDK_KEY_q }, /* US-Intl */
  { 10, 3, 1, GDK_KEY_Q },
  { 10, 5, 0, GDK_KEY_a }, /* AZERTY (Group 5) */
  { 10, 5, 1, GDK_KEY_A },

  /* Physical Key 'A' (Home row, left)
   * On QWERTY: 'a'
   * On Russian: 'ф' (Ef)
   * On Hebrew: 'ש' (Shin) - Verified via uploaded image
   * On AZERTY: 'q'
   */
  { 11, 0, 0, GDK_KEY_a },
  { 11, 0, 1, GDK_KEY_A },
  { 11, 1, 0, GDK_KEY_Cyrillic_ef },
  { 11, 1, 1, GDK_KEY_Cyrillic_EF },
  { 11, 2, 0, GDK_KEY_hebrew_shin },
  { 11, 2, 1, GDK_KEY_hebrew_shin },
  { 11, 5, 0, GDK_KEY_q }, /* AZERTY */
  { 11, 5, 1, GDK_KEY_Q },
};

G_DEFINE_TYPE (MockKeymap, mock_keymap, GDK_TYPE_KEYMAP)

static void mock_keymap_init (MockKeymap *keymap) {
  keymap->active_groups_mask = 0xFFFFFFFF;
}

static gboolean
mock_keymap_get_entries_for_keycode (GdkKeymap     *keymap,
                                     guint          hardware_keycode,
                                     GdkKeymapKey **keys,
                                     guint        **keyvals,
                                     int           *n_entries)
{
  MockKeymap *mock = (MockKeymap *) keymap;
  GArray *k_arr = g_array_new (FALSE, FALSE, sizeof (GdkKeymapKey));
  GArray *v_arr = g_array_new (FALSE, FALSE, sizeof (guint));
  
  for (size_t i = 0; i < G_N_ELEMENTS (mock_keys); i++)
    {
      if (mock_keys[i].keycode == hardware_keycode &&
          (mock->active_groups_mask & (1 << mock_keys[i].group)))
        {
          GdkKeymapKey k = { mock_keys[i].keycode, mock_keys[i].group, mock_keys[i].level };
          g_array_append_val (k_arr, k);
          g_array_append_val (v_arr, mock_keys[i].keyval);
        }
    }
  
  if (k_arr->len > 0)
    {
      *n_entries = k_arr->len;
      *keys = (GdkKeymapKey *) g_array_free (k_arr, FALSE);
      *keyvals = (guint *) g_array_free (v_arr, FALSE);
      return TRUE;
    }
    
  g_array_free (k_arr, TRUE);
  g_array_free (v_arr, TRUE);
  return FALSE;
}

static gboolean
mock_keymap_get_entries_for_keyval (GdkKeymap     *keymap,
                                    guint          keyval,
                                    GArray        *array)
{
  MockKeymap *mock = (MockKeymap *) keymap;
  gboolean found = FALSE;
  for (size_t i = 0; i < G_N_ELEMENTS (mock_keys); i++)
    {
      if (mock_keys[i].keyval == keyval &&
          (mock->active_groups_mask & (1 << mock_keys[i].group)))
        {
          GdkKeymapKey k = { mock_keys[i].keycode, mock_keys[i].group, mock_keys[i].level };
          g_array_append_val (array, k);
          found = TRUE;
        }
    }
  return found;
}

static void
mock_keymap_class_init (MockKeymapClass *klass)
{
  klass->parent_class.get_entries_for_keycode = mock_keymap_get_entries_for_keycode;
  klass->parent_class.get_entries_for_keyval = mock_keymap_get_entries_for_keyval;
}

G_DEFINE_TYPE (MockDisplay, mock_display, GDK_TYPE_DISPLAY)

static void mock_display_init (MockDisplay *display) {}

static GdkKeymap *mock_display_get_keymap (GdkDisplay *display) {
    return ((MockDisplay *)display)->keymap;
}

static void mock_display_class_init (MockDisplayClass *klass) {
    klass->parent_class.get_keymap = mock_display_get_keymap;
}

G_DEFINE_TYPE (MockFrameClock, mock_frame_clock, GDK_TYPE_FRAME_CLOCK)

static void mock_frame_clock_init (MockFrameClock *clock) {}
static void mock_frame_clock_freeze (GdkFrameClock *clock) {}
static void mock_frame_clock_thaw (GdkFrameClock *clock) {}

static void mock_frame_clock_class_init (MockFrameClockClass *klass) {
    klass->parent_class.freeze = mock_frame_clock_freeze;
    klass->parent_class.thaw = mock_frame_clock_thaw;
}

G_DEFINE_TYPE (MockSurface, mock_surface, GDK_TYPE_SURFACE)

static void mock_surface_init (MockSurface *surface) {}

static void
mock_surface_destroy (GdkSurface *surface,
                      gboolean    foreign_destroy)
{
  /* No-op: MockSurface has no backend resources to release. */
}

static void
mock_surface_class_init (MockSurfaceClass *klass)
{
  GDK_SURFACE_CLASS (klass)->destroy = mock_surface_destroy;
}

GdkEvent *
create_mock_event (MockDisplay *display, guint keycode, GdkModifierType state, guint keyval, int layout, int level, GdkModifierType consumed)
{
    /* Create the frame clock first; it is a construct-time property of GdkSurface. */
    GdkFrameClock *frame_clock = g_object_new (mock_frame_clock_get_type (), NULL);

    /* Use g_object_new() so GObject clears the in-construction flag and
     * gdk_surface_constructed() (which asserts frame_clock != NULL) is called. */
    GdkSurface *surface = g_object_new (mock_surface_get_type (),
                                        "display",    display,
                                        "frame-clock", frame_clock,
                                        NULL);
    /* g_object_new took its own reference to both; drop the local one. */
    g_object_unref (frame_clock);

    /* GdkEvent types are GTypeInstance, not GObject, so g_type_create_instance is correct. */
    GdkEvent *event = (GdkEvent *) g_type_create_instance (GDK_TYPE_KEY_EVENT);
    GdkKeyEvent *key_event = (GdkKeyEvent *) event;

    event->event_type = GDK_KEY_PRESS;
    event->surface = g_object_ref (surface);
    /* Drop the local surface ref; the event now owns it. */
    g_object_unref (surface);

    key_event->keycode = keycode;
    key_event->state = state;
    key_event->translated[1].keyval = keyval;
    key_event->translated[1].layout = layout;
    key_event->translated[1].level = level;
    key_event->translated[1].consumed = consumed;

    return event;
}

void
destroy_mock_event (GdkEvent *event)
{
    /* Mark as destroyed so gdk_surface_finalize's GDK_SURFACE_DESTROYED check
     * doesn't emit the "losing last reference to undestroyed surface" warning
     * and doesn't call _gdk_surface_destroy() recursively.
     * We also NULL the frame_clock to prevent gdk_surface_set_frame_clock(surface, NULL)
     * from running in the destroy path (frame_clock's refcount is managed by GdkSurface). */
    event->surface->destroyed = TRUE;
    gdk_event_unref (event);
}