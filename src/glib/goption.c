/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GOptionContext subset: main option entries and groups, --help output,
 * string/int/int64/double/bool/string-array/filename/callback options and
 * G_OPTION_REMAINING.
 */
#include <glib.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct _GOptionGroup {
	gint ref_count;
	gchar *name;
	gchar *description;
	gchar *help_description;
	gpointer user_data;
	GDestroyNotify destroy;
	GPtrArray *entries; /* GOptionEntry copies */
	GOptionEntry *owned;
};

struct _GOptionContext {
	gchar *parameter_string;
	gchar *summary;
	gchar *description;
	gboolean help_enabled;
	gboolean ignore_unknown;
	GPtrArray *entries; /* GOptionEntry copies */
	GPtrArray *groups;
};

G_DEFINE_QUARK(g-option-error-quark, g_option_error)

static GOptionEntry *dtk_copy_entries(const GOptionEntry *entries)
{
	if (!entries)
		return NULL;
	gsize n = 0;
	while (entries[n].long_name != NULL)
		n++;
	GOptionEntry *copy = g_new0(GOptionEntry, n + 1);
	for (gsize i = 0; i < n; i++) {
		copy[i] = entries[i];
		if (copy[i].long_name && copy[i].long_name[0])
			copy[i].long_name = g_intern_string(copy[i].long_name);
		if (copy[i].description)
			copy[i].description = g_intern_string(copy[i].description);
		if (copy[i].arg_description)
			copy[i].arg_description = g_intern_string(copy[i].arg_description);
	}
	copy[n].long_name = NULL;
	return copy;
}

GOptionGroup *g_option_group_new(const gchar *name, const gchar *description,
				 const gchar *help_description, gpointer user_data,
				 GDestroyNotify destroy)
{
	GOptionGroup *group = g_new0(GOptionGroup, 1);
	group->ref_count = 1;
	group->name = g_strdup(name);
	group->description = g_strdup(description);
	group->help_description = g_strdup(help_description);
	group->user_data = user_data;
	group->destroy = destroy;
	group->entries = g_ptr_array_new();
	return group;
}

void g_option_group_add_entries(GOptionGroup *group, const GOptionEntry *entries)
{
	if (!group || !entries)
		return;
	GOptionEntry *copy = dtk_copy_entries(entries);
	if (copy)
		g_ptr_array_add(group->entries, copy);
}

GOptionGroup *g_option_group_ref(GOptionGroup *group)
{
	if (group)
		__atomic_add_fetch(&group->ref_count, 1, __ATOMIC_RELAXED);
	return group;
}

void g_option_group_unref(GOptionGroup *group)
{
	if (!group)
		return;
	if (__atomic_sub_fetch(&group->ref_count, 1, __ATOMIC_ACQ_REL) != 0)
		return;
	for (guint i = 0; i < group->entries->len; i++)
		g_free(group->entries->pdata[i]);
	g_ptr_array_unref(group->entries);
	if (group->destroy)
		group->destroy(group->user_data);
	g_free(group->name);
	g_free(group->description);
	g_free(group->help_description);
	g_free(group);
}

GOptionContext *g_option_context_new(const gchar *parameter_string)
{
	GOptionContext *ctx = g_new0(GOptionContext, 1);
	ctx->parameter_string = g_strdup(parameter_string);
	ctx->help_enabled = TRUE;
	ctx->entries = g_ptr_array_new();
	ctx->groups = g_ptr_array_new();
	return ctx;
}

void g_option_context_free(GOptionContext *context)
{
	if (!context)
		return;
	for (guint i = 0; i < context->entries->len; i++)
		g_free(context->entries->pdata[i]);
	g_ptr_array_unref(context->entries);
	for (guint i = 0; i < context->groups->len; i++)
		g_option_group_unref(context->groups->pdata[i]);
	g_ptr_array_unref(context->groups);
	g_free(context->parameter_string);
	g_free(context->summary);
	g_free(context->description);
	g_free(context);
}

void g_option_context_add_main_entries(GOptionContext *context, const GOptionEntry *entries,
				       const gchar *translation_domain)
{
	(void)translation_domain;
	if (!context || !entries)
		return;
	GOptionEntry *copy = dtk_copy_entries(entries);
	if (copy)
		g_ptr_array_add(context->entries, copy);
}

void g_option_context_add_group(GOptionContext *context, GOptionGroup *group)
{
	if (!context || !group)
		return;
	g_ptr_array_add(context->groups, group);
}

