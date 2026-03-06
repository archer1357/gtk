#pragma once

#include "gdkcustomsurface.h"
#include "gdkcustomsurfacesize.h"

G_BEGIN_DECLS


struct _GdkCustomSurfaceInterface
{
  GTypeInterface g_iface;

  gboolean (* present) (GdkCustomSurface *custom_surface,
                        int               width,
                        int               height);
};

void gdk_custom_surface_notify_compute_size (GdkCustomSurface     *surface,
                                             GdkCustomSurfaceSize *size);

G_END_DECLS
