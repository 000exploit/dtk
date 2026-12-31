/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Global VTE compatibility helpers (version, shell, feature discovery). */
#include "vte-private.h"

#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "vte/vteversion.h"

guint vte_get_major_version(void)
{
	return VTE_MAJOR_VERSION;
}

guint vte_get_minor_version(void)
{
	return VTE_MINOR_VERSION;
}

guint vte_get_micro_version(void)
{
	return VTE_MICRO_VERSION;
}

char *vte_get_user_shell(void)
{
	const char *shell = NULL;
	struct passwd *pw = getpwuid(getuid());
	if (pw && pw->pw_shell && *pw->pw_shell)
		shell = pw->pw_shell;
	if (!shell || !*shell)
		shell = g_getenv("SHELL");
	if (!shell || !*shell)
		shell = "/bin/sh";
	return g_strdup(shell);
}

const char *vte_get_features(void)
{
	return "";
}

VteFeatureFlags vte_get_feature_flags(void)
{
	return 0;
}

GQuark vte_pty_error_quark(void)
{
	return g_quark_from_static_string("vte-pty-error-quark");
}

/* ------------------------------------------------------------------ */
/* Termprop registry (built-ins + vte.ext.* extensions)               */
/* ------------------------------------------------------------------ */

typedef struct {
	char *name;
	VtePropertyType type;
	VtePropertyFlags flags;
	int id;
} VteTermpropInfo;

static GHashTable *g_termprops_by_name; /* name -> VteTermpropInfo* */
static VteTermpropInfo **g_termprops_by_id;
static int g_n_termprops;
static guint64 g_test_flags;

static void termprop_register(int id, const char *name, VtePropertyType type,
			      VtePropertyFlags flags)
{
	VteTermpropInfo *info = g_new0(VteTermpropInfo, 1);
	info->name = g_strdup(name);
	info->type = type;
	info->flags = flags;
	info->id = id;
	g_hash_table_insert(g_termprops_by_name, info->name, info);
	g_termprops_by_id[id] = info;
	if (id >= g_n_termprops)
		g_n_termprops = id + 1;
}

static void ensure_termprop_registry(void)
{
	if (g_termprops_by_name)
		return;
	g_termprops_by_name = g_hash_table_new(g_str_hash, g_str_equal);
	g_termprops_by_id = g_new0(VteTermpropInfo *, 64);
	termprop_register(VTE_PROPERTY_ID_CURRENT_DIRECTORY_URI,
			  VTE_TERMPROP_CURRENT_DIRECTORY_URI, VTE_PROPERTY_URI,
			  VTE_PROPERTY_FLAG_NONE);
	termprop_register(VTE_PROPERTY_ID_CURRENT_FILE_URI, VTE_TERMPROP_CURRENT_FILE_URI,
			  VTE_PROPERTY_URI, VTE_PROPERTY_FLAG_NONE);
	termprop_register(VTE_PROPERTY_ID_XTERM_TITLE, VTE_TERMPROP_XTERM_TITLE,
			  VTE_PROPERTY_STRING, VTE_PROPERTY_FLAG_NONE);
	termprop_register(VTE_PROPERTY_ID_CONTAINER_NAME, VTE_TERMPROP_CONTAINER_NAME,
			  VTE_PROPERTY_STRING, VTE_PROPERTY_FLAG_NONE);
	termprop_register(VTE_PROPERTY_ID_CONTAINER_RUNTIME, VTE_TERMPROP_CONTAINER_RUNTIME,
			  VTE_PROPERTY_STRING, VTE_PROPERTY_FLAG_NONE);
	termprop_register(VTE_PROPERTY_ID_CONTAINER_UID, VTE_TERMPROP_CONTAINER_UID,
			  VTE_PROPERTY_UINT, VTE_PROPERTY_FLAG_NONE);
	termprop_register(VTE_PROPERTY_ID_SHELL_PRECMD, VTE_TERMPROP_SHELL_PRECMD,
			  VTE_PROPERTY_VALUELESS, VTE_PROPERTY_FLAG_NONE);
	termprop_register(VTE_PROPERTY_ID_SHELL_PREEXEC, VTE_TERMPROP_SHELL_PREEXEC,
			  VTE_PROPERTY_VALUELESS, VTE_PROPERTY_FLAG_NONE);
	termprop_register(VTE_PROPERTY_ID_SHELL_POSTEXEC, VTE_TERMPROP_SHELL_POSTEXEC,
			  VTE_PROPERTY_UINT, VTE_PROPERTY_FLAG_EPHEMERAL);
	termprop_register(VTE_PROPERTY_ID_PROGRESS_HINT, VTE_TERMPROP_PROGRESS_HINT,
			  VTE_PROPERTY_INT, VTE_PROPERTY_FLAG_NONE);
	termprop_register(VTE_PROPERTY_ID_PROGRESS_VALUE, VTE_TERMPROP_PROGRESS_VALUE,
			  VTE_PROPERTY_UINT, VTE_PROPERTY_FLAG_NONE);
	termprop_register(VTE_PROPERTY_ID_ICON_COLOR, VTE_TERMPROP_ICON_COLOR,
			  VTE_PROPERTY_RGB, VTE_PROPERTY_FLAG_NONE);
	termprop_register(VTE_PROPERTY_ID_ICON_IMAGE, VTE_TERMPROP_ICON_IMAGE,
			  VTE_PROPERTY_IMAGE, VTE_PROPERTY_FLAG_EPHEMERAL);
}

