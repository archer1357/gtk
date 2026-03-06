/*
 * Copyright (C) 2026 Phosh.mobi e.V.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Author: Guido Günther <agx@sigxcpu.org>
 */

#include <gdk/wayland/gdkwayland.h>

#include "custom-layer-surface.h"

#include <gdk/gdk.h>


enum {
  PROP_0,
  PROP_CHILD,
  PROP_LAYER_SHELL,
  PROP_WL_OUTPUT,
  PROP_ANCHOR,
  PROP_LAYER,
  PROP_KBD_INTERACTIVITY,
  PROP_EXCLUSIVE_ZONE,
  PROP_MARGIN_TOP,
  PROP_MARGIN_BOTTOM,
  PROP_MARGIN_LEFT,
  PROP_MARGIN_RIGHT,
  PROP_LAYER_WIDTH,
  PROP_LAYER_HEIGHT,
  PROP_NAMESPACE,
  PROP_LAST_PROP
};

static GParamSpec *props[PROP_LAST_PROP];

enum {
  CONFIGURED,
  N_SIGNALS
};
static guint signals [N_SIGNALS];

/* FIXME:  GTK private API start */
typedef struct _GtkRootInterface
{
  /*< private >*/
  GTypeInterface g_iface;

  /*< public >*/
  GdkDisplay * (* get_display)  (GtkRoot *self);

  gpointer * (* get_constraint_solver) (GtkRoot *self);

  GtkWidget *  (* get_focus)    (GtkRoot   *self);
  void         (* set_focus)    (GtkRoot   *self,
                                 GtkWidget *focus);

} GtkRootInterface;


typedef struct _GtkNativeInterface
{
  /*< private >*/
  GTypeInterface g_iface;

  /*< public >*/
  GdkSurface *  (* get_surface)           (GtkNative    *self);
  GskRenderer * (* get_renderer)          (GtkNative    *self);

  void          (* get_surface_transform) (GtkNative    *self,
                                           double       *x,
                                           double       *y);

  void          (* layout)                (GtkNative    *self,
                                           int           width,
                                           int           height);
} GtkNativeInterface;


void         gtk_widget_render              (GtkWidget            *widget,
                                             GdkSurface           *surface,
                                             const cairo_region_t *region);

GskRenderer *           gsk_renderer_new_for_surface_full       (GdkSurface             *surface,
                                                                 gboolean                attach);

void                    gdk_surface_set_widget                  (GdkSurface             *self,
                                                                 gpointer                widget);

gboolean     _gtk_widget_get_alloc_needed   (GtkWidget *widget);
void         gtk_widget_ensure_allocate     (GtkWidget *widget);
void         _gtk_widget_set_visible_flag   (GtkWidget *widget,
                                             gboolean   visible);
gpointer     gtk_widget_get_css_node        (GtkWidget *widget);
void         gtk_widget_clear_resize_queued (GtkWidget *widget);
void         gtk_css_node_validate          (gpointer  *cssnode);
gboolean     gtk_main_do_event              (GdkEvent  *event);

/* GTK private API end */


typedef struct {
  struct wl_surface            *wl_surface;
  struct zwlr_layer_surface_v1 *layer_surface;

  guint                         anchor;
  guint                         layer;
  gboolean                      kbd_interactivity;
  int                           exclusive_zone;
  int                           margin_top, margin_bottom;
  int                           margin_left, margin_right;
  /* Requested size */
  int                           width, height;
  /* Size assigned by the compositor */
  int                           configured_width, configured_height;
  char                         *namespace;
  struct zwlr_layer_shell_v1   *layer_shell;
  struct wl_output             *wl_output;

  GtkWidget                    *child;
  GskRenderer                  *renderer;
  GdkCustomSurface             *custom_surface;
} CustomLayerSurfacePrivate;


static void custom_layer_surface_root_init   (GtkRootInterface *iface);
static void custom_layer_surface_native_init (GtkNativeInterface *iface);

