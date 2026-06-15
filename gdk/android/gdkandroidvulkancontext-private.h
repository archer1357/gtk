/*
 * Copyright (c) 2026 Anton Politov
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
 * License along with this library. If not, see <http://www.gnu.org/licenses/>.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#pragma once

#include "gdkconfig.h"

#ifdef GDK_RENDERING_VULKAN

#define VK_USE_PLATFORM_ANDROID_KHR

#include "gdkvulkancontextprivate.h"

G_BEGIN_DECLS

#define GDK_TYPE_ANDROID_VULKAN_CONTEXT     (gdk_android_vulkan_context_get_type ())
#define GDK_ANDROID_VULKAN_CONTEXT(obj)     (G_TYPE_CHECK_INSTANCE_CAST ((obj), GDK_TYPE_ANDROID_VULKAN_CONTEXT, GdkAndroidVulkanContext))
#define GDK_IS_ANDROID_VULKAN_CONTEXT(obj)  (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GDK_TYPE_ANDROID_VULKAN_CONTEXT))

typedef struct _GdkAndroidVulkanContext GdkAndroidVulkanContext;
typedef struct _GdkAndroidVulkanContextClass GdkAndroidVulkanContextClass;

struct _GdkAndroidVulkanContext
{
  GdkVulkanContext parent_instance;
};

struct _GdkAndroidVulkanContextClass
{
  GdkVulkanContextClass parent_class;
};

GType gdk_android_vulkan_context_get_type (void) G_GNUC_CONST;

G_END_DECLS

#endif /* GDK_RENDERING_VULKAN */
