/*
 * Copyright (c) 2026 Alan Knowles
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

#include "config.h"

#include <gio/gio.h>
#include <gio/gtlsbackend.h>
#include <gmodule.h>

#include "gdkandroidgio-private.h"

static void
preload_openssl_from_lib_dir (const char *lib_dir)
{
  GDir *dir;
  const gchar *name;
  g_autoptr (GPtrArray) ssl_libs = NULL;

  if (lib_dir == NULL || lib_dir[0] == '\0')
    return;

  dir = g_dir_open (lib_dir, 0, NULL);
  if (dir == NULL)
    return;

  /* G_MODULE_BIND_LAZY without G_MODULE_BIND_LOCAL => RTLD_GLOBAL on Android,
   * so libgioopenssl.so can resolve OpenSSL when GIO loads it as a module. */
  ssl_libs = g_ptr_array_new_with_free_func (g_free);

  while ((name = g_dir_read_name (dir)) != NULL)
    {
      g_autofree char *path = g_build_filename (lib_dir, name, NULL);
      GError *error = NULL;

      if (!g_file_test (path, G_FILE_TEST_IS_REGULAR))
        continue;

      if (g_str_has_prefix (name, "libcrypto.so"))
        {
          if (g_module_open_full (path, G_MODULE_BIND_LAZY, &error) == NULL)
            g_clear_error (&error);
        }
      else if (g_str_has_prefix (name, "libssl.so"))
        {
          g_ptr_array_add (ssl_libs, g_strdup (path));
        }
    }

  g_dir_close (dir);

  for (guint i = 0; i < ssl_libs->len; i++)
    {
      GError *error = NULL;

      if (g_module_open_full (ssl_libs->pdata[i], G_MODULE_BIND_LAZY, &error) == NULL)
        g_clear_error (&error);
    }
}

/**
 * gdk_android_gio_prepare:
 * @application_library_path: absolute path to the application shared library
 * @data_dir: XDG data directory (typically files/share under app storage)
 *
 * Prepare bundled GIO modules before the application library is loaded.
 * Android has no system GIO module or OpenSSL install; both are shipped
 * inside the APK. OpenSSL runtimes in the app native lib directory are
 * preloaded globally so libgioopenssl can resolve symbols when GIO loads
 * it as a module. %GIO_MODULE_DIR must point at the extracted
 * share/gio/modules tree.
 */
void
gdk_android_gio_prepare (const char *application_library_path,
                         const char *data_dir)
{
  g_autofree char *lib_dir = NULL;
  g_autofree char *gio_module_dir = NULL;

  if (application_library_path != NULL && application_library_path[0] != '\0')
    {
      lib_dir = g_path_get_dirname (application_library_path);
      preload_openssl_from_lib_dir (lib_dir);
    }

  if (data_dir != NULL && data_dir[0] != '\0')
    {
      gio_module_dir = g_build_filename (data_dir, "gio", "modules", NULL);
      if (g_file_test (gio_module_dir, G_FILE_TEST_IS_DIR))
        g_setenv ("GIO_MODULE_DIR", gio_module_dir, TRUE);
    }
}

/**
 * gdk_android_gio_activate:
 * @data_dir: XDG data directory (typically files/share under app storage)
 *
 * Scan bundled GIO modules and resolve the default TLS backend.
 * Call after the application library is loaded and after XDG data dirs
 * are configured via g_set_user_dirs().
 */
void
gdk_android_gio_activate (const char *data_dir)
{
  g_autofree char *gio_module_dir = NULL;

  if (data_dir == NULL || data_dir[0] == '\0')
    return;

  gio_module_dir = g_build_filename (data_dir, "gio", "modules", NULL);
  if (g_file_test (gio_module_dir, G_FILE_TEST_IS_DIR))
    g_io_modules_scan_all_in_directory (gio_module_dir);

  g_tls_backend_get_default ();
}
