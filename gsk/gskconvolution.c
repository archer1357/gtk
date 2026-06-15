#include "gskconvolutionprivate.h"

GskConvolution *
gsk_convolution_new (const size_t  order[2],
                     const float  *kernel,
                     const size_t  anchor[2])
{
  GskConvolution *convolution = g_new0 (GskConvolution, 1);

  convolution->order[0] = order[0];
  convolution->order[1] = order[1];
  convolution->kernel = g_memdup2 (kernel, sizeof (float) * order[0] * order[1]);
  convolution->anchor[0] = anchor[0];
  convolution->anchor[1] = anchor[1];

  return convolution;
}

GskConvolution *
gsk_convolution_copy (const GskConvolution *convolution)
{
  return gsk_convolution_new (convolution->order,
                              convolution->kernel,
                              convolution->anchor);
}

void
gsk_convolution_free (GskConvolution *convolution)
{
  g_free (convolution->kernel);
  g_free (convolution);
}

gboolean
gsk_convolution_equal (const GskConvolution *convolution1,
                       const GskConvolution *convolution2)
{
  return convolution1->order[0] == convolution2->order[0] &&
         convolution1->order[1] == convolution2->order[1] &&
         convolution1->anchor[0] == convolution2->anchor[0] &&
         convolution1->anchor[1] == convolution2->anchor[1] &&
         memcmp (convolution1->kernel, convolution2->kernel,
                 sizeof (float) * convolution1->order[0] * convolution1->order[1]);
}

const size_t *
gsk_convolution_get_order (const GskConvolution *convolution)
{
  return convolution->order;
}

const float *
gsk_convolution_get_kernel (const GskConvolution *convolution)
{
  return convolution->kernel;
}

const size_t *
gsk_convolution_get_anchor (const GskConvolution *convolution)
{
  return convolution->anchor;
}