void g_option_context_set_help_enabled(GOptionContext *context, gboolean help_enabled)
{
	if (context)
		context->help_enabled = help_enabled ? TRUE : FALSE;
}

gboolean g_option_context_get_help_enabled(GOptionContext *context)
{
	return context ? context->help_enabled : FALSE;
}

void g_option_context_set_ignore_unknown_options(GOptionContext *context,
						 gboolean ignore_unknown)
{
	if (context)
		context->ignore_unknown = ignore_unknown ? TRUE : FALSE;
}

void g_option_context_set_summary(GOptionContext *context, const gchar *summary)
{
	if (!context)
		return;
	g_free(context->summary);
	context->summary = g_strdup(summary);
}

void g_option_context_set_description(GOptionContext *context, const gchar *description)
{
	if (!context)
		return;
	g_free(context->description);
	context->description = g_strdup(description);
}

static void dtk_append_entry_help(GString *out, const GOptionEntry *e)
{
	if (!e->long_name || !e->long_name[0] || (e->flags & G_OPTION_FLAG_HIDDEN))
		return;
	if (e->flags & G_OPTION_FLAG_DEPRECATED)
		return;
	g_string_append(out, "  ");
	if (e->short_name) {
		g_string_append_printf(out, "-%c, ", e->short_name);
	} else {
		g_string_append(out, "    ");
	}
	g_string_append_printf(out, "--%s", e->long_name);
	const gchar *argdesc = e->arg_description;
	if (e->arg == G_OPTION_ARG_STRING || e->arg == G_OPTION_ARG_FILENAME)
		argdesc = argdesc ? argdesc : "STRING";
	else if (e->arg == G_OPTION_ARG_INT)
		argdesc = argdesc ? argdesc : "INT";
	else if (e->arg == G_OPTION_ARG_INT64)
		argdesc = argdesc ? argdesc : "INT64";
	else if (e->arg == G_OPTION_ARG_DOUBLE)
		argdesc = argdesc ? argdesc : "DOUBLE";
	else if (e->arg == G_OPTION_ARG_STRING_ARRAY || e->arg == G_OPTION_ARG_FILENAME_ARRAY)
		argdesc = argdesc ? argdesc : "STRING";
	else if (e->arg == G_OPTION_ARG_CALLBACK && !(e->flags & G_OPTION_FLAG_NO_ARG))
		argdesc = argdesc ? argdesc : "ARG";
	else
		argdesc = NULL;
	if (argdesc)
		g_string_append_printf(out, "=%s", argdesc);
	gsize column = out->len;
	/* Pad to a reasonable description column. */
	while (column < 30) {
		g_string_append_c(out, ' ');
		column++;
	}
	if (e->description)
		g_string_append(out, e->description);
	g_string_append_c(out, '\n');
}

gchar *g_option_context_get_help(GOptionContext *context, gboolean main_help,
				 GOptionGroup *group)
{
	(void)main_help;
	(void)group;
	GString *out = g_string_new(NULL);
	const gchar *prg = g_get_prgname();
	if (!prg || !*prg)
		prg = "application";
	g_string_append(out, "Usage:\n  ");
	g_string_append(out, prg);
	g_string_append(out, " [OPTION…]");
	if (context && context->parameter_string && *context->parameter_string) {
		g_string_append_c(out, ' ');
		g_string_append(out, context->parameter_string);
	}
	g_string_append(out, "\n\n");
	if (context && context->summary && *context->summary)
		g_string_append_printf(out, "%s\n\n", context->summary);
	g_string_append(out, "Help Options:\n  -h, --help");
	gsize len = out->len;
	while (len < 30) {
		g_string_append_c(out, ' ');
		len++;
	}
	g_string_append(out, "Show help options\n\n");
	if (context && context->entries->len > 0) {
		g_string_append(out, "Application Options:\n");
		for (guint i = 0; i < context->entries->len; i++) {
			GOptionEntry *entries = context->entries->pdata[i];
			for (; entries->long_name; entries++)
				dtk_append_entry_help(out, entries);
		}
		g_string_append_c(out, '\n');
	}
	if (context) {
		for (guint gi = 0; gi < context->groups->len; gi++) {
			GOptionGroup *g = context->groups->pdata[gi];
			if (!g || g->entries->len == 0)
				continue;
			g_string_append_printf(out, "%s\n",
					       g->help_description ? g->help_description :
								     (g->name ? g->name : "Group"));
			for (guint i = 0; i < g->entries->len; i++) {
				GOptionEntry *entries = g->entries->pdata[i];
				for (; entries->long_name; entries++)
					dtk_append_entry_help(out, entries);
			}
			g_string_append_c(out, '\n');
		}
	}
	if (context && context->description && *context->description)
		g_string_append_printf(out, "%s\n", context->description);
	return g_string_free_and_steal(out);
}