G_DEFINE_TYPE_WITH_CODE (CustomLayerSurface, custom_layer_surface, GTK_TYPE_WIDGET,
                         G_ADD_PRIVATE (CustomLayerSurface)
                         G_IMPLEMENT_INTERFACE (GTK_TYPE_NATIVE,
                                                custom_layer_surface_native_init)
                         G_IMPLEMENT_INTERFACE (GTK_TYPE_ROOT,
                                                custom_layer_surface_root_init))

GListStore *layer_surface_list;

static GdkDisplay *
custom_layer_surface_root_get_display (GtkRoot *root)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (root);
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);

  if (priv->custom_surface)
    return gdk_surface_get_display (GDK_SURFACE (priv->custom_surface));

  return gdk_display_get_default ();
}

static void
custom_layer_surface_root_init (GtkRootInterface *iface)
{
  iface->get_display = custom_layer_surface_root_get_display;
}

static GdkSurface *
custom_layer_surface_native_get_surface (GtkNative *native)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (native);
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);

  return GDK_SURFACE (priv->custom_surface);
}

static GskRenderer *
custom_layer_surface_native_get_renderer (GtkNative *native)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (native);
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);

  return priv->renderer;
}

static void
custom_layer_surface_native_get_surface_transform (GtkNative *native,
                                                   double    *x,
                                                   double    *y)
{
  /* TODO: can't access any CSS boxes */
  *x = 0;
  *y = 0;
}


static void
custom_layer_surface_move_resize (CustomLayerSurface *self)
{
  GtkRequisition req;
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);

  if (!priv->custom_surface)
    return;

  gtk_widget_get_preferred_size (GTK_WIDGET (self), NULL, &req);
  gdk_custom_surface_present (priv->custom_surface,
                              MAX (1, req.width),
                              MAX (1, req.height));
}


static void
custom_layer_surface_present (CustomLayerSurface *self)
{
  GtkWidget *widget = GTK_WIDGET (self);

  if (!_gtk_widget_get_alloc_needed (widget))
    gtk_widget_ensure_allocate (widget);
  else if (gtk_widget_get_visible (widget))
    custom_layer_surface_move_resize (self);
  else
    g_debug ("doing nothing");
}


static void
custom_layer_surface_show (GtkWidget *widget)
{
  _gtk_widget_set_visible_flag (widget, TRUE);
  gtk_css_node_validate (gtk_widget_get_css_node (widget));
  gtk_widget_realize (widget);
  custom_layer_surface_present (CUSTOM_LAYER_SURFACE (widget));
  gtk_widget_map (widget);
}

static void
custom_layer_surface_hide (GtkWidget *widget)
{
  _gtk_widget_set_visible_flag (widget, FALSE);
  gtk_widget_unmap (widget);
}


static void
custom_layer_surface_native_layout (GtkNative *native,
                                    int        width,
                                    int        height)
{
  g_debug ("%s: %dx%d", __func__, width, height);

  gtk_widget_allocate (GTK_WIDGET (native), width, height, -1, NULL);
}

static void
custom_layer_surface_native_init (GtkNativeInterface *iface)
{
  iface->get_surface = custom_layer_surface_native_get_surface;
  iface->get_renderer = custom_layer_surface_native_get_renderer;
  iface->get_surface_transform = custom_layer_surface_native_get_surface_transform;
  iface->layout = custom_layer_surface_native_layout;
}

static gboolean
on_surface_render (GdkSurface     *surface,
                   cairo_region_t *region,
                   GtkWidget      *widget)
{
  gtk_widget_render (widget, surface, region);
  return TRUE;
}

static gboolean
on_surface_event (GdkSurface *surface,
                  GdkEvent   *event,
                  GtkWidget  *widget)
{
  return gtk_main_do_event (event);
}

static void
on_surface_compute_size (GdkCustomSurface *gdk_custom_surface,
                         GdkCustomSurfaceSize *size,
                         CustomLayerSurface *self)
{
  GtkWidget *widget = GTK_WIDGET (self);
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);
  int width, height;

  g_return_if_fail (GDK_IS_CUSTOM_SURFACE (gdk_custom_surface));
  g_return_if_fail (CUSTOM_IS_LAYER_SURFACE (self));

  /* Use the size we got from the compositor */
  width = priv->configured_width ?: priv->width;
  height = priv->configured_height ?: priv->height;

  g_debug ("Compute size: %dx%d", width, height);
  gdk_custom_surface_size_set_size (size, width, height);

  gtk_widget_clear_resize_queued (widget);
}

