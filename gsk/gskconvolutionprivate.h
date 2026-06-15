#pragma once

#include "gskrendernode.h"
#include <cairo.h>

G_BEGIN_DECLS

typedef struct _GskConvolution GskConvolution;

struct _GskConvolution
{
  size_t order[2];
  float *kernel;
  size_t anchor[2];
};

GskConvolution * gsk_convolution_new                  (const size_t          order[2],
                                                       const float          *kernel,
                                                       const size_t          anchor[2]);

GskConvolution * gsk_convolution_copy                 (const GskConvolution *convolution);
void             gsk_convolution_free                 (GskConvolution       *convolution);

gboolean         gsk_convolution_equal                (const GskConvolution *convolution1,
                                                       const GskConvolution *convolution2);

const size_t *   gsk_convolution_get_order            (const GskConvolution *convolution) G_GNUC_PURE;
const float *    gsk_convolution_get_kernel           (const GskConvolution *convolution) G_GNUC_PURE;
const size_t *   gsk_convolution_get_anchor           (const GskConvolution *convolution) G_GNUC_PURE;

G_END_DECLS