typedef struct DTKOptionLookup {
	GOptionEntry *entry;
	GOptionGroup *group;
} DTKOptionLookup;

static gboolean dtk_find_long_option(GOptionContext *ctx, const gchar *name,
				     DTKOptionLookup *out)
{
	for (guint i = 0; i < ctx->entries->len; i++) {
		GOptionEntry *entries = ctx->entries->pdata[i];
		for (GOptionEntry *e = entries; e->long_name; e++) {
			if (e->long_name[0] && strcmp(e->long_name, name) == 0) {
				out->entry = e;
				out->group = NULL;
				return TRUE;
			}
		}
	}
	for (guint gi = 0; gi < ctx->groups->len; gi++) {
		GOptionGroup *g = ctx->groups->pdata[gi];
		for (guint i = 0; i < g->entries->len; i++) {
			GOptionEntry *entries = g->entries->pdata[i];
			for (GOptionEntry *e = entries; e->long_name; e++) {
				if (e->long_name[0] && strcmp(e->long_name, name) == 0) {
					out->entry = e;
					out->group = g;
					return TRUE;
				}
			}
		}
	}
	return FALSE;
}

static gboolean dtk_find_short_option(GOptionContext *ctx, gchar c, DTKOptionLookup *out)
{
	for (guint i = 0; i < ctx->entries->len; i++) {
		GOptionEntry *entries = ctx->entries->pdata[i];
		for (GOptionEntry *e = entries; e->long_name; e++) {
			if (e->short_name == c) {
				out->entry = e;
				out->group = NULL;
				return TRUE;
			}
		}
	}
	for (guint gi = 0; gi < ctx->groups->len; gi++) {
		GOptionGroup *g = ctx->groups->pdata[gi];
		for (guint i = 0; i < g->entries->len; i++) {
			GOptionEntry *entries = g->entries->pdata[i];
			for (GOptionEntry *e = entries; e->long_name; e++) {
				if (e->short_name == c) {
					out->entry = e;
					out->group = g;
					return TRUE;
				}
			}
		}
	}
	return FALSE;
}

static GOptionEntry *dtk_find_remaining_entry(GOptionContext *ctx)
{
	for (guint i = 0; i < ctx->entries->len; i++) {
		GOptionEntry *entries = ctx->entries->pdata[i];
		for (GOptionEntry *e = entries; e->long_name; e++) {
			if (e->long_name[0] == '\0')
				return e;
		}
	}
	return NULL;
}

static gboolean dtk_entry_takes_value(const GOptionEntry *e)
{
	switch (e->arg) {
	case G_OPTION_ARG_NONE:
		return FALSE;
	case G_OPTION_ARG_CALLBACK:
		return (e->flags & (G_OPTION_FLAG_NO_ARG | G_OPTION_FLAG_OPTIONAL_ARG)) == 0;
	default:
		return TRUE;
	}
}

