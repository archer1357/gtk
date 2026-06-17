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

#include "config.h"

#include "gskconvolutionnodeprivate.h"

#include "gskrendernodeprivate.h"
#include "gskrectprivate.h"
#include "gskrenderreplay.h"

#include "gdk/gdkcairoprivate.h"

/*< private >
 * GskConvolutionNode:
 *
 * A render node that applies a matrix convolution to its child.
 */
struct _GskConvolutionNode
{
  GskRenderNode render_node;

  GskRectSnap snap;
  GskRepeat repeat;
  GskRenderNode *child;
  GdkColorState *color_state;
  GskConvolution *convolution;
  graphene_size_t kernel_unit_length;
  float divisor;
  float bias;
  gboolean preserve_alpha;
};

static void
gsk_convolution_node_finalize (GskRenderNode *node)
{
  GskConvolutionNode *self = (GskConvolutionNode *) node;
  GskRenderNodeClass *parent_class = g_type_class_peek (g_type_parent (GSK_TYPE_CONVOLUTION_NODE));

  gsk_render_node_unref (self->child);
  gdk_color_state_unref (self->color_state);
  gsk_convolution_free (self->convolution);

  parent_class->finalize (node);
}

static void
gsk_convolution_node_draw (GskRenderNode *node,
                           cairo_t       *cr,
                           GskCairoData  *data)
{
  GskConvolutionNode *self = (GskConvolutionNode *) node;
  graphene_rect_t bounds;
  cairo_surface_t *child_surface, *result_surface;
  uint8_t *child_pixels, *result_pixels;
  int child_stride, result_stride;
  int width, height;
  gboolean cs_equal;
  const graphene_size_t *scale;
  float scale_x, scale_y;
  const size_t *order;
  const float *kernel;
  const size_t *anchor;

  if (!gsk_cairo_rect_snap (cr, &node->bounds, self->snap, &bounds))
    return;

  scale = &self->kernel_unit_length;
  if (scale->width > 0 && scale->height > 0)
    {
      scale_x = 1 / scale->width;
      scale_y = 1 / scale->height;
      bounds.origin.x *= scale_x;
      bounds.origin.y *= scale_y;
      bounds.size.width *= scale_x;
      bounds.size.height *= scale_y;
    }

  width = (int) ceil (bounds.size.width);
  height = (int) ceil (bounds.size.height);

  if (width <= 0 || height <= 0)
    return;

  order = gsk_convolution_get_order (self->convolution);
  kernel = gsk_convolution_get_kernel (self->convolution);
  anchor = gsk_convolution_get_anchor (self->convolution);

  cs_equal = gdk_color_state_equal (data->ccs, self->color_state);

  child_surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);
  {
    cairo_t *child_cr = cairo_create (child_surface);

    cairo_translate (child_cr, -bounds.origin.x, -bounds.origin.y);
    if (scale->width > 0 && scale->height > 0)
      cairo_scale (child_cr, scale_x, scale_y);
    gsk_render_node_draw_with_color_state (self->child, child_cr, self->color_state);
    cairo_destroy (child_cr);
  }
  cairo_surface_flush (child_surface);
  child_pixels = cairo_image_surface_get_data (child_surface);
  child_stride = cairo_image_surface_get_stride (child_surface);

  result_surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);
  result_pixels = cairo_image_surface_get_data (result_surface);
  result_stride = cairo_image_surface_get_stride (result_surface);

  for (int y = 0; y < height; y++)
    {
      uint32_t *result_row = (uint32_t *) (result_pixels + y * result_stride);

      for (int x = 0; x < width; x++)
        {
          float sum_r = 0, sum_g = 0, sum_b = 0, sum_a = 0;
          float orig_a = 0;

          for (unsigned int ky = 0; ky < order[1]; ky++)
            {
              for (unsigned int kx = 0; kx < order[0]; kx++)
                {
                  /* kernel matrix is rotated 180 deg */
                  unsigned int kernel_idx = (order[1] - 1 - ky) * order[0] + (order[0] - 1 - kx);
                  float weight = kernel[kernel_idx];
                  int sx = x + (int) kx - (int) anchor[0];
                  int sy = y + (int) ky - (int) anchor[1];
                  uint32_t pixel;
                  float r, g, b, a;

                  switch (self->repeat)
                    {
                    case GSK_REPEAT_PAD:
                      sx = CLAMP (sx, 0, width - 1);
                      sy = CLAMP (sy, 0, height - 1);
                      pixel = ((uint32_t *) (child_pixels + sy * child_stride))[sx];
                      break;
                    case GSK_REPEAT_REPEAT:
                      sx = ((sx % width) + width) % width;
                      sy = ((sy % height) + height) % height;
                      pixel = ((uint32_t *) (child_pixels + sy * child_stride))[sx];
                      break;
                    case GSK_REPEAT_NONE:
                      if (sx >= 0 && sx < width && sy >= 0 && sy < height)
                        pixel = ((uint32_t *) (child_pixels + sy * child_stride))[sx];
                      else
                        pixel = 0;
                      break;
                    case GSK_REPEAT_REFLECT:
                    default:
                      g_assert_not_reached ();
                    }

                  a = ((pixel >> 24) & 0xff) / 255.0f;

                  /* for preserve_alpha==TRUE, we must unpremultiply */
                  if (!self->preserve_alpha)
                    {
                      r = ((pixel >> 16) & 0xff) / 255.0f;
                      g = ((pixel >> 8) & 0xff) / 255.0f;
                      b = (pixel & 0xff) / 255.0f;
                    }
                  else if (a > 0)
                    {
                      r = ((pixel >> 16) & 0xff) / 255.0f / a;
                      g = ((pixel >> 8) & 0xff) / 255.0f / a;
                      b = (pixel & 0xff) / 255.0f / a;
                    }
                  else
                    {
                      r = g = b = 0;
                    }

                  if (kx == anchor[0] && ky == anchor[1])
                    orig_a = a;

                  sum_r += weight * r;
                  sum_g += weight * g;
                  sum_b += weight * b;
                  sum_a += weight * a;
                }
            }

          float out_a;

          if (self->preserve_alpha)
            out_a = orig_a;
          else
            out_a = sum_a / self->divisor + self->bias;

          float out_r = sum_r / self->divisor + self->bias * out_a;
          float out_g = sum_g / self->divisor + self->bias * out_a;
          float out_b = sum_b / self->divisor + self->bias * out_a;

          if (!self->preserve_alpha)
            {
              /* unpremultiply so we can do colorspace conversion */
              if (out_a == 0)
                {
                  out_r = out_g = out_b = 0;
                }
              else
                {
                  out_r /= out_a;
                  out_g /= out_a;
                  out_b /= out_a;
                }
            }

          out_r = CLAMP (out_r, 0, 1);
          out_g = CLAMP (out_g, 0, 1);
          out_b = CLAMP (out_b, 0, 1);
          out_a = CLAMP (out_a, 0, 1);

          if (!cs_equal)
            {
              GdkColor c, l;

              gdk_color_init (&c, self->color_state, (float[]) { out_r, out_g, out_b, out_a });
              gdk_color_convert (&l, data->ccs, &c);
              out_r = l.r;
              out_g = l.g;
              out_b = l.b;
              out_a = l.a;
            }

          out_r *= out_a;
          out_g *= out_a;
          out_b *= out_a;

          result_row[x] = (CLAMP ((int) roundf (out_a * 255), 0, 255) << 24) |
                          (CLAMP ((int) roundf (out_r * 255), 0, 255) << 16) |
                          (CLAMP ((int) roundf (out_g * 255), 0, 255) << 8) |
                          (CLAMP ((int) roundf (out_b * 255), 0, 255) << 0);
        }
    }

  cairo_surface_mark_dirty (result_surface);

  if (scale->width > 0 && scale->height > 0)
    cairo_scale (cr, 1 / scale_x, 1 / scale_y);

  cairo_set_source_surface (cr, result_surface, bounds.origin.x, bounds.origin.y);
  cairo_paint (cr);

  cairo_surface_destroy (result_surface);
  cairo_surface_destroy (child_surface);
}

