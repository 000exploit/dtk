/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Compatibility shims force-included when DTK graphics/fonts/media/vte and
 * their tests are compiled against host system GLib/GObject/GIO
 * (core-backend=system).  Everything is guarded by __has_include so sources
 * without GLib include paths (e.g. the standalone Wayland transport) are
 * unaffected.
 */
#ifndef DTK_SYSTEM_CORE_COMPAT_H
#define DTK_SYSTEM_CORE_COMPAT_H

#if defined(__has_include)
#  if __has_include(<glib-object.h>)
#    include <glib-object.h>
/* DTK uses sparse, property-id-indexed pspec arrays with
 * g_object_class_install_properties(); upstream GLib rejects NULL holes.
 * Install each non-NULL entry individually with its original property id. */
#    undef g_object_class_install_properties
#    define g_object_class_install_properties(oclass, n_pspecs, pspecs) \
       do { \
         for (guint _dtk_prop_i = 1; _dtk_prop_i < (guint)(n_pspecs); _dtk_prop_i++) \
           if ((pspecs) && (pspecs)[_dtk_prop_i]) \
             g_object_class_install_property((oclass), _dtk_prop_i, (pspecs)[_dtk_prop_i]); \
       } while (0)

/* DTK tolerated pointer properties with flags == 0; upstream requires at
 * least READABLE or WRITABLE.  Default such properties to READWRITE. */
static inline GParamSpec *
dtk_system_core_param_spec_pointer (const gchar *name, const gchar *nick,
                                    const gchar *blurb, GParamFlags flags)
{
  if ((flags & (G_PARAM_READABLE | G_PARAM_WRITABLE)) == 0)
    flags |= G_PARAM_READWRITE;
  return g_param_spec_pointer (name, nick, blurb, flags);
}
#    undef g_param_spec_pointer
#    define g_param_spec_pointer(name, nick, blurb, flags) \
       dtk_system_core_param_spec_pointer ((name), (nick), (blurb), (flags))
/* DTK callers sometimes leave a stale GError when calling g_file_open_tmp
 * (upstream requires *error == NULL); ignore the caller error slot. */
static inline gint
dtk_system_core_file_open_tmp (const gchar *tmpl, gchar **name, GError **error)
{
  (void) error;
  GError *local_error = NULL;
  gint fd = g_file_open_tmp (tmpl, name, &local_error);
  if (local_error)
    g_error_free (local_error);
  return fd;
}
#    undef g_file_open_tmp
#    define g_file_open_tmp(tmpl, name, error) \
       dtk_system_core_file_open_tmp ((tmpl), (name), (error))
#    if defined(DTK_SYSTEM_GIO) && __has_include(<gio/gio.h>)
#      include <gio/gio.h>
/* DTK tests steal bytes from an unclosed memory output stream; upstream
 * system GIO requires closing it first. */
static inline GBytes *
dtk_system_core_steal_memory_output (GMemoryOutputStream *stream)
{
  if (!g_output_stream_is_closed (G_OUTPUT_STREAM (stream)))
    (void) g_output_stream_close (G_OUTPUT_STREAM (stream), NULL, NULL);
  return g_memory_output_stream_steal_as_bytes (stream);
}
#      undef g_memory_output_stream_steal_as_bytes
#      define g_memory_output_stream_steal_as_bytes(stream) \
         dtk_system_core_steal_memory_output (stream)
#    endif
#  endif
#endif

#endif