static gboolean dtk_apply_option(GOptionContext *ctx, const DTKOptionLookup *found,
				 const gchar *value, gboolean has_value,
				 const gchar *optname, GError **error)
{
	(void)ctx;
	GOptionEntry *e = found->entry;
	if (!dtk_entry_takes_value(e) && has_value && e->arg != G_OPTION_ARG_CALLBACK) {
		if (error && !*error)
			g_set_error(error, G_OPTION_ERROR, G_OPTION_ERROR_BAD_VALUE,
				    "Option %s does not take a value", optname);
		return FALSE;
	}
	if (dtk_entry_takes_value(e) && !has_value) {
		if (error && !*error)
			g_set_error(error, G_OPTION_ERROR, G_OPTION_ERROR_BAD_VALUE,
				    "Missing argument for %s", optname);
		return FALSE;
	}
	gpointer data = e->arg_data;
	gpointer group_data = found->group ? found->group->user_data : NULL;
	switch (e->arg) {
	case G_OPTION_ARG_NONE:
		if (data) {
			gboolean val = (e->flags & G_OPTION_FLAG_REVERSE) ? FALSE : TRUE;
			*(gboolean *)data = val;
		}
		return TRUE;
	case G_OPTION_ARG_STRING:
	case G_OPTION_ARG_FILENAME:
		if (data) {
			gchar **slot = data;
			g_free(*slot);
			*slot = g_strdup(value);
		}
		return TRUE;
	case G_OPTION_ARG_INT: {
		gchar *end = NULL;
		gint64 v = g_ascii_strtoll(value, &end, 0);
		if (!end || *end != '\0' || end == value || v < G_MININT || v > G_MAXINT) {
			if (error && !*error)
				g_set_error(error, G_OPTION_ERROR, G_OPTION_ERROR_BAD_VALUE,
					    "Cannot parse integer value '%s' for %s", value,
					    optname);
			return FALSE;
		}
		if (data)
			*(gint *)data = (gint)v;
		return TRUE;
	}
	case G_OPTION_ARG_INT64: {
		gchar *end = NULL;
		gint64 v = g_ascii_strtoll(value, &end, 0);
		if (!end || *end != '\0' || end == value) {
			if (error && !*error)
				g_set_error(error, G_OPTION_ERROR, G_OPTION_ERROR_BAD_VALUE,
					    "Cannot parse integer value '%s' for %s", value,
					    optname);
			return FALSE;
		}
		if (data)
			*(gint64 *)data = v;
		return TRUE;
	}
	case G_OPTION_ARG_DOUBLE: {
		gchar *end = NULL;
		gdouble v = g_ascii_strtod(value, &end);
		if (!end || *end != '\0' || end == value) {
			if (error && !*error)
				g_set_error(error, G_OPTION_ERROR, G_OPTION_ERROR_BAD_VALUE,
					    "Cannot parse double value '%s' for %s", value,
					    optname);
			return FALSE;
		}
		if (data)
			*(gdouble *)data = v;
		return TRUE;
	}
	case G_OPTION_ARG_STRING_ARRAY:
	case G_OPTION_ARG_FILENAME_ARRAY:
		if (data) {
			gchar ***slot = data;
			guint n = *slot ? g_strv_length(*slot) : 0;
			gchar **newv = g_new0(gchar *, n + 2);
			for (guint i = 0; i < n; i++)
				newv[i] = (*slot)[i];
			newv[n] = g_strdup(value);
			g_free(*slot);
			*slot = newv;
		}
		return TRUE;
	case G_OPTION_ARG_CALLBACK: {
		GOptionArgFunc cb = (GOptionArgFunc)(gpointer)data;
		if (!cb)
			return TRUE;
		return cb(optname, has_value ? value : NULL, group_data,
			  error ? error : NULL);
	}
	default:
		return TRUE;
	}
}

