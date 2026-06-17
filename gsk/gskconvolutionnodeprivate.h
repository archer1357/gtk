/* GSK - The GTK Scene Kit
 *
 * Copyright 2026  Red Hat, Inc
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
 */

#pragma once

#if !defined (__GSK_H_INSIDE__) && !defined (GTK_COMPILATION)
#error "Only <gsk/gsk.h> can be included directly."
#endif

#include <gsk/gsktypes.h>
#include <gsk/gskenums.h>
#include <gsk/gskgradientprivate.h>
#include <gsk/gskconvolutionprivate.h>

G_BEGIN_DECLS

typedef struct _GskConvolutionNode                GskConvolutionNode;

#define GSK_TYPE_CONVOLUTION_NODE (gsk_convolution_node_get_type())

GType                   gsk_convolution_node_get_type            (void) G_GNUC_CONST;
GskRenderNode *         gsk_convolution_node_new                 (const graphene_rect_t  *bounds,
                                                                  GskRectSnap             snap,
                                                                  GskRenderNode          *child,
                                                                  GskRepeat               repeat,
                                                                  GdkColorState          *color_state,
                                                                  const GskConvolution   *convolution,
                                                                  const graphene_size_t  *kernel_unit_length,
                                                                  float                   divisor,
                                                                  float                   bias,
                                                                  gboolean                preserve_alpha);
GskRectSnap             gsk_convolution_node_get_snap            (const GskRenderNode    *node) G_GNUC_PURE;
GskRenderNode *         gsk_convolution_node_get_child           (const GskRenderNode    *node) G_GNUC_PURE;
GskRepeat               gsk_convolution_node_get_repeat          (const GskRenderNode    *node) G_GNUC_PURE;
GdkColorState *         gsk_convolution_node_get_color_state     (const GskRenderNode    *node) G_GNUC_PURE;
const GskConvolution *  gsk_convolution_node_get_convolution     (const GskRenderNode    *node) G_GNUC_PURE;
const graphene_size_t  *gsk_convolution_node_get_kernel_unit_length
                                                                 (const GskRenderNode    *node) G_GNUC_PURE;
float                   gsk_convolution_node_get_divisor         (const GskRenderNode    *node) G_GNUC_PURE;
float                   gsk_convolution_node_get_bias            (const GskRenderNode    *node) G_GNUC_PURE;
gboolean                gsk_convolution_node_get_preserve_alpha  (const GskRenderNode    *node) G_GNUC_PURE;

G_END_DECLS
