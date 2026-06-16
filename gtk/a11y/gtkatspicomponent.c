/* gtkatspicomponent.c: AT-SPI Component implementation
 *
 * Copyright 2020 Red Hat, Inc.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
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
 * License along with this library; if not, see <http://www.gnu.org/licenses/>.
 */

#include "config.h"

#include "gtkatspicomponentprivate.h"

#include "gtkatspicontextprivate.h"
#include "gtkatspiprivate.h"
#include "gtkatspiutilsprivate.h"
#include "gtkatspisocket.h"
#include "gtkpopover.h"

#include "a11y/atspi/atspi-component.h"

static GtkAccessible *
find_first_accessible_non_socket (GtkAccessible *accessible)
{
  GtkAccessible *parent = gtk_accessible_get_accessible_parent (accessible);

  while (parent != NULL)
    {
      g_object_unref (parent);

      if (!GTK_IS_AT_SPI_SOCKET (parent))
        return parent;

      parent = gtk_accessible_get_accessible_parent (parent);
    }

  return NULL;
}

/**
 *
 * accessible_at_point:
 * @parent the place to start
 * @x the grandparent-relative coordinates
 * @y the grandparent-relative coordinates
 * @children_only whether to disallow returning the parent of the search if no
 *   children matched. Grandchildren etc are allowed either way.
 *
 * Coordinates are relative to the parent of the "parent" parameter, to match
 * the at-spi protocol.
 */
static GtkAccessible *
accessible_at_point (GtkAccessible *parent,
                     int            x,
                     int            y,
                     bool           children_only)
{
  GtkAccessible *result = NULL;
  graphene_point_t window_point;
  graphene_point_t parent_point;
  int px, py, width, height;

  if (!gtk_accessible_get_bounds (parent, &px, &py, &width, &height))
    return NULL;

  if (!children_only && x >= px && x <= px + width && y >= py && y <= py + height)
    result = parent;

  // convert point from grandparent to parent coordinates, ready to pass to children as their grandparent
  GtkAccessible *grandparent = gtk_accessible_get_accessible_parent (parent);
  if (grandparent != NULL)
    {
      graphene_matrix_t grandparent_transform;
      if (!gtk_accessible_get_root_surface_transform (grandparent, &grandparent_transform))
        {
          return NULL;
        }
      graphene_matrix_transform_point (&grandparent_transform, &GRAPHENE_POINT_INIT (x, y), &window_point);

      graphene_matrix_t inverse_parent_transform;
      if (!gtk_accessible_get_root_surface_transform (parent, &inverse_parent_transform))
        {
          return NULL;
        }
      graphene_matrix_inverse (&inverse_parent_transform, &inverse_parent_transform);
      graphene_matrix_transform_point (&inverse_parent_transform, &window_point, &parent_point);

      x = roundf(parent_point.x);
      y = roundf(parent_point.y);
    }

  // now we only use about parent-relative coords which are stored in x, y

  // FIXME: this doesn't check z-order or hitboxes, it just assumes first-paint-first
  for (GtkAccessible *child = gtk_accessible_get_first_accessible_child (parent);
       child != NULL;
       child = gtk_accessible_get_next_accessible_sibling (child))
    {
      GtkAccessible *found = accessible_at_point (child, x, y, FALSE);
      g_object_unref (child);
      if (found)
        result = found;
    }

  return result;
}