static struct zwlr_layer_surface_v1_listener layer_surface_listener;

static void
setup_layer_surface (CustomLayerSurface *self)
{
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);

  g_debug ("Setup %p: '%s'", self, priv->namespace);

  g_assert (priv->layer_shell);
  g_assert (priv->wl_surface);

  priv->layer_surface = zwlr_layer_shell_v1_get_layer_surface (priv->layer_shell,
                                                               priv->wl_surface,
                                                               priv->wl_output,
                                                               priv->layer,
                                                               priv->namespace ?: "");
  zwlr_layer_surface_v1_set_exclusive_zone (priv->layer_surface, priv->exclusive_zone);
  zwlr_layer_surface_v1_set_size (priv->layer_surface, priv->width, priv->height);
  zwlr_layer_surface_v1_set_anchor (priv->layer_surface, priv->anchor);
  zwlr_layer_surface_v1_set_margin (priv->layer_surface,
                                    priv->margin_top,
                                    priv->margin_right,
                                    priv->margin_bottom,
                                    priv->margin_left);
  zwlr_layer_surface_v1_set_keyboard_interactivity (priv->layer_surface, priv->kbd_interactivity);
  zwlr_layer_surface_v1_add_listener (priv->layer_surface,
                                      &layer_surface_listener,
                                      self);
  wl_surface_commit (priv->wl_surface);
}


static void
custom_layer_surface_realize (GtkWidget *widget)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (widget);
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);
  GdkDisplay *display = gdk_display_get_default ();

  priv->custom_surface = g_object_new (GDK_TYPE_WAYLAND_CUSTOM_SURFACE,
                                       "display", display,
                                       NULL);

  gdk_surface_set_widget (GDK_SURFACE (priv->custom_surface), widget);

  g_signal_connect (priv->custom_surface, "compute-size", G_CALLBACK (on_surface_compute_size), self);
  g_signal_connect (priv->custom_surface, "event", G_CALLBACK (on_surface_event), widget);
  g_signal_connect (priv->custom_surface, "render", G_CALLBACK (on_surface_render), self);

  GTK_WIDGET_CLASS (custom_layer_surface_parent_class)->realize (widget);

  priv->renderer = gsk_renderer_new_for_surface_full (GDK_SURFACE (priv->custom_surface), TRUE);
  priv->wl_surface = gdk_wayland_surface_get_wl_surface (GDK_WAYLAND_SURFACE (priv->custom_surface));

  setup_layer_surface (self);

  gtk_native_realize (GTK_NATIVE (self));
}


static void
custom_layer_surface_unrealize (GtkWidget *widget)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (widget);
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);

  gtk_native_unrealize (GTK_NATIVE (self));

  GTK_WIDGET_CLASS (custom_layer_surface_parent_class)->unrealize (widget);

  gsk_renderer_unrealize (priv->renderer);
  g_clear_object (&priv->renderer);

  if (priv->custom_surface)
    {
      g_signal_handlers_disconnect_by_func (priv->custom_surface, on_surface_render, widget);
      g_signal_handlers_disconnect_by_func (priv->custom_surface, on_surface_event, widget);
      g_signal_handlers_disconnect_by_func (priv->custom_surface, on_surface_compute_size, widget);
      gdk_surface_set_widget (GDK_SURFACE (priv->custom_surface), NULL);
    }

  g_clear_pointer (&priv->layer_surface, zwlr_layer_surface_v1_destroy);
  priv->wl_surface = NULL;
}


static void
custom_layer_surface_map (GtkWidget *widget)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (widget);
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);
  GdkDisplay *display = gdk_display_get_default ();

  g_debug ("Map %p", self);

  custom_layer_surface_move_resize (self);

  GTK_WIDGET_CLASS (custom_layer_surface_parent_class)->map (widget);

  /* Process all pending events, otherwise we end up sending ack configure
   * to a not yet configured surface */
  gdk_display_sync (display);

  if (priv->child && gtk_widget_get_visible (priv->child))
    gtk_widget_map (priv->child);
}


