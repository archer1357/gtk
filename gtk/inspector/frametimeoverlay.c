/*
 * Copyright © 2026 Benjamin Otte
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library. If not, see <http://www.gnu.org/licenses/>.
 *
 * Authors: Benjamin Otte <otte@gnome.org>
 */

#include "config.h"

#include "frametimeoverlay.h"

#include "gtkwidget.h"
#include "gtkwindow.h"
#include "gtknative.h"
#include "gtkmain.h"

#define WIDTH 300
#define HEIGHT 50

struct _GtkFrameTimeOverlay
{
  GtkInspectorOverlay parent_instance;
};

struct _GtkFrameTimeOverlayClass
{
  GtkInspectorOverlayClass parent_class;
};

G_DEFINE_TYPE (GtkFrameTimeOverlay, gtk_frame_time_overlay, GTK_TYPE_INSPECTOR_OVERLAY)

#if GLIB_CHECK_VERSION(2, 87, 3)
static uint64_t
get_monotonic_time (void)
{
G_GNUC_BEGIN_IGNORE_DEPRECATIONS
  return g_get_monotonic_time_ns ();
G_GNUC_END_IGNORE_DEPRECATIONS
}
#else
static uint64_t
get_monotonic_time (void)
{
  return 1000 * g_get_monotonic_time ();
}
#endif

static gboolean
draw_point (guint32 *data,
            gsize    size,
            guint32  color,
            uint64_t t,
            uint64_t max_time,
            uint64_t ns_scale)
{
  t = max_time - t;
  t = (t + ns_scale - 1) / ns_scale;
  if (t >= size)
    return FALSE;

  data[t] = color;
  return TRUE;
}
            
static void
gtk_frame_time_overlay_get_timeline_values (GdkFrameClock *clock,
                                            gsize          size,
                                            uint64_t      *end_time,
                                            uint64_t      *ns_per_pixel)
{
  GdkFrameTimings *timings;
  gint64 presentation, predicted, refresh;

  timings = gdk_frame_clock_get_current_timings (clock);
  predicted = gdk_frame_timings_get_predicted_presentation_time (timings) * 1000;
  gdk_frame_clock_get_refresh_info (clock, 
                                    gdk_frame_clock_get_frame_time (clock),
                                    &refresh,
                                    &presentation);
  presentation *= 1000;
  refresh *= 1000;
  if (presentation == 0)
    presentation = predicted;

  /* We assume that the predicted presentation time of this frame is the
   * newest time we might get */
  *end_time = ((predicted - presentation + refresh - 1) / refresh
              * refresh + presentation);
  *ns_per_pixel = refresh / size;
}

static void
gtk_frame_time_overlay_snapshot (GtkInspectorOverlay *overlay,
                                 GtkSnapshot         *snapshot,
                                 GskRenderNode       *node,
                                 GtkWidget           *widget)
{
  guint32 *data;
  guint32 color;
  gsize width, height, stride, size;
  gint64 start, end, i;
  GdkFrameClock *clock;
  GdkFrameTimings *timings;
  graphene_rect_t bounds;
  gboolean has_bounds;
  GBytes *bytes;
  GdkTexture *texture;
  uint64_t max_time, scale, t;

  clock = gtk_widget_get_frame_clock (widget);
  start = gdk_frame_clock_get_frame_counter (clock);
  end = gdk_frame_clock_get_history_start (clock);
  if (end >= start)
    return;

  width = 50;
  height = 300;
  height = MIN (height, gtk_widget_get_width (widget));
  size = width * height;
  stride = sizeof (guint32) * width;
  data = g_malloc0_n (stride, height);

  gtk_frame_time_overlay_get_timeline_values (clock, width, &max_time, &scale);

  /* all the predicted resentation times in blue */
  color = 0xFF0000FF;
  for (i = start; i >= end; i--)
    {
      timings = gdk_frame_clock_get_timings (clock, i);
      g_assert (timings);

      t = gdk_frame_timings_get_predicted_presentation_time (timings) * 1000;
      if (!draw_point (data, size, color, t, max_time, scale))
        break;
      color = 0xFF0000C0;
      t = gdk_frame_timings_get_presentation_time (timings) * 1000;
      if (t > 0)
        {
          if (!draw_point (data, size, 0xFF6000C0, t, max_time, scale))
            break;
        }
    }


  /* all the frame times in green */
  color = 0xFF00FF00;
  for (i = start; i >= end; i--)
    {
      timings = gdk_frame_clock_get_timings (clock, i);
      g_assert (timings);

      t = gdk_frame_timings_get_frame_time (timings) * 1000;
      if (!draw_point (data, size, color, t, max_time, scale))
        break;
      color = 0xFF00C000;
    }

  /* a red dot for the current time */
  t = get_monotonic_time ();
  draw_point (data, size, 0xFFFF0000, t, max_time, scale);

  if (GTK_IS_WINDOW (widget))
    {
      GtkWidget *child = gtk_window_get_child (GTK_WINDOW (widget));
      if (!child ||
          !gtk_widget_compute_bounds (child, widget, &bounds))
        has_bounds = gtk_widget_compute_bounds (widget, widget, &bounds);
      else
        has_bounds = gtk_widget_compute_bounds (child, widget, &bounds);
    }
   else
    {
      has_bounds = gtk_widget_compute_bounds (widget, widget, &bounds);
    }

  bytes = g_bytes_new_take (data, stride * height);
  texture = gdk_memory_texture_new (width, height,
                                    GDK_MEMORY_DEFAULT,
                                    bytes,
                                    stride);
  g_bytes_unref (bytes);

  gtk_snapshot_save (snapshot);
  if (has_bounds)
    gtk_snapshot_translate (snapshot, &GRAPHENE_POINT_INIT (bounds.origin.x + bounds.size.width, bounds.origin.y));
  gtk_snapshot_rotate (snapshot, 90);

  gtk_snapshot_append_color (snapshot, &(GdkRGBA) { 0, 0, 0, 0.75 }, &GRAPHENE_RECT_INIT(0, 0, width, height));
  gtk_snapshot_append_texture (snapshot, texture, &GRAPHENE_RECT_INIT(0, 0, width, height));

  gtk_snapshot_restore (snapshot);

  g_object_unref (texture);
}

static void
gtk_frame_time_overlay_class_init (GtkFrameTimeOverlayClass *klass)
{
  GtkInspectorOverlayClass *overlay_class = GTK_INSPECTOR_OVERLAY_CLASS (klass);

  overlay_class->snapshot = gtk_frame_time_overlay_snapshot;
}

static void
gtk_frame_time_overlay_init (GtkFrameTimeOverlay *self)
{
}

GtkInspectorOverlay *
gtk_frame_time_overlay_new (void)
{
  GtkFrameTimeOverlay *self;

  self = g_object_new (GTK_TYPE_FRAME_TIME_OVERLAY, NULL);

  return GTK_INSPECTOR_OVERLAY (self);
}

