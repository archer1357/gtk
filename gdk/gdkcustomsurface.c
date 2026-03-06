/*
 * Copyright © 2026 Phosh.mobi e.V.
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
 * Authors: Guido Günther <agx@sigxpcu.org>
 *
 * based on gdkdragsurface.c by Matthias Clasen <mclasen@redhat.com>
 */

#include "config.h"

#include "gdkprivate.h"
#include "gdkdisplayprivate.h"
#include "gdkcustomsurfaceprivate.h"
#include <glib/gi18n-lib.h>

/**
 * GdkCustomSurface:
 *
 * A custom surface.
 */

/**
 * GdkCustomSurfaceInterface:
 *
 * The `GdkCustomSurfaceInterface` implementation is private to GDK.
 */

G_DEFINE_INTERFACE (GdkCustomSurface, gdk_custom_surface, GDK_TYPE_SURFACE)

enum
{
  COMPUTE_SIZE,

  N_SIGNALS
};

static guint signals[N_SIGNALS] = { 0 };

void
gdk_custom_surface_notify_compute_size (GdkCustomSurface     *surface,
					GdkCustomSurfaceSize *size)
{
  g_signal_emit (surface, signals[COMPUTE_SIZE], 0, size);
}

static gboolean
gdk_custom_surface_default_present (GdkCustomSurface *custom_surface,
				    int          width,
				    int          height)
{
  return FALSE;
}

static void
gdk_custom_surface_default_init (GdkCustomSurfaceInterface *iface)
{
  iface->present = gdk_custom_surface_default_present;

  /**
   * GdkCustomSurface::compute-size:
   * @surface: a `GdkCustomSurface`
   * @size: (type Gdk.CustomSurfaceSize): the size of the custom surface
   *
   * Emitted when the size for the surface needs to be computed, when it is
   * present.
   *
   * This signal will normally be emitted during the native surface layout
   * cycle when the surface size needs to be recomputed.
   *
   * It is the responsibility of the custom surface user to handle this signal
   * and compute the desired size of the surface, storing the computed size
   * in the [struct@Gdk.CustomSurfaceSize] object that is passed to the signal
   * handler, using [method@Gdk.CustomSurfaceSize.set_size].
   *
   * Failing to set a size will result in an arbitrary size being used
   * as a result.
   *
   * Since: 4.24
   */
  signals[COMPUTE_SIZE] =
    g_signal_new (I_("compute-size"),
                  GDK_TYPE_CUSTOM_SURFACE,
                  G_SIGNAL_RUN_LAST,
                  0,
                  NULL, NULL,
                  NULL,
                  G_TYPE_NONE, 1,
                  GDK_TYPE_CUSTOM_SURFACE_SIZE);
}

/**
 * gdk_custom_surface_present:
 * @custom_surface: the `GdkCustomSurface` to show
 * @width: the unconstrained custom_surface width to layout
 * @height: the unconstrained custom_surface height to layout
 *
 * Present @custom_surface.
 *
 * Returns: %FALSE if it failed to be presented, otherwise %TRUE.
 */
gboolean
gdk_custom_surface_present (GdkCustomSurface *custom_surface,
                            int               width,
                            int               height)
{
  g_return_val_if_fail (GDK_IS_CUSTOM_SURFACE (custom_surface), FALSE);
  g_return_val_if_fail (width > 0, FALSE);
  g_return_val_if_fail (height > 0, FALSE);

  return GDK_CUSTOM_SURFACE_GET_IFACE (custom_surface)->present (custom_surface, width, height);
}
