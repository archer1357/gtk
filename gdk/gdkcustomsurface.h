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
 */

#pragma once

#if !defined(__GDK_H_INSIDE__) && !defined(GTK_COMPILATION)
#error "Only <gdk/gdk.h> can be included directly."
#endif

#include <gdk/gdksurface.h>

G_BEGIN_DECLS

#define GDK_TYPE_CUSTOM_SURFACE (gdk_custom_surface_get_type ())

GDK_AVAILABLE_IN_ALL
G_DECLARE_INTERFACE (GdkCustomSurface, gdk_custom_surface, GDK, CUSTOM_SURFACE, GObject)

GDK_AVAILABLE_IN_ALL
gboolean gdk_custom_surface_present (GdkCustomSurface *custom_surface,
				     int               width,
				     int               height);
void     gdk_custom_surface_update_size (GdkCustomSurface *custom_surface,
                                         int               width,
                                         int               height);

G_END_DECLS