static void
custom_layer_surface_unmap (GtkWidget *widget)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (widget);
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);

  g_warn_if_fail (priv->custom_surface != NULL);

  GTK_WIDGET_CLASS (custom_layer_surface_parent_class)->unmap (widget);

  if (priv->custom_surface)
    gdk_surface_hide (GDK_SURFACE (priv->custom_surface));

  if (priv->child)
    gtk_widget_unmap (priv->child);
}


static void
custom_layer_surface_measure (GtkWidget      *widget,
                              GtkOrientation  orientation,
                              int             for_size,
                              int            *minimum,
                              int            *natural,
                              int            *minimum_baseline,
                              int            *natural_baseline)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (widget);
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);

  if (priv->child)
    gtk_widget_measure (priv->child,
                        orientation, for_size,
                        minimum, natural,
                        minimum_baseline, natural_baseline);
}


static void
custom_layer_surface_size_allocate (GtkWidget *widget,
                                    int        width,
                                    int        height,
                                    int        baseline)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (widget);
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);

  if (priv->child)
    gtk_widget_allocate (priv->child, width, height, baseline, NULL);
}


static void
layer_surface_configure (void                         *data,
                         struct zwlr_layer_surface_v1 *surface,
                         uint32_t                      serial,
                         uint32_t                      width,
                         uint32_t                      height)
{
  CustomLayerSurface *self = data;
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);

  g_debug ("%s", __func__);

  g_return_if_fail (CUSTOM_IS_LAYER_SURFACE (self));
  zwlr_layer_surface_v1_ack_configure (surface, serial);

  priv->configured_width = width;
  priv->configured_height = height;

  /* Inform GDK about our size change */
  gdk_wayland_custom_surface_handle_configure (priv->custom_surface, width, height);

  g_signal_emit (self, signals[CONFIGURED], 0);
}


/* Surface closed by compositor */
static void
layer_surface_closed (void                         *data,
                      struct zwlr_layer_surface_v1 *surface)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (data);
  CustomLayerSurfacePrivate *priv;

  g_return_if_fail (CUSTOM_IS_LAYER_SURFACE (self));
  priv = custom_layer_surface_get_instance_private (self);

  g_return_if_fail (priv->layer_surface == surface);
  g_debug ("Destroying layer surface '%s' (%p)", priv->namespace, self);
  zwlr_layer_surface_v1_destroy (priv->layer_surface);
  priv->layer_surface = NULL;

  custom_layer_surface_destroy (self);
}


static struct zwlr_layer_surface_v1_listener layer_surface_listener = {
  .configure = layer_surface_configure,
  .closed = layer_surface_closed,
};


