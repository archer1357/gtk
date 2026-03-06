/*
 * Copyright (C) 2026 Phosh.mobi e.V.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Author: Guido Günther <agx@sigxcpu.org>
 */

#include "config.h"
#include "profile_conf.h"

#include <gio/gio.h>
#include <glib-unix.h>

#include <gtk/gtk.h>
#include <gdk/wayland/gdkwayland.h>

#include "wlr-layer-shell-unstable-v1-client-protocol.h"

#include "custom-layer-surface.h"

static struct wl_registry *registry;
static struct zwlr_layer_shell_v1 *layer_shell;
static CustomLayerSurface *window;

static void
registry_handle_global (void               *data,
                        struct wl_registry *reg,
                        uint32_t            name,
                        const char         *interface,
                        uint32_t            version)
{
  g_assert (registry == reg);

  if (!strcmp (interface, zwlr_layer_shell_v1_interface.name))
    layer_shell = wl_registry_bind (registry, name, &zwlr_layer_shell_v1_interface, 1);
}


static void
registry_handle_global_remove (void               *data,
                               struct wl_registry *reg,
                               uint32_t            name)
{
  g_assert (registry == reg);

  g_debug ("Global %d removed", name);
}


static const struct wl_registry_listener registry_listener = {
  registry_handle_global,
  registry_handle_global_remove
};


static gboolean
register_globals (void)
{
  GdkDisplay *display = gdk_display_get_default();
  struct wl_display *wl_display;

  if (!GDK_IS_WAYLAND_DISPLAY (display)) {
    g_warning ("Only Wayland supported");
    return FALSE;
  }

  wl_display = gdk_wayland_display_get_wl_display (display);
  registry = wl_display_get_registry (wl_display);
  wl_registry_add_listener (registry, &registry_listener, NULL);

  /* Wait until we have been notified about the wayland globals we require */
  gdk_display_sync (display);

  return TRUE;
}


static void
on_app_startup (GApplication *app)
{
  if (!register_globals ())
    g_application_quit (app);
}


static void
on_close_clicked (CustomLayerSurface *custom)
{
  custom_layer_surface_destroy (custom);
}


static void
on_new_surface_clicked (void)
{
  GtkWidget *custom, *button;

  button = g_object_new (GTK_TYPE_BUTTON,
                         "label", "Click to close",
                         "hexpand", TRUE,
                         "vexpand", TRUE,
                         NULL);
  custom = g_object_new (CUSTOM_TYPE_LAYER_SURFACE,
                         "layer-shell", layer_shell,
                         "layer-height", 200,
                         "layer", ZWLR_LAYER_SHELL_V1_LAYER_TOP,
                         "anchor", (ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
                                    ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT),
                         "namespace", "custom-surface",
                         "child", button,
                         NULL);
  g_signal_connect_swapped (button, "clicked", G_CALLBACK (on_close_clicked), custom);
  gtk_widget_set_visible (custom, TRUE);
}


static void
on_app_activate (GApplication *app)
{
  GtkWidget *widget, *box;

  g_debug ("Adding custom surface");

  g_assert (layer_shell);

  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
  widget = g_object_new (GTK_TYPE_BUTTON,
                         "label", "New surface",
                         "hexpand", TRUE,
                         "vexpand", TRUE,
                         NULL);
  g_signal_connect (widget, "clicked", G_CALLBACK (on_new_surface_clicked), NULL);
  gtk_box_append (GTK_BOX (box), widget);

  window = g_object_new (CUSTOM_TYPE_LAYER_SURFACE,
                         "layer-shell", layer_shell,
                         "layer-height", 200,
                         "layer", ZWLR_LAYER_SHELL_V1_LAYER_TOP,
                         "exclusive-zone", 200,
                         "anchor", (ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP |
                                    ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
                                    ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT),
                         "namespace", "custom-surface",
                         "child", box,
                         NULL);

  gtk_widget_set_visible (GTK_WIDGET (window), TRUE);
  g_application_hold (app);
}

static gboolean
on_shutdown_signal (gpointer user_data)
{
  GApplication *app = G_APPLICATION (user_data);

  g_application_release (app);

  return G_SOURCE_REMOVE;
}

int
main (int argc, char **argv)
{
  g_autofree char *version;
  gboolean ret;
  g_autoptr (GApplication) app = NULL;

  gtk_init ();

  ret = register_globals ();

  app = g_application_new ("org.gtk.CustomSurface", G_APPLICATION_DEFAULT_FLAGS);
  version = g_strdup_printf ("%s%s%s\n",
                             PACKAGE_VERSION,
                             g_strcmp0 (PROFILE, "devel") == 0 ? "-" : "",
                             g_strcmp0 (PROFILE, "devel") == 0 ? VCS_TAG : "");
  g_application_set_version (app, version);
  g_object_connect (app,
                    "signal::startup", on_app_startup, NULL,
                    "signal::activate", on_app_activate, NULL,
                    NULL);

  g_unix_signal_add (SIGINT, on_shutdown_signal, app);
  g_application_run (app, argc, argv);

  return !ret;
}