gboolean g_option_context_parse(GOptionContext *context, gint *argc, gchar ***argv,
				GError **error)
{
	if (!context || !argc || !argv || !*argv)
		return FALSE;
	if (error && *error)
		return FALSE;
	gint in_argc = *argc;
	gchar **in_argv = *argv;
	GOptionEntry *remaining_entry = dtk_find_remaining_entry(context);
	gchar **remaining = g_new0(gchar *, (gsize)in_argc + 1);
	guint remaining_n = 0;
	GPtrArray *leftover = g_ptr_array_new();
	gboolean only_positional = FALSE;
	gboolean ok = TRUE;
	for (gint i = 1; i < in_argc && ok; i++) {
		gchar *arg = in_argv[i];
		if (!only_positional && strcmp(arg, "--") == 0) {
			only_positional = TRUE;
			continue;
		}
		if (!only_positional && context->help_enabled &&
		    (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0 ||
		     strcmp(arg, "-?") == 0)) {
			gchar *help = g_option_context_get_help(context, TRUE, NULL);
			fputs(help, stdout);
			fflush(stdout);
			g_free(help);
			for (guint j = 0; j < leftover->len; j++)
				g_free(leftover->pdata[j]);
			g_ptr_array_free(leftover, TRUE);
			g_free(remaining);
			exit(0);
		}
		DTKOptionLookup found = { NULL, NULL };
		gboolean is_option = FALSE;
		gchar *eq_value = NULL;
		gchar short_buf[3] = { '-', '\0', '\0' };
		gchar long_buf[260] = { 0 };
		const gchar *optname = arg;
		if (!only_positional && arg[0] == '-' && arg[1] == '-' && arg[2] != '\0') {
			gchar *name = arg + 2;
			gchar *eq = strchr(name, '=');
			gchar *name_copy = eq ? g_strndup(name, (gsize)(eq - name)) : g_strdup(name);
			if (dtk_find_long_option(context, name_copy, &found)) {
				is_option = TRUE;
				long_buf[0] = '-';
				long_buf[1] = '-';
				g_strlcpy(long_buf + 2, name_copy, sizeof(long_buf) - 2);
				optname = long_buf;
				if (eq)
					eq_value = eq + 1;
			} else {
				g_free(name_copy);
				if (context->ignore_unknown) {
					g_ptr_array_add(leftover, arg);
					continue;
				}
				if (error && !*error)
					g_set_error(error, G_OPTION_ERROR,
						    G_OPTION_ERROR_UNKNOWN_OPTION,
						    "Unknown option %s", arg);
				ok = FALSE;
				continue;
			}
			g_free(name_copy);
		} else if (!only_positional && arg[0] == '-' && arg[1] != '\0' &&
			   strcmp(arg, "-") != 0) {
			if (dtk_find_short_option(context, arg[1], &found)) {
				is_option = TRUE;
				short_buf[1] = arg[1];
				optname = short_buf;
				if (arg[2] == '=')
					eq_value = arg + 3;
				else if (arg[2] != '\0')
					eq_value = arg + 2;
			} else {
				if (context->ignore_unknown) {
					g_ptr_array_add(leftover, arg);
					continue;
				}
				if (error && !*error)
					g_set_error(error, G_OPTION_ERROR,
						    G_OPTION_ERROR_UNKNOWN_OPTION,
						    "Unknown option %s", arg);
				ok = FALSE;
				continue;
			}
		}
		if (!is_option) {
			if (remaining_entry) {
				remaining[remaining_n++] = arg;
			} else {
				g_ptr_array_add(leftover, arg);
			}
			continue;
		}
		gboolean takes = dtk_entry_takes_value(found.entry);
		gboolean has_value = FALSE;
		const gchar *value = NULL;
		gchar *allocated_value = NULL;
		if (takes) {
			if (eq_value) {
				has_value = TRUE;
				value = eq_value;
			} else if (i + 1 < in_argc) {
				has_value = TRUE;
				value = in_argv[++i];
			}
		} else if (found.entry->arg == G_OPTION_ARG_CALLBACK &&
			   !(found.entry->flags & G_OPTION_FLAG_NO_ARG)) {
			if (eq_value) {
				has_value = TRUE;
				value = eq_value;
			} else if (i + 1 < in_argc &&
				   !(found.entry->flags & G_OPTION_FLAG_OPTIONAL_ARG)) {
				has_value = TRUE;
				value = in_argv[++i];
			} else if (found.entry->flags & G_OPTION_FLAG_OPTIONAL_ARG) {
				has_value = FALSE;
			}
		} else if (eq_value) {
			has_value = TRUE;
			value = eq_value;
		}
		gboolean applied = dtk_apply_option(context, &found, value, has_value, optname, error);
		g_free(allocated_value);
		if (!applied)
			ok = FALSE;
	}
	if (ok && remaining_entry && remaining_entry->arg_data) {
		gchar ***slot = remaining_entry->arg_data;
		gchar **out = g_new0(gchar *, remaining_n + 1);
		for (guint i = 0; i < remaining_n; i++)
			out[i] = g_strdup(remaining[i]);
		if (remaining_entry->arg == G_OPTION_ARG_STRING_ARRAY ||
		    remaining_entry->arg == G_OPTION_ARG_FILENAME_ARRAY ||
		    remaining_entry->arg == G_OPTION_ARG_CALLBACK) {
			if (remaining_entry->arg == G_OPTION_ARG_CALLBACK) {
				GOptionArgFunc cb = (GOptionArgFunc)(gpointer)remaining_entry->arg_data;
				(void)cb;
			}
		}
		if (*slot)
			g_strfreev(*slot);
		*slot = out;
	}
	if (ok) {
		gchar **new_argv = g_new0(gchar *, leftover->len + 2);
		new_argv[0] = in_argv[0];
		for (guint i = 0; i < leftover->len; i++)
			new_argv[i + 1] = g_strdup(leftover->pdata[i]);
		*argc = (gint)leftover->len + 1;
		*argv = new_argv;
	}
	for (guint i = 0; i < leftover->len; i++)
		g_free(leftover->pdata[i]);
	g_ptr_array_free(leftover, TRUE);
	g_free(remaining);
	return ok;
}
