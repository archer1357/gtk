#pragma once

#include "gdk/gdkdisplayprivate.h"
#include "gdk/gdkeventsprivate.h"
#include "gdk/gdkframeclockprivate.h"
#include "gdk/gdkkeysprivate.h"
#include "gdk/gdksurfaceprivate.h"
#include <gdk/gdk.h>

G_BEGIN_DECLS

/* --- MockKeymap --- */
typedef struct _MockKeymap MockKeymap;
typedef struct _MockKeymapClass MockKeymapClass;

struct _MockKeymap
{
  GdkKeymap parent_instance;
  guint active_groups_mask;
};
struct _MockKeymapClass
{
  GdkKeymapClass parent_class;
};

GType mock_keymap_get_type (void);

/* --- MockDisplay --- */
typedef struct _MockDisplay MockDisplay;
typedef struct _MockDisplayClass MockDisplayClass;

struct _MockDisplay
{
  GdkDisplay parent_instance;
  GdkKeymap *keymap;
};
struct _MockDisplayClass
{
  GdkDisplayClass parent_class;
};

GType mock_display_get_type (void);

/* --- MockFrameClock --- */
typedef struct _MockFrameClock MockFrameClock;
typedef struct _MockFrameClockClass MockFrameClockClass;

struct _MockFrameClock
{
  GdkFrameClock parent_instance;
};
struct _MockFrameClockClass
{
  GdkFrameClockClass parent_class;
};

GType mock_frame_clock_get_type (void);

/* --- MockSurface --- */
typedef struct _MockSurface MockSurface;
typedef struct _MockSurfaceClass MockSurfaceClass;

struct _MockSurface
{
  GdkSurface parent_instance;
};
struct _MockSurfaceClass
{
  GdkSurfaceClass parent_class;
};

GType mock_surface_get_type (void);

/* Helper functions */
GdkEvent *create_mock_event (MockDisplay *display, guint keycode, GdkModifierType state, guint keyval, int layout, int level, GdkModifierType consumed);
void destroy_mock_event (GdkEvent *event);

G_END_DECLS
