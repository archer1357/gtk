#pragma once

#include "gskgpuopprivate.h"

#include <gsk/gskroundedrect.h>
#include <graphene.h>

G_BEGIN_DECLS

/* The first GSK_GPU_GLOBALS_PUSH_SIZE bytes (mvp, scale, clip) are pushed as
 * push constants - they must fit maxPushConstantsSize, which is only 128 on
 * Adreno/Mali. clip_mask_rect lives past that and is read from the globals UBO
 * (the GL path already uses that buffer; Vulkan binds it as a dynamic UBO). */
struct _GskGpuGlobalsInstance
{
  float mvp[16];
  float scale[2];
  float padding0[2];   /* align clip[] (mat3x4) to 16 bytes */
  float clip[12];
  float clip_mask_rect[4];
  float padding1[4];   /* keep sizeof %32 == 0 */
};

#define GSK_GPU_GLOBALS_PUSH_SIZE  G_STRUCT_OFFSET (GskGpuGlobalsInstance, clip_mask_rect)

/* GPUs often want 32bit alignment */
G_STATIC_ASSERT (sizeof (GskGpuGlobalsInstance) % 32 == 0);

void                    gsk_gpu_globals_op                              (GskGpuFrame                    *frame,
                                                                         const graphene_size_t          *scale,
                                                                         const graphene_matrix_t        *mvp,
                                                                         const graphene_rect_t          *clip_mask_rect,
                                                                         const GskRoundedRect           *clip);


G_END_DECLS