static void
custom_layer_surface_set_property (GObject      *object,
                                   guint         property_id,
                                   const GValue *value,
                                   GParamSpec   *pspec)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (object);
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);
  int width, height;

  switch (property_id) {
  case PROP_CHILD:
    custom_layer_surface_set_child (self, g_value_get_object (value));
    break;
  case PROP_LAYER_SHELL:
    priv->layer_shell = g_value_get_pointer (value);
    break;
  case PROP_WL_OUTPUT:
    priv->wl_output = g_value_get_pointer (value);
    break;
  case PROP_ANCHOR:
    priv->anchor = g_value_get_uint (value);
    break;
  case PROP_LAYER:
    custom_layer_surface_set_layer (self, g_value_get_uint (value));
    break;
  case PROP_KBD_INTERACTIVITY:
    custom_layer_surface_set_kbd_interactivity (self, g_value_get_boolean (value));
    break;
  case PROP_EXCLUSIVE_ZONE:
    custom_layer_surface_set_exclusive_zone (self, g_value_get_int (value));
    break;
  case PROP_MARGIN_TOP:
    custom_layer_surface_set_margins (self,
                                      g_value_get_int (value),
                                      priv->margin_right,
                                      priv->margin_bottom,
                                      priv->margin_left);
    break;
  case PROP_MARGIN_BOTTOM:
    custom_layer_surface_set_margins (self,
                                      priv->margin_top,
                                      priv->margin_right,
                                      g_value_get_int (value),
                                      priv->margin_left);
    break;
  case PROP_MARGIN_LEFT:
    custom_layer_surface_set_margins (self,
                                      priv->margin_top,
                                      priv->margin_right,
                                      priv->margin_bottom,
                                      g_value_get_int (value));
    break;
  case PROP_MARGIN_RIGHT:
    custom_layer_surface_set_margins (self,
                                      priv->margin_top,
                                      g_value_get_int (value),
                                      priv->margin_bottom,
                                      priv->margin_left);
    break;
  case PROP_LAYER_WIDTH:
    width = g_value_get_uint (value);
    custom_layer_surface_set_size (self, width, priv->height);
    break;
  case PROP_LAYER_HEIGHT:
    height = g_value_get_uint (value);
    custom_layer_surface_set_size (self, priv->width, height);
    break;
  case PROP_NAMESPACE:
    if (g_set_str (&priv->namespace, g_value_get_string (value)))
      g_object_notify_by_pspec (G_OBJECT (self), props[PROP_NAMESPACE]);
    break;
  default:
    G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
    break;
  }
}


static void
custom_layer_surface_get_property (GObject    *object,
                                   guint       property_id,
                                   GValue     *value,
                                   GParamSpec *pspec)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (object);
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);

  switch (property_id) {
  case PROP_CHILD:
    g_value_set_object (value, priv->child);
    break;
  case PROP_LAYER_SHELL:
    g_value_set_pointer (value, priv->layer_shell);
    break;
  case PROP_WL_OUTPUT:
    g_value_set_pointer (value, priv->wl_output);
    break;
  case PROP_ANCHOR:
    g_value_set_uint (value, priv->anchor);
    break;
  case PROP_LAYER:
    g_value_set_uint (value, custom_layer_surface_get_layer (self));
    break;
  case PROP_KBD_INTERACTIVITY:
    g_value_set_boolean (value, priv->kbd_interactivity);
    break;
  case PROP_EXCLUSIVE_ZONE:
    g_value_set_int (value, priv->exclusive_zone);
    break;
  case PROP_MARGIN_TOP:
    g_value_set_int (value, priv->margin_top);
    break;
  case PROP_MARGIN_BOTTOM:
    g_value_set_int (value, priv->margin_bottom);
    break;
  case PROP_MARGIN_LEFT:
    g_value_set_int (value, priv->margin_left);
    break;
  case PROP_MARGIN_RIGHT:
    g_value_set_int (value, priv->margin_right);
    break;
  case PROP_LAYER_WIDTH:
    g_value_set_uint (value, priv->width);
    break;
  case PROP_LAYER_HEIGHT:
    g_value_set_uint (value, priv->height);
    break;
  case PROP_NAMESPACE:
    g_value_set_string (value, priv->namespace);
    break;
  default:
    G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
    break;
  }
}


static void
custom_layer_surface_constructed (GObject *object)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (object);

  G_OBJECT_CLASS (custom_layer_surface_parent_class)->constructed (object);

  g_list_store_append (layer_surface_list, self);

  g_object_unref (self);
}


static void
custom_layer_surface_dispose (GObject *object)
{
  CustomLayerSurface *self = CUSTOM_LAYER_SURFACE (object);
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);
  GdkSurface *gdk_surface = GDK_SURFACE (priv->custom_surface);

  g_clear_pointer (&priv->child, gtk_widget_unparent);

  g_clear_pointer (&priv->layer_surface, zwlr_layer_surface_v1_destroy);
  g_clear_pointer (&priv->namespace, g_free);

  G_OBJECT_CLASS (custom_layer_surface_parent_class)->dispose (object);

  g_clear_pointer (&gdk_surface, gdk_surface_destroy);
}