void vte_set_test_flags(guint64 flags)
{
	g_test_flags = flags;
}

guint64 vte_get_test_flags(void)
{
	return g_test_flags;
}

int vte_install_termprop(const char *name, VtePropertyType type, VtePropertyFlags flags)
{
	g_return_val_if_fail(name != NULL, -1);
	ensure_termprop_registry();
	if (g_str_has_prefix(name, VTE_TERMPROP_NAME_PREFIX) == FALSE)
		return -1;
	if (type <= VTE_PROPERTY_INVALID || type > VTE_PROPERTY_IMAGE)
		return -1;
	if (g_hash_table_contains(g_termprops_by_name, name))
		return -1;
	int id = g_n_termprops;
	if ((id % 64) == 0)
		g_termprops_by_id = g_renew(VteTermpropInfo *, g_termprops_by_id, id + 64);
	VteTermpropInfo *info = g_new0(VteTermpropInfo, 1);
	info->name = g_strdup(name);
	info->type = type;
	info->flags = flags;
	info->id = id;
	g_hash_table_insert(g_termprops_by_name, info->name, info);
	g_termprops_by_id[id] = info;
	g_n_termprops++;
	return id;
}

int vte_install_termprop_alias(const char *name, const char *target_name)
{
	g_return_val_if_fail(name != NULL && target_name != NULL, -1);
	ensure_termprop_registry();
	if (!g_str_has_prefix(name, VTE_TERMPROP_NAME_PREFIX))
		return -1;
	VteTermpropInfo *target = g_hash_table_lookup(g_termprops_by_name, target_name);
	if (!target || g_hash_table_contains(g_termprops_by_name, name))
		return -1;
	VteTermpropInfo *alias = g_new0(VteTermpropInfo, 1);
	alias->name = g_strdup(name);
	alias->type = target->type;
	alias->flags = target->flags;
	alias->id = target->id;
	g_hash_table_insert(g_termprops_by_name, alias->name, alias);
	return target->id;
}

const char **vte_get_termprops(gsize *length)
{
	ensure_termprop_registry();
	gsize n = 0;
	GHashTableIter iter;
	gpointer key;
	g_hash_table_iter_init(&iter, g_termprops_by_name);
	while (g_hash_table_iter_next(&iter, &key, NULL))
		n++;
	if (length)
		*length = n;
	if (n == 0)
		return NULL;
	const char **names = g_new0(const char *, n + 1);
	gsize i = 0;
	/* Include aliases as well; stable-ish order not guaranteed upstream. */
	g_hash_table_iter_init(&iter, g_termprops_by_name);
	while (g_hash_table_iter_next(&iter, &key, NULL) && i < n)
		names[i++] = key;
	return names;
}

gboolean vte_query_termprop(const char *name, const char **resolved_name, int *prop,
			    VtePropertyType *type, VtePropertyFlags *flags)
{
	g_return_val_if_fail(name != NULL, FALSE);
	ensure_termprop_registry();
	VteTermpropInfo *info = g_hash_table_lookup(g_termprops_by_name, name);
	if (!info)
		return FALSE;
	if (resolved_name)
		*resolved_name = info->name;
	if (prop)
		*prop = info->id;
	if (type)
		*type = info->type;
	if (flags)
		*flags = info->flags;
	return TRUE;
}

gboolean vte_query_termprop_by_id(int prop, const char **name, VtePropertyType *type,
				  VtePropertyFlags *flags)
{
	ensure_termprop_registry();
	if (prop < 0 || prop >= g_n_termprops || !g_termprops_by_id[prop])
		return FALSE;
	VteTermpropInfo *info = g_termprops_by_id[prop];
	if (name)
		*name = info->name;
	if (type)
		*type = info->type;
	if (flags)
		*flags = info->flags;
	return TRUE;
}

/* Internal accessors for vte-terminal.c. */
gboolean vte_priv_termprop_info_by_name(const char *name, int *id, VtePropertyType *type,
					VtePropertyFlags *flags)
{
	ensure_termprop_registry();
	VteTermpropInfo *info = g_hash_table_lookup(g_termprops_by_name, name);
	if (!info)
		return FALSE;
	if (id)
		*id = info->id;
	if (type)
		*type = info->type;
	if (flags)
		*flags = info->flags;
	return TRUE;
}

gboolean vte_priv_termprop_info_by_id(int id, VtePropertyType *type, VtePropertyFlags *flags)
{
	ensure_termprop_registry();
	if (id < 0 || id >= g_n_termprops || !g_termprops_by_id[id])
		return FALSE;
	if (type)
		*type = g_termprops_by_id[id]->type;
	if (flags)
		*flags = g_termprops_by_id[id]->flags;
	return TRUE;
}

int vte_priv_termprop_lookup_id(const char *name)
{
	ensure_termprop_registry();
	VteTermpropInfo *info = name ? g_hash_table_lookup(g_termprops_by_name, name) : NULL;
	return info ? info->id : -1;
}