static void
component_handle_method (GDBusConnection       *connection,
                         const gchar           *sender,
                         const gchar           *object_path,
                         const gchar           *interface_name,
                         const gchar           *method_name,
                         GVariant              *parameters,
                         GDBusMethodInvocation *invocation,
                         gpointer               user_data)
{
  GtkATContext *self = user_data;
  GtkAccessible *accessible = gtk_at_context_get_accessible (self);

  if (GTK_IS_AT_SPI_SOCKET (accessible))
     accessible = find_first_accessible_non_socket (accessible);

  if (g_strcmp0 (method_name, "Contains") == 0)
    {
      int x, y;
      int bounds_x, bounds_y, width, height;
      AtspiCoordType coordtype;
      gboolean ret;

      g_variant_get (parameters, "(iiu)", &x, &y, &coordtype);

      graphene_matrix_t transform;
      gtk_at_spi_transform_atspi_to_parent (accessible, coordtype, &transform);
      graphene_point_t point;
      graphene_matrix_transform_point (&transform, &GRAPHENE_POINT_INIT (x, y), &point);

      if (gtk_accessible_get_bounds (accessible, &bounds_x, &bounds_y, &width, &height))
        ret = (int)roundf(point.x) >= bounds_x && (int)roundf(point.x) <= bounds_x + width && (int)roundf(point.y) >= bounds_y && (int)roundf(point.y) <= bounds_y + height;
       else
        ret = FALSE;

      g_dbus_method_invocation_return_value (invocation, g_variant_new ("(b)", ret));
    }
  else if (g_strcmp0 (method_name, "GetAccessibleAtPoint") == 0)
    {
      int x, y;
      AtspiCoordType coordtype;
      GtkAccessible *child;

      g_variant_get (parameters, "(iiu)", &x, &y, &coordtype);

      graphene_matrix_t transform;
      gtk_at_spi_transform_atspi_to_parent (accessible, coordtype, &transform);
      graphene_point_t point;
      graphene_matrix_transform_point (&transform, &GRAPHENE_POINT_INIT (x, y), &point);

      child = accessible_at_point (accessible, point.x, point.y, TRUE);
      if (!child)
        {
          g_dbus_method_invocation_return_value (invocation, g_variant_new ("(@(so))", gtk_at_spi_null_ref ()));
        }
      else
        {
          GtkATContext *context = gtk_accessible_get_at_context (child);
          GtkAtSpiContext *ctx = GTK_AT_SPI_CONTEXT (context);

          /* Realize the ATContext in order to get its ref */
          gtk_at_context_realize (context);

          g_dbus_method_invocation_return_value (invocation, g_variant_new ("(@(so))", gtk_at_spi_context_to_ref (ctx)));

          g_object_unref (context);
        }
    }
  else if (g_strcmp0 (method_name, "GetExtents") == 0)
    {
      AtspiCoordType coordtype;
      // have to keep using int due to ABI, otherwise floats would make more sense
      int x, y, width, height;
      graphene_rect_t rect;

      if (!gtk_accessible_get_bounds (accessible, &x, &y, &width, &height))
        {
          g_dbus_method_invocation_return_error_literal (invocation,
                                                         G_DBUS_ERROR,
                                                         G_DBUS_ERROR_FAILED,
                                                         "Could not get extents");
          return;
      }

      g_variant_get (parameters, "(u)", &coordtype);

      graphene_matrix_t transform;
      if (!gtk_at_spi_transform_parent_to_atspi (accessible, coordtype, &transform))
        {
          g_dbus_method_invocation_return_error_literal (invocation,
                                                         G_DBUS_ERROR,
                                                         G_DBUS_ERROR_FAILED,
                                                         "Could not transform extents");
          return;
        }
      else
        {
          graphene_matrix_transform_bounds (&transform, &GRAPHENE_RECT_INIT (x, y, width, height), &rect);
        }

      g_dbus_method_invocation_return_value (invocation, g_variant_new ("((iiii))", (int)rect.origin.x, (int)rect.origin.y, (int)rect.size.width, (int)rect.size.height));
    }
  else if (g_strcmp0 (method_name, "GetPosition") == 0)
    {
      // TODO remove copy pasting
      AtspiCoordType coordtype;
      // have to keep using int due to ABI, otherwise floats would make more sense
      int x, y, width, height;
      graphene_rect_t rect;

      if (!gtk_accessible_get_bounds (accessible, &x, &y, &width, &height))
        {
          g_dbus_method_invocation_return_error_literal (invocation,
                                                         G_DBUS_ERROR,
                                                         G_DBUS_ERROR_FAILED,
                                                         "Could not get extents");
          return;
        }

      g_variant_get (parameters, "(u)", &coordtype);

      graphene_matrix_t transform;
      if (!gtk_at_spi_transform_parent_to_atspi (accessible, coordtype, &transform))
        {
          g_dbus_method_invocation_return_error_literal (invocation,
                                                         G_DBUS_ERROR,
                                                         G_DBUS_ERROR_FAILED,
                                                         "Could not transform extents");
          return;
        }
      else
        {
          graphene_matrix_transform_bounds (&transform, &GRAPHENE_RECT_INIT (x, y, width, height), &rect);
        }

      g_dbus_method_invocation_return_value (invocation, g_variant_new ("((ii))", (int)rect.origin.x, (int)rect.origin.y));
    }
  else if (g_strcmp0 (method_name, "GetSize") == 0)
    {
      // TODO remove copy pasting
      AtspiCoordType coordtype;
      // have to keep using int due to ABI, otherwise floats would make more sense
      int x, y, width, height;
      graphene_rect_t rect;

      if (!gtk_accessible_get_bounds (accessible, &x, &y, &width, &height))
        {
          g_dbus_method_invocation_return_error_literal (invocation,
                                                         G_DBUS_ERROR,
                                                         G_DBUS_ERROR_FAILED,
                                                         "Could not get extents");
          return;
        }

      g_variant_get (parameters, "(u)", &coordtype);

      graphene_matrix_t transform;
      if (!gtk_at_spi_transform_parent_to_atspi (accessible, coordtype, &transform))
        {
          g_dbus_method_invocation_return_error_literal (invocation,
                                                         G_DBUS_ERROR,
                                                         G_DBUS_ERROR_FAILED,
                                                         "Could not transform extents");
          return;
        }
      else
        {
          graphene_matrix_transform_bounds (&transform, &GRAPHENE_RECT_INIT (x, y, width, height), &rect);
        }

      g_dbus_method_invocation_return_value (invocation, g_variant_new ("((ii))", (int)rect.size.width, (int)rect.size.height));
    }
  else if (g_strcmp0 (method_name, "GetLayer") == 0)
    {
      AtspiComponentLayer layer;

      if (self->accessible_role == GTK_ACCESSIBLE_ROLE_WINDOW)
        layer = ATSPI_COMPONENT_LAYER_WINDOW;
      else if (GTK_IS_POPOVER (accessible))
        layer = ATSPI_COMPONENT_LAYER_POPUP;
      else
        layer = ATSPI_COMPONENT_LAYER_WIDGET;

      g_dbus_method_invocation_return_value (invocation, g_variant_new ("(u)", layer));
    }
  else if (g_strcmp0 (method_name, "GetMDIZOrder") == 0)
    {
      g_dbus_method_invocation_return_value (invocation, g_variant_new ("(n)", 0));
    }
  else if (g_strcmp0 (method_name, "GrabFocus") == 0)
    {
      g_dbus_method_invocation_return_error_literal (invocation, G_DBUS_ERROR, G_DBUS_ERROR_NOT_SUPPORTED, "");
    }
  else if (g_strcmp0 (method_name, "GetAlpha") == 0)
    {
      double opacity = 1.0;

      if (GTK_IS_WIDGET (accessible))
        opacity = gtk_widget_get_opacity (GTK_WIDGET (accessible));

      g_dbus_method_invocation_return_value (invocation, g_variant_new ("(d)", opacity));
    }
  else if (g_strcmp0 (method_name, "SetExtents") == 0)
    {
      g_dbus_method_invocation_return_error_literal (invocation, G_DBUS_ERROR, G_DBUS_ERROR_NOT_SUPPORTED, "");
    }
  else if (g_strcmp0 (method_name, "SetPosition") == 0)
    {
      g_dbus_method_invocation_return_error_literal (invocation, G_DBUS_ERROR, G_DBUS_ERROR_NOT_SUPPORTED, "");
    }
  else if (g_strcmp0 (method_name, "SetSize") == 0)
    {
      g_dbus_method_invocation_return_error_literal (invocation, G_DBUS_ERROR, G_DBUS_ERROR_NOT_SUPPORTED, "");
    }
  else if (g_strcmp0 (method_name, "ScrollTo") == 0)
    {
      g_dbus_method_invocation_return_error_literal (invocation, G_DBUS_ERROR, G_DBUS_ERROR_NOT_SUPPORTED, "");
    }
  else if (g_strcmp0 (method_name, "ScrollToPoint") == 0)
    {
      g_dbus_method_invocation_return_error_literal (invocation, G_DBUS_ERROR, G_DBUS_ERROR_NOT_SUPPORTED, "");
    }
}

static const GDBusInterfaceVTable component_vtable = {
  component_handle_method,
};

const GDBusInterfaceVTable *
gtk_atspi_get_component_vtable (GtkAccessible *accessible)
{
  return &component_vtable;
}
