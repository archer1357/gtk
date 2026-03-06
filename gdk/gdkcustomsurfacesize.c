/* GDK - The GIMP Drawing Kit
 * Copyright (C) 2026 Phosh.mobi e.V.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library. If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "config.h"

#include "gdkcustomsurfacesizeprivate.h"

/**
 * GdkCustomSurfaceSize:
 *
 * Contains information that is useful to compute the size of a custom surface.
 *
 * Since: 4.24
 */

G_DEFINE_POINTER_TYPE (GdkCustomSurfaceSize, gdk_custom_surface_size)

void
gdk_custom_surface_size_init (GdkCustomSurfaceSize *size)
{
  *size = (GdkCustomSurfaceSize) { 0 };
}

/**
 * gdk_custom_surface_size_set_size:
 * @size: a `GdkCustomSurfaceSize`
 * @width: the width
 * @height: the height
 *
 * Sets the size the custom surface prefers to be resized to.
 *
 * Since: 4.24
 */
void
gdk_custom_surface_size_set_size (GdkCustomSurfaceSize *size,
				  int                   width,
				  int                   height)
{
  size->width = width;
  size->height = height;
}
