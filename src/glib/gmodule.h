/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GModule compatibility header. Dynamic loader symbols live in libglib-2.0. */
#ifndef __GMODULE_H__
#define __GMODULE_H__
#include <glib.h>
G_BEGIN_DECLS
typedef enum {
	G_MODULE_BIND_LAZY = 1 << 0,
	G_MODULE_BIND_LOCAL = 1 << 1,
	G_MODULE_BIND_MASK = 0x03
} GModuleFlags;
typedef struct _GModule GModule;
typedef const gchar *(*GModuleCheckInit)(GModule *module);
typedef void (*GModuleUnload)(GModule *module);
#define G_MODULE_EXPORT __attribute__((visibility("default")))
#define G_MODULE_IMPORT extern
typedef enum {
	G_MODULE_ERROR_FAILED,
	G_MODULE_ERROR_CHECK_FAILED
} GModuleError;
#define G_MODULE_ERROR (g_module_error_quark())
_GLIB_EXTERN GQuark g_module_error_quark(void);
_GLIB_EXTERN gboolean g_module_supported(void) G_GNUC_CONST;
_GLIB_EXTERN GModule *g_module_open(const gchar *file_name, GModuleFlags flags);
_GLIB_EXTERN GModule *g_module_open_full(const gchar *file_name, GModuleFlags flags,
					 GError **error);
_GLIB_EXTERN gboolean g_module_close(GModule *module);
_GLIB_EXTERN void g_module_make_resident(GModule *module);
_GLIB_EXTERN const gchar *g_module_error(void);
_GLIB_EXTERN gboolean g_module_symbol(GModule *module, const gchar *symbol_name,
				      gpointer *symbol);
_GLIB_EXTERN const gchar *g_module_name(GModule *module);
_GLIB_EXTERN gchar *g_module_build_path(const gchar *directory, const gchar *module_name);
G_END_DECLS
#endif