static void
gsk_convolution_node_diff (GskRenderNode *node1,
                           GskRenderNode *node2,
                           GskDiffData   *data)
{
  GskConvolutionNode *self1 = (GskConvolutionNode *) node1;
  GskConvolutionNode *self2 = (GskConvolutionNode *) node2;

  if (self1->snap == self2->snap &&
      self1->repeat == self2->repeat &&
      self1->divisor == self2->divisor &&
      self1->bias == self2->bias &&
      self1->preserve_alpha == self2->preserve_alpha &&
      graphene_size_equal (&self1->kernel_unit_length, &self2->kernel_unit_length) &&
      gsk_convolution_equal (self1->convolution, self2->convolution))
    {
      gsk_render_node_diff (self1->child, self2->child, data);
    }
  else
    {
      gsk_render_node_diff_impossible (node1, node2, data);
    }
}

static GskRenderNode **
gsk_convolution_node_get_children (GskRenderNode *node,
                                   gsize         *n_children)
{
  GskConvolutionNode *self = (GskConvolutionNode *) node;

  *n_children = 1;

  return &self->child;
}

static GskRenderNode *
gsk_convolution_node_replay (GskRenderNode   *node,
                             GskRenderReplay *replay)
{
  GskConvolutionNode *self = (GskConvolutionNode *) node;
  GskRenderNode *result, *child;

  child = gsk_render_replay_filter_node (replay, self->child);

  if (child == NULL)
    return NULL;

  if (child == self->child)
    result = gsk_render_node_ref (node);
  else
    result = gsk_convolution_node_new (&node->bounds,
                                       self->snap,
                                       child,
                                       self->repeat,
                                       self->color_state,
                                       self->convolution,
                                       &self->kernel_unit_length,
                                       self->divisor,
                                       self->bias,
                                       self->preserve_alpha);

  gsk_render_node_unref (child);

  return result;
}

