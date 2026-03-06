/*
 * Copyright (C) 2026 Phosh.mobi e.V.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#pragma once

#include <gtk/gtk.h>

#include "wlr-layer-shell-unstable-v1-client-protocol.h"

G_BEGIN_DECLS

#define CUSTOM_TYPE_LAYER_SURFACE                 (custom_layer_surface_get_type ())

G_DECLARE_DERIVABLE_TYPE (CustomLayerSurface, custom_layer_surface, CUSTOM, LAYER_SURFACE, GtkWidget)

/**
 * CustomLayerSurfaceClass
 * @parent_class: The parent class
 * @configured: invoked when layer surface is configured
 */
struct _CustomLayerSurfaceClass
{
  GtkWidgetClass parent_class;

};



G_BEGIN_DECLS

void                              custom_layer_surface_set_size(CustomLayerSurface *self,
                                                                int                 width,
                                                                int                 height);
void                              custom_layer_surface_set_margins(CustomLayerSurface *self,
                                                                   int                 top,
                                                                   int                 right,
                                                                   int                 bottom,
                                                                   int                 left);
void                              custom_layer_surface_set_exclusive_zone(CustomLayerSurface *self,
                                                                          int                 zone);
void                              custom_layer_surface_set_kbd_interactivity(CustomLayerSurface *self,
                                                                            gboolean interactivity);
guint32                           custom_layer_surface_get_layer (CustomLayerSurface *self);
void                              custom_layer_surface_set_layer (CustomLayerSurface *self,
                                                                 guint32              layer);
void                              custom_layer_surface_get_margins       (CustomLayerSurface *self,
                                                                         int                 *top,
                                                                         int                 *right,
                                                                         int                 *bottom,
                                                                         int                 *left);
gpointer                          custom_layer_surface_get_wl_output (CustomLayerSurface *self);

void                              custom_layer_surface_set_child (CustomLayerSurface *self,
								  GtkWidget   *child);
void                              custom_layer_surface_destroy (CustomLayerSurface *self);

G_END_DECLS