static void
custom_layer_surface_class_init (CustomLayerSurfaceClass *klass)
{
  GObjectClass *object_class = (GObjectClass *)klass;
  GtkWidgetClass *widget_class = (GtkWidgetClass *)klass;

  if (layer_surface_list == NULL)
    layer_surface_list = g_list_store_new (GTK_TYPE_WIDGET);

  object_class->constructed = custom_layer_surface_constructed;
  object_class->dispose = custom_layer_surface_dispose;
  object_class->set_property = custom_layer_surface_set_property;
  object_class->get_property = custom_layer_surface_get_property;

  widget_class->realize = custom_layer_surface_realize;
  widget_class->unrealize = custom_layer_surface_unrealize;
  widget_class->map = custom_layer_surface_map;
  widget_class->unmap = custom_layer_surface_unmap;
  widget_class->measure = custom_layer_surface_measure;
  widget_class->size_allocate = custom_layer_surface_size_allocate;
  widget_class->show = custom_layer_surface_show;
  widget_class->hide = custom_layer_surface_hide;

  props[PROP_CHILD] =
    g_param_spec_object ("child", NULL, NULL,
                         GTK_TYPE_WIDGET,
                         G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  props[PROP_LAYER_SHELL] =
    g_param_spec_pointer ("layer-shell", NULL, NULL,
                          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);

  props[PROP_WL_OUTPUT] =
    g_param_spec_pointer ("wl-output", NULL, NULL,
                          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);

  props[PROP_ANCHOR] =
    g_param_spec_uint ("anchor", NULL, NULL,
                       0, G_MAXUINT, 0,
                       G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);

  props[PROP_LAYER] =
    g_param_spec_uint ("layer", NULL, NULL,
                       0, G_MAXUINT, 0,
                       G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  props[PROP_KBD_INTERACTIVITY] =
    g_param_spec_boolean ("kbd-interactivity", NULL, NULL,
                          FALSE,
                          G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  props[PROP_EXCLUSIVE_ZONE] =
    g_param_spec_int ("exclusive-zone", NULL, NULL,
                      -1, G_MAXINT, 0,
                      G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  props[PROP_MARGIN_LEFT] =
    g_param_spec_int ("margin-left", NULL, NULL,
                      G_MININT, G_MAXINT, 0,
                      G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  props[PROP_MARGIN_RIGHT] =
    g_param_spec_int ("margin-right", NULL, NULL,
                      G_MININT, G_MAXINT, 0,
                      G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  props[PROP_MARGIN_TOP] =
    g_param_spec_int ("margin-top", NULL, NULL,
                      G_MININT, G_MAXINT, 0,
                      G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  props[PROP_MARGIN_BOTTOM] =
    g_param_spec_int ("margin-bottom", NULL, NULL,
                      G_MININT, G_MAXINT, 0,
                      G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  props[PROP_LAYER_WIDTH] =
    g_param_spec_uint ("layer-width", NULL, NULL,
                       0, G_MAXUINT, 0,
                       G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  props[PROP_LAYER_HEIGHT] =
    g_param_spec_uint ("layer-height", NULL, NULL,
                       0, G_MAXUINT, 0,
                       G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  props[PROP_NAMESPACE] =
    g_param_spec_string ("namespace", NULL, NULL,
                         "",
                         G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY | G_PARAM_STATIC_STRINGS);

  g_object_class_install_properties (object_class, PROP_LAST_PROP, props);

  /**
   * CustomLayerSurface::configured
   * @self: The #CustomLayerSurface instance.
   *
   * This signal is emitted once we received the configure event from the
   * compositor.
   */
  signals[CONFIGURED] =
    g_signal_new ("configured",
                  G_TYPE_FROM_CLASS (klass),
                  G_SIGNAL_RUN_LAST,
                  0,
                  NULL, NULL, NULL,
                  G_TYPE_NONE, 0);

  gtk_widget_class_set_layout_manager_type (widget_class, GTK_TYPE_BIN_LAYOUT);
}


static void
custom_layer_surface_init (CustomLayerSurface *self)
{
  g_object_ref_sink (self);
}


/**
 * custom_layer_surface_set_size:
 * @self: The #CustomLayerSurface
 * @width: the height in pixels
 * @height: the width in pixels
 *
 * Set the size of a layer surface. A value of '-1' indicates 'use old value'
 */
void
custom_layer_surface_set_size (CustomLayerSurface *self, int width, int height)
{
  CustomLayerSurfacePrivate *priv;
  int old_width, old_height;

  g_return_if_fail (CUSTOM_IS_LAYER_SURFACE (self));
  priv = custom_layer_surface_get_instance_private (self);

  if (priv->height == height && priv->width == width)
    return;

  old_width = priv->width;
  old_height = priv->height;

  if (width != -1)
    priv->width = width;

  if (height != -1)
    priv->height = height;

  if (gtk_widget_get_mapped (GTK_WIDGET (self))) {
    zwlr_layer_surface_v1_set_size (priv->layer_surface, priv->width, priv->height);
  }

  if (priv->height != old_height)
    g_object_notify_by_pspec (G_OBJECT (self), props[PROP_LAYER_HEIGHT]);

  if (priv->width != old_width)
    g_object_notify_by_pspec (G_OBJECT (self), props[PROP_LAYER_WIDTH]);
}


/**
 * custom_layer_surface_set_margins:
 * @self: The #CustomLayerSurface
 * @top: the top margin in pixels
 * @right: the right margin in pixels
 * @bottom: the bottom margin in pixels
 * @left: the left margin in pixels
 *
 * Set anchor margins of a layer surface.
 */
void
custom_layer_surface_set_margins (CustomLayerSurface *self, int top, int right, int bottom, int left)
{
  CustomLayerSurfacePrivate *priv;
  int old_top, old_bottom, old_left, old_right;

  g_return_if_fail (CUSTOM_IS_LAYER_SURFACE (self));
  priv = custom_layer_surface_get_instance_private (self);

  old_top = priv->margin_top;
  old_left = priv->margin_left;
  old_right = priv->margin_right;
  old_bottom = priv->margin_bottom;

  if (old_top == top && old_left == left && old_right == right && old_bottom == bottom)
    return;

  priv->margin_top = top;
  priv->margin_left = left;
  priv->margin_right = right;
  priv->margin_bottom = bottom;

  if (priv->layer_surface)
    zwlr_layer_surface_v1_set_margin (priv->layer_surface, top, right, bottom, left);

  if (old_top != top)
    g_object_notify_by_pspec (G_OBJECT (self), props[PROP_MARGIN_TOP]);
  if (old_bottom != bottom)
    g_object_notify_by_pspec (G_OBJECT (self), props[PROP_MARGIN_BOTTOM]);
  if (old_left != left)
    g_object_notify_by_pspec (G_OBJECT (self), props[PROP_MARGIN_LEFT]);
  if (old_right != right)
    g_object_notify_by_pspec (G_OBJECT (self), props[PROP_MARGIN_RIGHT]);
}


/**
 * custom_layer_surface_set_exclusive_zone:
 * @self: The #CustomLayerSurface
 * @zone: Size of the exclusive zone.
 *
 * Set exclusive zone of a layer surface.
 */
void
custom_layer_surface_set_exclusive_zone (CustomLayerSurface *self, int zone)
{
  CustomLayerSurfacePrivate *priv;
  int old_zone;

  g_return_if_fail (CUSTOM_IS_LAYER_SURFACE (self));
  priv = custom_layer_surface_get_instance_private (self);

  old_zone = priv->exclusive_zone;

  if (old_zone == zone)
    return;

  priv->exclusive_zone = zone;

  if (priv->layer_surface)
    zwlr_layer_surface_v1_set_exclusive_zone (priv->layer_surface, zone);

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_EXCLUSIVE_ZONE]);
}


/**
 * custom_layer_surface_set_keyboard_interactivity:
 * @self: The #CustomLayerSurface
 * @interactivity: %TRUE if the #CustomLayerSurface should receive keyboard input.
 *
 * Set keyboard ineractivity a layer surface.
 */
void
custom_layer_surface_set_kbd_interactivity (CustomLayerSurface *self, gboolean interactivity)
{
  CustomLayerSurfacePrivate *priv;

  g_return_if_fail (CUSTOM_IS_LAYER_SURFACE (self));
  priv = custom_layer_surface_get_instance_private (self);

  if (priv->kbd_interactivity == interactivity)
    return;

  priv->kbd_interactivity = interactivity;

  if (priv->layer_surface)
    zwlr_layer_surface_v1_set_keyboard_interactivity (priv->layer_surface, interactivity);

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_KBD_INTERACTIVITY]);
}

/**
 * custom_layer_surface_get_layer:
 * @self: The #CustomLayerSurface
 *
 * Gets the surfaces current layer.
 *
 * Returns: The layer
 */
guint32
custom_layer_surface_get_layer (CustomLayerSurface *self)
{
  CustomLayerSurfacePrivate *priv;

  g_return_val_if_fail (CUSTOM_IS_LAYER_SURFACE (self), 0);
  priv = custom_layer_surface_get_instance_private (self);

  return priv->layer;
}

/**
 * custom_layer_surface_set_layer:
 * @self: The #CustomLayerSurface
 * @layer: The layer.
 *
 * Sets the layer a layer-surface belongs to `layer`.
 */
void
custom_layer_surface_set_layer (CustomLayerSurface *self, guint32 layer)
{
  CustomLayerSurfacePrivate *priv;

  g_return_if_fail (CUSTOM_IS_LAYER_SURFACE (self));
  priv = custom_layer_surface_get_instance_private (self);

  if (priv->layer == layer)
    return;

  priv->layer = layer;

  if (priv->layer_surface)
    zwlr_layer_surface_v1_set_layer (priv->layer_surface, layer);

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_LAYER]);
}

/**
 * custom_layer_surface_get_wl_output:
 * @self: The #CustomLayerSurface
 *
 * Gets the output.
 *
 * Returns:(nullable)(transfer none): The output
 */
gpointer
custom_layer_surface_get_wl_output (CustomLayerSurface *self)
{
  CustomLayerSurfacePrivate *priv;

  g_return_val_if_fail (CUSTOM_IS_LAYER_SURFACE (self), 0);
  priv = custom_layer_surface_get_instance_private (self);

  return priv->wl_output;
}

void
custom_layer_surface_get_margins (CustomLayerSurface *self, int *top, int *right, int *bottom, int *left)
{
  CustomLayerSurfacePrivate *priv;

  g_return_if_fail (CUSTOM_IS_LAYER_SURFACE (self));
  priv = custom_layer_surface_get_instance_private (self);

  if (top)
    *top = priv->margin_top;

  if (right)
    *right = priv->margin_right;

  if (bottom)
    *bottom = priv->margin_bottom;

  if (left)
    *left = priv->margin_left;
}


void
custom_layer_surface_set_child (CustomLayerSurface *self,
                                GtkWidget          *child)
{
  CustomLayerSurfacePrivate *priv = custom_layer_surface_get_instance_private (self);

  g_return_if_fail (CUSTOM_IS_LAYER_SURFACE (self));
  g_return_if_fail (child == NULL || gtk_widget_get_parent (child) == NULL);

  if (priv->child == child)
    return;

  if (priv->child)
    gtk_widget_unparent (priv->child);

  priv->child = child;

  if (priv->child)
    {
      gtk_widget_set_parent (priv->child, GTK_WIDGET (self));
      gtk_widget_set_visible (GTK_WIDGET (self), TRUE);
    }

  g_object_notify_by_pspec (G_OBJECT (self), props[PROP_CHILD]);
}


void
custom_layer_surface_destroy (CustomLayerSurface *self)
{
  gboolean found;
  guint i;

  g_return_if_fail (CUSTOM_IS_LAYER_SURFACE (self));

  found = g_list_store_find (layer_surface_list, self, &i);
  g_assert (found);

  g_object_ref (self);

  g_list_store_remove (layer_surface_list, i);

  custom_layer_surface_hide (GTK_WIDGET (self));

  gtk_widget_unrealize (GTK_WIDGET (self));
  g_object_unref (self);
}