static void
gsk_convolution_node_class_init (gpointer g_class,
                                 gpointer class_data)
{
  GskRenderNodeClass *node_class = g_class;

  node_class->node_type = GSK_CONVOLUTION_NODE;

  node_class->finalize = gsk_convolution_node_finalize;
  node_class->draw = gsk_convolution_node_draw;
  node_class->diff = gsk_convolution_node_diff;
  node_class->get_children = gsk_convolution_node_get_children;
  node_class->replay = gsk_convolution_node_replay;
}

GSK_DEFINE_RENDER_NODE_TYPE (GskConvolutionNode, gsk_convolution_node)

/*< private >
 * gsk_convolution_node_new:
 * @bounds: the bounds of the node
 * @snap: how to snap the rectangle to the pixel grid
 * @child: the child node to convolve
 * @repeat: how to handle edge pixels
 * @color_state: the color state to operate in
 * @convolution: the convolution to apply
 * @kernel_unit_length: the distance between kernel columns and rows
 * @divisor: the divisor by which to divide the result of the convolution
 * @bias: the bias to add after the convolution
 * @preserve_alpha: whether to preserve the alpha channel
 *
 * Creates a new `GskRenderNode` that applies a matrix convolution filter.
 *
 * Returns: (transfer full): a new render node
 */
GskRenderNode *
gsk_convolution_node_new (const graphene_rect_t  *bounds,
                          GskRectSnap             snap,
                          GskRenderNode          *child,
                          GskRepeat               repeat,
                          GdkColorState          *color_state,
                          const GskConvolution   *convolution,
                          const graphene_size_t  *kernel_unit_length,
                          float                   divisor,
                          float                   bias,
                          gboolean                preserve_alpha)
{
  GskConvolutionNode *self;
  GskRenderNode *node;

  g_return_val_if_fail (GSK_IS_RENDER_NODE (child), NULL);
  g_return_val_if_fail (divisor != 0, NULL);

  self = gsk_render_node_alloc (GSK_TYPE_CONVOLUTION_NODE);
  node = (GskRenderNode *) self;

  self->snap = snap;
  self->child = gsk_render_node_ref (child);
  self->repeat = repeat;
  self->color_state = gdk_color_state_ref (color_state);
  self->convolution = gsk_convolution_copy (convolution);
  self->kernel_unit_length = *kernel_unit_length;
  self->divisor = divisor;
  self->bias = bias;
  self->preserve_alpha = preserve_alpha;

  gsk_rect_init_from_rect (&node->bounds, bounds);

  node->preferred_depth = gsk_render_node_get_preferred_depth (child);
  node->is_hdr = gsk_render_node_is_hdr (child);
  node->fully_opaque = FALSE; /* FIXME, we could do better here */
  node->contains_subsurface_node = gsk_render_node_contains_subsurface_node (child);
  node->contains_paste_node = gsk_render_node_contains_paste_node (child);
  node->needs_blending = TRUE; /* ? */

  return node;
}

