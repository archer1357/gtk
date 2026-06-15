/*
 * Copyright (c) 2024 Florian "sp1rit" <sp1rit@disroot.org>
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

#include <android/input.h>

#include "gdkandroidsurface-private.h"

G_BEGIN_DECLS

typedef struct
{
  const AInputEvent *native;  /* non-NULL only on API >= 31 (from *_fromJava) */
  JNIEnv            *env;
  jobject            jevent;  /* the Java MotionEvent / KeyEvent */
} GdkAndroidInputEvent;

gint32 gdk_android_input_get_source (const GdkAndroidInputEvent *e);
gint32 gdk_android_input_get_device_id (const GdkAndroidInputEvent *e);

gint32 gdk_android_motion_get_action (const GdkAndroidInputEvent *e);
gint32 gdk_android_motion_get_meta_state (const GdkAndroidInputEvent *e);
size_t gdk_android_motion_get_pointer_count (const GdkAndroidInputEvent *e);
gint32 gdk_android_motion_get_pointer_id (const GdkAndroidInputEvent *e, size_t pointer_index);
gfloat gdk_android_motion_get_x (const GdkAndroidInputEvent *e, size_t pointer_index);
gfloat gdk_android_motion_get_y (const GdkAndroidInputEvent *e, size_t pointer_index);
gint32 gdk_android_motion_get_tool_type (const GdkAndroidInputEvent *e, size_t pointer_index);
gint32 gdk_android_motion_get_button_state (const GdkAndroidInputEvent *e);
gfloat gdk_android_motion_get_axis_value (const GdkAndroidInputEvent *e, gint32 axis, size_t pointer_index);
gint64 gdk_android_motion_get_event_time_ns (const GdkAndroidInputEvent *e);
gint64 gdk_android_motion_get_down_time_ns (const GdkAndroidInputEvent *e);

gint32 gdk_android_key_get_action (const GdkAndroidInputEvent *e);
gint32 gdk_android_key_get_meta_state (const GdkAndroidInputEvent *e);
gint32 gdk_android_key_get_key_code (const GdkAndroidInputEvent *e);
gint64 gdk_android_key_get_event_time_ns (const GdkAndroidInputEvent *e);

void gdk_android_events_handle_motion_event (GdkAndroidSurface *surface, jobject motion_event, jint event_identifier);
void gdk_android_events_handle_key_event (GdkAndroidSurface *surface, jobject key_event);

G_END_DECLS