/*< private >
 * gsk_convolution_node_get_color_state:
 * @node: (type GskConvolutionNode): a convolution `GskRenderNode`
 *
 * Retrieves the color state of this node.
 *
 * Returns: (transfer none): the color state
 */
GdkColorState *
gsk_convolution_node_get_color_state (const GskRenderNode *node)
{
  const GskConvolutionNode *self = (const GskConvolutionNode *) node;
  return self->color_state;
}

/*< private >
 * gsk_convolution_node_get_snap:
 * @node: (type GskConvolutionNode): a convolution `GskRenderNode`
 *
 * Retrieves the snap value for this node.
 *
 * Returns: the snap value
 */
GskRectSnap
gsk_convolution_node_get_snap (const GskRenderNode *node)
{
  const GskConvolutionNode *self = (const GskConvolutionNode *) node;
  return self->snap;
}

/**
 * gsk_convolution_node_get_child:
 * @node: (type GskConvolutionNode): a convolution `GskRenderNode`
 *
 * Retrieves the child `GskRenderNode` of this node.
 *
 * Returns: (transfer none): the blurred child node
 */
GskRenderNode *
gsk_convolution_node_get_child (const GskRenderNode *node)
{
  const GskConvolutionNode *self = (const GskConvolutionNode *) node;
  return self->child;
}

/**
 * gsk_convolution_node_get_repeat:
 * @node: (type GskConvolutionNode): a convolution `GskRenderNode`
 *
 * Retrieves the edge mode of this node.
 *
 * Returns: the edge mode
 */
GskRepeat
gsk_convolution_node_get_repeat (const GskRenderNode *node)
{
  const GskConvolutionNode *self = (const GskConvolutionNode *) node;
  return self->repeat;
}

/**
 * gsk_convolution_node_get_convolution:
 * @node: (type GskConvolutionNode): a convolution `GskRenderNode`
 *
 * Retrieves the convolution of this node.
 *
 * Returns: the convolution
 */
const GskConvolution *
gsk_convolution_node_get_convolution (const GskRenderNode *node)
{
  const GskConvolutionNode *self = (const GskConvolutionNode *) node;
  return self->convolution;
}

/**
 * gsk_convolution_node_get_kernel_unit_length:
 * @node: (type GskConvolutionNode): a convolution `GskRenderNode`
 *
 * Retrieves the kernel unit length of this node.
 *
 * Returns: (transfer none): the kernel unit length
 */
const graphene_size_t *
gsk_convolution_node_get_kernel_unit_length (const GskRenderNode *node)
{
  const GskConvolutionNode *self = (const GskConvolutionNode *) node;
  return &self->kernel_unit_length;
}

/**
 * gsk_convolution_node_get_divisor:
 * @node: (type GskConvolutionNode): a convolution `GskRenderNode`
 *
 * Retrieves the divisor value of this node.
 *
 * Returns: the divisor
 */
float
gsk_convolution_node_get_divisor (const GskRenderNode *node)
{
  const GskConvolutionNode *self = (const GskConvolutionNode *) node;
  return self->divisor;
}

/**
 * gsk_convolution_node_get_bias:
 * @node: (type GskConvolutionNode): a convolution `GskRenderNode`
 *
 * Retrieves the bias value of this node.
 *
 * Returns: the bias
 */
float
gsk_convolution_node_get_bias (const GskRenderNode *node)
{
  const GskConvolutionNode *self = (const GskConvolutionNode *) node;
  return self->bias;
}

/**
 * gsk_convolution_node_get_preserve_alpha:
 * @node: (type GskConvolutionNode): a convolution `GskRenderNode`
 *
 * Retrieves whether this node preserves alpha.
 *
 * Returns: true if alpha is preserved
 */
gboolean
gsk_convolution_node_get_preserve_alpha (const GskRenderNode *node)
{
  const GskConvolutionNode *self = (const GskConvolutionNode *) node;
  return self->preserve_alpha;
}
