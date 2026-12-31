/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkIconTheme — icon theme lookup over local directories and GResource.
 *
 * Source-compatible with GTK 4.24 gtk/gtkicontheme.h and
 * gtk/gtkicontheme.c (original API design by Red Hat, 2002-2003;
 * https://gitlab.gnome.org/GNOME/gtk/-/blob/main/gtk/gtkicontheme.c).
 * Indexes index.theme Directories/ScaledDirectories, follows Inherits with
 * cycle protection, appends the hicolor fallback theme, scans search path
 * directories (including unthemed files directly in each path element) and
 * GResource icon trees. Supports SVG and PNG suffixes (including
 * .symbolic.png), size/type/scale matching and LTR/RTL direction variants.
 */
#include "gtk-private.h"
#include "gtk-icon-private.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
	ICON_DIR_FIXED = 0,
	ICON_DIR_SCALABLE,
	ICON_DIR_THRESHOLD
} IconDirType;

enum {
	ICON_SUFFIX_SVG = 1 << 0,
	ICON_SUFFIX_PNG = 1 << 1,
	ICON_SUFFIX_SYMBOLIC_PNG = 1 << 2
};

typedef struct {
	char *subdir;
	IconDirType type;
	int size;
	int min_size;
	int max_size;
	int threshold;
	int scale;
} DtkIconDirMeta;

typedef struct {
	DtkIconDirMeta meta;
	gboolean is_resource;
	char *path; /* local directory path or resource directory with trailing '/' */
	GHashTable *icons; /* char* name -> bits (GINT_TO_POINTER) */
} DtkIconDir;

typedef struct {
	char *name;
	GPtrArray *metas; /* DtkIconDirMeta* */
	GPtrArray *dirs; /* DtkIconDir* */
} DtkIconThemeData;

typedef struct {
	gboolean is_resource;
	char *svg_path;
	char *other_path;
	int other_suffix;
} DtkUnthemedIcon;

struct _GtkIconTheme {
	GObject parent_instance;
	GdkDisplay *display; /* borrowed, tracked with weak pointer */
	gboolean is_display_singleton;
	char **search_path;
	char **resource_path;
	char *current_theme;
	gboolean custom_theme;
	gboolean loaded;
	GPtrArray *themes; /* DtkIconThemeData* in lookup order */
	GHashTable *unthemed_icons; /* char* name -> DtkUnthemedIcon* */
	GHashTable *all_icons; /* char* name -> char* name */
	GHashTable *icon_cache; /* char* key -> GtkIconPaintable* */
};

typedef struct {
	GObjectClass parent_class;
	void (*changed)(GtkIconTheme *self);
} GtkIconThemeClass;

G_DEFINE_TYPE(GtkIconTheme, gtk_icon_theme, G_TYPE_OBJECT)

enum {
	PROP_0 = 0,
	PROP_DISPLAY,
	PROP_ICON_NAMES,
	PROP_SEARCH_PATH,
	PROP_RESOURCE_PATH,
	PROP_THEME_NAME,
	N_PROPS
};

static GParamSpec *theme_props[N_PROPS];
static guint theme_signals[1]; /* changed */

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

static void dtk_icon_dir_meta_free(gpointer data)
{
	DtkIconDirMeta *meta = data;
	if (!meta)
		return;
	g_free(meta->subdir);
	g_free(meta);
}

static void dtk_icon_dir_free(gpointer data)
{
	DtkIconDir *dir = data;
	if (!dir)
		return;
	g_free(dir->meta.subdir);
	g_free(dir->path);
	if (dir->icons)
		g_hash_table_destroy(dir->icons);
	g_free(dir);
}

static void dtk_theme_data_free(gpointer data)
{
	DtkIconThemeData *theme = data;
	if (!theme)
		return;
	g_free(theme->name);
	if (theme->metas)
		g_ptr_array_unref(theme->metas);
	if (theme->dirs)
		g_ptr_array_unref(theme->dirs);
	g_free(theme);
}

static void dtk_unthemed_free(gpointer data)
{
	DtkUnthemedIcon *u = data;
	if (!u)
		return;
	g_free(u->svg_path);
	g_free(u->other_path);
	g_free(u);
}

static int dtk_suffix_from_name(const char *name)
{
	if (!name)
		return 0;
	if (g_str_has_suffix(name, ".symbolic.png"))
		return ICON_SUFFIX_SYMBOLIC_PNG;
	if (g_str_has_suffix(name, ".png"))
		return ICON_SUFFIX_PNG;
	if (g_str_has_suffix(name, ".svg"))
		return ICON_SUFFIX_SVG;
	return 0;
}

static gsize dtk_strip_suffix_len(const char *name, int suffix)
{
	gsize len = strlen(name);
	if (suffix == ICON_SUFFIX_SYMBOLIC_PNG)
		return len >= 13 ? len - 13 : 0;
	return len >= 4 ? len - 4 : 0;
}

static int dtk_best_suffix(int bits)
{
	if (bits & ICON_SUFFIX_SYMBOLIC_PNG)
		return ICON_SUFFIX_SYMBOLIC_PNG;
	if (bits & ICON_SUFFIX_PNG)
		return ICON_SUFFIX_PNG;
	if (bits & ICON_SUFFIX_SVG)
		return ICON_SUFFIX_SVG;
	return 0;
}

static const char *dtk_suffix_string(int suffix)
{
	switch (suffix) {
	case ICON_SUFFIX_SVG: return ".svg";
	case ICON_SUFFIX_PNG: return ".png";
	case ICON_SUFFIX_SYMBOLIC_PNG: return ".symbolic.png";
	default: return "";
	}
}

static int dtk_suffix_rank(int suffix)
{
	switch (suffix) {
	case ICON_SUFFIX_SYMBOLIC_PNG: return 3;
	case ICON_SUFFIX_PNG: return 2;
	case ICON_SUFFIX_SVG: return 1;
	default: return 0;
	}
}

static gboolean dtk_icon_name_is_symbolic(const char *name)
{
	if (!name)
		return FALSE;
	return g_str_has_suffix(name, "-symbolic") ||
	       g_str_has_suffix(name, "-symbolic-ltr") ||
	       g_str_has_suffix(name, "-symbolic-rtl");
}

/* ------------------------------------------------------------------ */
/* Directory metadata and scanning                                     */
/* ------------------------------------------------------------------ */

static DtkIconDirMeta *dtk_dir_meta_new(const char *subdir, IconDirType type, int size,
					int min_size, int max_size, int threshold, int scale)
{
	DtkIconDirMeta *meta = g_new0(DtkIconDirMeta, 1);
	meta->subdir = g_strdup(subdir ? subdir : "");
	meta->type = type;
	meta->size = size > 0 ? size : 16;
	if (min_size > 0)
		meta->min_size = min_size;
	else
		meta->min_size = meta->size;
	if (max_size > 0)
		meta->max_size = max_size;
	else
		meta->max_size = meta->size;
	meta->threshold = threshold >= 0 ? threshold : 2;
	meta->scale = scale > 0 ? scale : 1;
	return meta;
}

static DtkIconDir *dtk_icon_dir_new(const DtkIconDirMeta *meta, const char *path,
				    gboolean is_resource, GHashTable *icons)
{
	DtkIconDir *dir = g_new0(DtkIconDir, 1);
	dir->meta.subdir = g_strdup(meta->subdir ? meta->subdir : "");
	dir->meta.type = meta->type;
	dir->meta.size = meta->size;
	dir->meta.min_size = meta->min_size;
	dir->meta.max_size = meta->max_size;
	dir->meta.threshold = meta->threshold;
	dir->meta.scale = meta->scale;
	dir->is_resource = is_resource;
	dir->path = g_strdup(path);
	dir->icons = icons;
	return dir;
}

static GHashTable *dtk_hash_icons_new(void)
{
	return g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
}

static void dtk_hash_add_icon(GHashTable *icons, const char *name, int bits)
{
	gsize base_len = dtk_strip_suffix_len(name, bits);
	if (base_len == 0)
		return;
	char *base = g_strndup(name, base_len);
	int old = GPOINTER_TO_INT(g_hash_table_lookup(icons, base));
	int merged = old | bits;
	if (merged != old || old == 0)
		g_hash_table_replace(icons, base, GINT_TO_POINTER(merged));
	else
		g_free(base);
}

static GHashTable *dtk_scan_local_dir(const char *path)
{
	GDir *dir = g_dir_open(path, 0, NULL);
	if (!dir)
		return NULL;
	GHashTable *icons = dtk_hash_icons_new();
	const char *name;
	while ((name = g_dir_read_name(dir))) {
		int suffix = dtk_suffix_from_name(name);
		if (!suffix)
			continue;
		dtk_hash_add_icon(icons, name, suffix);
	}
	g_dir_close(dir);
	if (g_hash_table_size(icons) == 0) {
		g_hash_table_destroy(icons);
		return NULL;
	}
	return icons;
}

static gboolean dtk_scan_theme_index(GKeyFile *kf, DtkIconThemeData *theme)
{
	char **dirs = g_key_file_get_string_list(kf, "Icon Theme", "Directories", NULL, NULL);
	char **scaled = g_key_file_get_string_list(kf, "Icon Theme", "ScaledDirectories", NULL,
						   NULL);
	if (!dirs && !scaled) {
		g_strfreev(dirs);
		g_strfreev(scaled);
		return FALSE;
	}
	for (int pass = 0; pass < 2; pass++) {
		char **list = pass == 0 ? dirs : scaled;
		if (!list)
			continue;
		for (gsize i = 0; list[i]; i++) {
			const char *subdir = list[i];
			if (!subdir || !*subdir)
				continue;
			GError *error = NULL;
			int size = g_key_file_get_integer(kf, subdir, "Size", &error);
			if (error) {
				g_clear_error(&error);
				continue;
			}
			IconDirType type = ICON_DIR_THRESHOLD;
			char *type_str = g_key_file_get_string(kf, subdir, "Type", NULL);
			if (type_str) {
				if (g_ascii_strcasecmp(type_str, "Fixed") == 0)
					type = ICON_DIR_FIXED;
				else if (g_ascii_strcasecmp(type_str, "Scalable") == 0)
					type = ICON_DIR_SCALABLE;
				else if (g_ascii_strcasecmp(type_str, "Threshold") == 0)
					type = ICON_DIR_THRESHOLD;
				g_free(type_str);
			}
			int min_size = g_key_file_has_key(kf, subdir, "MinSize", NULL) ?
					       g_key_file_get_integer(kf, subdir, "MinSize", NULL) :
					       size;
			int max_size = g_key_file_has_key(kf, subdir, "MaxSize", NULL) ?
					       g_key_file_get_integer(kf, subdir, "MaxSize", NULL) :
					       size;
			int threshold = g_key_file_has_key(kf, subdir, "Threshold", NULL) ?
						g_key_file_get_integer(kf, subdir, "Threshold", NULL) :
						2;
			int scale = g_key_file_has_key(kf, subdir, "Scale", NULL) ?
					    g_key_file_get_integer(kf, subdir, "Scale", NULL) :
					    1;
			g_ptr_array_add(theme->metas,
					dtk_dir_meta_new(subdir, type, size, min_size, max_size,
							 threshold, scale));
		}
	}
	g_strfreev(dirs);
	g_strfreev(scaled);
	return TRUE;
}

static const char *const dtk_standard_contexts[] = {
	"actions", "animations", "apps", "categories", "devices", "emblems",
	"emotes", "filesystems", "intl", "mimetypes", "notifications",
	"places", "status", "ui"
};

static const int dtk_standard_sizes[] = { 16, 22, 24, 32, 48, 64, 96, 128, 256 };

static void dtk_populate_builtin_hicolor(DtkIconThemeData *theme)
{
	for (gsize c = 0; c < G_N_ELEMENTS(dtk_standard_contexts); c++) {
		const char *ctx = dtk_standard_contexts[c];
		for (gsize s = 0; s < G_N_ELEMENTS(dtk_standard_sizes); s++) {
			int size = dtk_standard_sizes[s];
			char *sub = g_strdup_printf("%dx%d/%s", size, size, ctx);
			g_ptr_array_add(theme->metas,
					dtk_dir_meta_new(sub, ICON_DIR_THRESHOLD, size, size,
							 size, 2, 1));
			g_free(sub);
			sub = g_strdup_printf("%dx%d@2/%s", size, size, ctx);
			g_ptr_array_add(theme->metas,
					dtk_dir_meta_new(sub, ICON_DIR_THRESHOLD, size, size,
							 size, 2, 2));
			g_free(sub);
		}
		char *sub = g_strdup_printf("scalable/%s", ctx);
		g_ptr_array_add(theme->metas,
				dtk_dir_meta_new(sub, ICON_DIR_SCALABLE, 128, 8, 512, 2, 1));
		g_free(sub);
		sub = g_strdup_printf("symbolic/%s", ctx);
		g_ptr_array_add(theme->metas,
				dtk_dir_meta_new(sub, ICON_DIR_SCALABLE, 16, 8, 512, 2, 1));
		g_free(sub);
	}
}

static DtkIconDirMeta *dtk_theme_find_meta_by_rel(DtkIconThemeData *theme, const char *rel)
{
	DtkIconDirMeta *best = NULL;
	gsize best_len = 0;
	for (guint i = 0; i < theme->metas->len; i++) {
		DtkIconDirMeta *meta = g_ptr_array_index(theme->metas, i);
		gsize mlen = strlen(meta->subdir);
		gsize rlen = strlen(rel);
		if (mlen == 0 || mlen > rlen)
			continue;
		if (strcmp(rel + rlen - mlen, meta->subdir) != 0)
			continue;
		if (mlen != rlen && rel[rlen - mlen - 1] != '/')
			continue;
		if (mlen > best_len) {
			best = meta;
			best_len = mlen;
		}
	}
	return best;
}

static void dtk_meta_from_heuristic(const char *rel, DtkIconDirMeta *out)
{
	memset(out, 0, sizeof(*out));
	out->subdir = (char *)rel;
	out->type = ICON_DIR_THRESHOLD;
	out->size = 16;
	out->min_size = 16;
	out->max_size = 16;
	out->threshold = 2;
	out->scale = 1;
	char **parts = g_strsplit(rel ? rel : "", "/", -1);
	for (int i = (int)g_strv_length(parts) - 1; i >= 0; i--) {
		const char *part = parts[i];
		if (!part || !*part)
			continue;
		if (g_ascii_strcasecmp(part, "scalable") == 0) {
			out->type = ICON_DIR_SCALABLE;
			out->size = 128;
			out->min_size = 8;
			out->max_size = 512;
			break;
		}
		if (g_ascii_strcasecmp(part, "symbolic") == 0) {
			out->type = ICON_DIR_SCALABLE;
			out->size = 16;
			out->min_size = 8;
			out->max_size = 512;
			break;
		}
		char *end = NULL;
		long size = strtol(part, &end, 10);
		if (end != part && size > 0 && size <= 4096) {
			out->size = (int)size;
			out->min_size = out->size;
			out->max_size = out->size;
			if (*end == 'x' || *end == 'X') {
				char *end2 = NULL;
				long size2 = strtol(end + 1, &end2, 10);
				if (end2 != end + 1 && size2 > 0 && size2 <= 4096) {
					if (size2 > size)
						out->size = (int)size2;
					out->max_size = out->size;
					out->min_size = out->size;
					end = end2;
				}
			}
			if (*end == '@') {
				char *end3 = NULL;
				long scale = strtol(end + 1, &end3, 10);
				if (end3 != end + 1 && scale >= 1 && scale <= 8)
					out->scale = (int)scale;
			}
			break;
		}
	}
	g_strfreev(parts);
}

static char *dtk_resource_join(const char *root, const char *rel)
{
	if (!rel || !*rel) {
		if (strcmp(root, "/") == 0)
			return g_strdup("/");
		return g_strconcat(root, "/", NULL);
	}
	if (strcmp(root, "/") == 0)
		return g_strconcat("/", rel, "/", NULL);
	return g_strconcat(root, "/", rel, "/", NULL);
}

static void dtk_unthemed_add(GtkIconTheme *self, const char *name, const char *path,
			     gboolean is_resource, int suffix)
{
	if (!name || !*name || !path)
		return;
	DtkUnthemedIcon *u = g_hash_table_lookup(self->unthemed_icons, name);
	if (!u) {
		u = g_new0(DtkUnthemedIcon, 1);
		u->is_resource = is_resource;
		g_hash_table_insert(self->unthemed_icons, g_strdup(name), u);
	}
	if (suffix == ICON_SUFFIX_SVG) {
		if (!u->svg_path)
			u->svg_path = g_strdup(path);
	} else if (!u->other_path || dtk_suffix_rank(suffix) > dtk_suffix_rank(u->other_suffix)) {
		g_free(u->other_path);
		u->other_path = g_strdup(path);
		u->other_suffix = suffix;
	}
}

static void dtk_scan_resource_tree(GtkIconTheme *self, DtkIconThemeData *theme,
				   const char *root, const char *rel, int depth,
				   int *visited)
{
	if (depth > 4 || *visited > 2048)
		return;
	(*visited)++;
	char *full = dtk_resource_join(root, rel);
	char **children = g_resources_enumerate_children(full, 0, NULL);
	if (!children) {
		g_free(full);
		return;
	}
	GHashTable *icons = NULL;
	for (gsize i = 0; children[i]; i++) {
		const char *child = children[i];
		if (!child || !*child)
			continue;
		gsize clen = strlen(child);
		if (child[clen - 1] == '/') {
			char *dirname = g_strndup(child, clen - 1);
			char *subrel = (!rel || !*rel) ? g_strdup(dirname) :
							g_strconcat(rel, "/", dirname, NULL);
			dtk_scan_resource_tree(self, theme, root, subrel, depth + 1, visited);
			g_free(subrel);
			g_free(dirname);
			continue;
		}
		int suffix = dtk_suffix_from_name(child);
		if (!suffix)
			continue;
		if (!rel || !*rel) {
			char *path = g_strconcat(full, child, NULL);
			gsize base_len = dtk_strip_suffix_len(child, suffix);
			char *base = g_strndup(child, base_len);
			dtk_unthemed_add(self, base, path, TRUE, suffix);
			g_free(base);
			g_free(path);
		} else {
			if (!icons)
				icons = dtk_hash_icons_new();
			dtk_hash_add_icon(icons, child, suffix);
		}
	}
	g_strfreev(children);
	if (icons && g_hash_table_size(icons) > 0 && rel && *rel) {
		DtkIconDirMeta *match = dtk_theme_find_meta_by_rel(theme, rel);
		DtkIconDirMeta heuristic;
		if (!match) {
			dtk_meta_from_heuristic(rel, &heuristic);
			match = &heuristic;
		}
		DtkIconDir *dir = dtk_icon_dir_new(match, full, TRUE, icons);
		g_ptr_array_add(theme->dirs, dir);
	} else if (icons) {
		g_hash_table_destroy(icons);
	}
	g_free(full);
}

static void dtk_theme_add_dir(GPtrArray *dirs, DtkIconDirMeta *meta, const char *path,
			      gboolean is_resource, GHashTable *icons)
{
	g_ptr_array_add(dirs, dtk_icon_dir_new(meta, path, is_resource, icons));
}

static void dtk_scan_disk_theme(GtkIconTheme *self, DtkIconThemeData *theme)
{
	if (!self->search_path)
		return;
	for (guint m = 0; m < theme->metas->len; m++) {
		DtkIconDirMeta *meta = g_ptr_array_index(theme->metas, m);
		for (int b = 0; self->search_path[b]; b++) {
			char *path = g_build_filename(self->search_path[b], theme->name,
						      meta->subdir, NULL);
			GHashTable *icons = dtk_scan_local_dir(path);
			if (icons)
				dtk_theme_add_dir(theme->dirs, meta, path, FALSE, icons);
			g_free(path);
		}
	}
}

static void dtk_scan_unthemed_dirs(GtkIconTheme *self)
{
	if (!self->search_path)
		return;
	for (int b = 0; self->search_path[b]; b++) {
		GDir *dir = g_dir_open(self->search_path[b], 0, NULL);
		if (!dir)
			continue;
		const char *name;
		while ((name = g_dir_read_name(dir))) {
			int suffix = dtk_suffix_from_name(name);
			if (!suffix)
				continue;
			gsize base_len = dtk_strip_suffix_len(name, suffix);
			char *base = g_strndup(name, base_len);
			char *path = g_build_filename(self->search_path[b], name, NULL);
			dtk_unthemed_add(self, base, path, FALSE, suffix);
			g_free(path);
			g_free(base);
		}
		g_dir_close(dir);
	}
}

static gboolean dtk_visited_contains(GPtrArray *visited, const char *name)
{
	for (guint i = 0; i < visited->len; i++)
		if (strcmp(g_ptr_array_index(visited, i), name) == 0)
			return TRUE;
	return FALSE;
}

static void dtk_insert_theme(GtkIconTheme *self, const char *theme_name, GPtrArray *visited,
			     int depth)
{
	if (!theme_name || !*theme_name || depth > 16)
		return;
	if (dtk_visited_contains(visited, theme_name))
		return;
	g_ptr_array_add(visited, g_strdup(theme_name));

	GKeyFile *kf = NULL;
	if (self->search_path) {
		for (int b = 0; self->search_path[b]; b++) {
			char *theme_dir = g_build_filename(self->search_path[b], theme_name, NULL);
			if (g_file_test(theme_dir, G_FILE_TEST_IS_DIR)) {
				char *index = g_build_filename(theme_dir, "index.theme", NULL);
				if (g_file_test(index, G_FILE_TEST_IS_REGULAR)) {
					GKeyFile *candidate = g_key_file_new();
					g_key_file_set_list_separator(candidate, ',');
					if (g_key_file_load_from_file(candidate, index, 0, NULL))
						kf = candidate;
					else
						g_key_file_free(candidate);
				}
				g_free(index);
			}
			g_free(theme_dir);
			if (kf)
				break;
		}
	}
	gboolean is_hicolor = strcmp(theme_name, "hicolor") == 0;
	if (!kf && !is_hicolor)
		return;

	DtkIconThemeData *theme = g_new0(DtkIconThemeData, 1);
	theme->name = g_strdup(theme_name);
	theme->metas = g_ptr_array_new_with_free_func(dtk_icon_dir_meta_free);
	theme->dirs = g_ptr_array_new_with_free_func(dtk_icon_dir_free);
	if (kf) {
		dtk_scan_theme_index(kf, theme);
	} else {
		dtk_populate_builtin_hicolor(theme);
	}
	char **inherits = NULL;
	if (kf) {
		inherits = g_key_file_get_string_list(kf, "Icon Theme", "Inherits", NULL,
						      NULL);
		g_key_file_free(kf);
	}
	g_ptr_array_add(self->themes, theme);
	dtk_scan_disk_theme(self, theme);
	if (is_hicolor && self->resource_path) {
		int visited_nodes = 0;
		for (int r = 0; self->resource_path[r]; r++) {
			const char *rp = self->resource_path[r];
			if (!rp || rp[0] != '/')
				continue;
			char *root = g_strdup(rp);
			gsize len = strlen(root);
			while (len > 1 && root[len - 1] == '/')
				root[--len] = '\0';
			dtk_scan_resource_tree(self, theme, root, NULL, 0, &visited_nodes);
			g_free(root);
		}
	}
	if (inherits) {
		for (gsize i = 0; inherits[i]; i++) {
			char *parent = g_strstrip(inherits[i]);
			if (*parent)
				dtk_insert_theme(self, parent, visited, depth + 1);
		}
		g_strfreev(inherits);
	}
}

static gboolean dtk_theme_dir_appears(char **search_path, const char *name)
{
	if (!search_path)
		return FALSE;
	for (int b = 0; search_path[b]; b++) {
		char *dir = g_build_filename(search_path[b], name, NULL);
		char *index = g_build_filename(dir, "index.theme", NULL);
		gboolean found = g_file_test(dir, G_FILE_TEST_IS_DIR) &&
				 g_file_test(index, G_FILE_TEST_IS_REGULAR);
		g_free(index);
		g_free(dir);
		if (found)
			return TRUE;
	}
	return FALSE;
}

static char *dtk_resolve_default_theme(GtkIconTheme *self)
{
	const char *env = g_getenv("GTK_ICON_THEME");
	if (env && *env)
		return g_strdup(env);
	env = g_getenv("GTK_THEME");
	if (env && *env) {
		const char *colon = strchr(env, ':');
		gsize len = colon ? (gsize)(colon - env) : strlen(env);
		if (len > 0)
			return g_strndup(env, len);
	}
	if (dtk_theme_dir_appears(self->search_path, "Adwaita"))
		return g_strdup("Adwaita");
	return g_strdup("hicolor");
}

/* ------------------------------------------------------------------ */
/* Size matching                                                       */
/* ------------------------------------------------------------------ */

static gint64 dtk_dir_size_difference(const DtkIconDir *dir, int size, int scale)
{
	gint64 scaled_size = (gint64)size * scale;
	gint64 scaled_dir = (gint64)dir->meta.size * dir->meta.scale;
	gint64 min_size, max_size;
	switch (dir->meta.type) {
	case ICON_DIR_FIXED:
		return scaled_size >= scaled_dir ? scaled_size - scaled_dir :
						   scaled_dir - scaled_size;
	case ICON_DIR_SCALABLE:
		min_size = (gint64)dir->meta.min_size * dir->meta.scale;
		max_size = (gint64)dir->meta.max_size * dir->meta.scale;
		if (scaled_size < min_size)
			return min_size - scaled_size;
		if (scaled_size > max_size)
			return scaled_size - max_size;
		return 0;
	case ICON_DIR_THRESHOLD:
	default:
		min_size = ((gint64)dir->meta.size - dir->meta.threshold) *
			   dir->meta.scale;
		max_size = ((gint64)dir->meta.size + dir->meta.threshold) *
			   dir->meta.scale;
		if (min_size < 0)
			min_size = 0;
		if (scaled_size < min_size)
			return min_size - scaled_size;
		if (scaled_size > max_size)
			return scaled_size - max_size;
		return 0;
	}
}

static gboolean dtk_compare_dir_matches(const DtkIconDir *a, gint64 diff_a,
					const DtkIconDir *b, gint64 diff_b,
					int requested_size, int requested_scale)
{
	if (diff_a == 0) {
		if (diff_b != 0)
			return TRUE;
	} else {
		if (a->meta.size >= requested_size && b->meta.size < requested_size)
			return TRUE;
		if (a->meta.size < requested_size && b->meta.size >= requested_size)
			return FALSE;
		if (diff_a < diff_b)
			return TRUE;
		if (diff_a > diff_b)
			return FALSE;
	}
	if (a->meta.scale == requested_scale && b->meta.scale != requested_scale)
		return TRUE;
	if (a->meta.scale != requested_scale && b->meta.scale == requested_scale)
		return FALSE;
	if (a->meta.type != ICON_DIR_SCALABLE && b->meta.type == ICON_DIR_SCALABLE)
		return TRUE;
	if (a->meta.type == ICON_DIR_SCALABLE && b->meta.type != ICON_DIR_SCALABLE)
		return FALSE;
	gint64 da = llabs((gint64)requested_size * requested_scale -
			  (gint64)a->meta.size * a->meta.scale);
	gint64 db = llabs((gint64)requested_size * requested_scale -
			  (gint64)b->meta.size * b->meta.scale);
	return da <= db;
}

static GtkIconPaintable *dtk_theme_lookup_icon(DtkIconThemeData *theme, const char *icon_name,
					       int size, int scale)
{
	DtkIconDir *best = NULL;
	int best_bits = 0;
	gint64 best_diff = 0;
	for (guint i = 0; i < theme->dirs->len; i++) {
		DtkIconDir *dir = g_ptr_array_index(theme->dirs, i);
		int bits = GPOINTER_TO_INT(g_hash_table_lookup(dir->icons, icon_name));
		if (!bits)
			continue;
		gint64 diff = dtk_dir_size_difference(dir, size, scale);
		if (!best || dtk_compare_dir_matches(dir, diff, best, best_diff, size, scale)) {
			best = dir;
			best_bits = bits;
			best_diff = diff;
		}
	}
	if (!best)
		return NULL;
	int suffix = dtk_best_suffix(best_bits);
	char *filename = g_strconcat(icon_name, dtk_suffix_string(suffix), NULL);
	GtkIconPaintable *icon = NULL;
	if (best->is_resource) {
		char *path = g_strconcat(best->path, filename, NULL);
		icon = _dtk_icon_paintable_new_for_resource(path, icon_name, size, scale);
		g_free(path);
	} else {
		char *path = g_build_filename(best->path, filename, NULL);
		GFile *file = g_file_new_for_path(path);
		if (file) {
			icon = gtk_icon_paintable_new_for_file(file, size, scale);
			g_object_unref(file);
		}
		if (icon)
			dtk_icon_paintable_set_icon_name_internal(icon, icon_name);
		g_free(path);
	}
	g_free(filename);
	return icon;
}

/* ------------------------------------------------------------------ */
/* Theme cache                                                         */
/* ------------------------------------------------------------------ */

static void dtk_theme_invalidate(GtkIconTheme *self)
{
	if (!self)
		return;
	if (self->icon_cache)
		g_hash_table_remove_all(self->icon_cache);
	if (self->themes) {
		g_ptr_array_unref(self->themes);
		self->themes = NULL;
	}
	if (self->unthemed_icons) {
		g_hash_table_destroy(self->unthemed_icons);
		self->unthemed_icons = NULL;
	}
	if (self->all_icons) {
		g_hash_table_destroy(self->all_icons);
		self->all_icons = NULL;
	}
	self->loaded = FALSE;
}

static void dtk_theme_update_default_name(GtkIconTheme *self)
{
	if (self->custom_theme)
		return;
	char *resolved = dtk_resolve_default_theme(self);
	if (g_strcmp0(self->current_theme, resolved) != 0) {
		g_free(self->current_theme);
		self->current_theme = resolved;
	} else {
		g_free(resolved);
	}
}

static void dtk_theme_ensure_loaded(GtkIconTheme *self)
{
	if (self->loaded)
		return;
	if (!self->themes)
		self->themes = g_ptr_array_new_with_free_func(dtk_theme_data_free);
	if (!self->unthemed_icons)
		self->unthemed_icons = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
							     dtk_unthemed_free);
	if (!self->all_icons)
		self->all_icons = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	GPtrArray *visited = g_ptr_array_new_with_free_func(g_free);
	if (!self->custom_theme)
		dtk_theme_update_default_name(self);
	dtk_insert_theme(self, self->current_theme ? self->current_theme : "hicolor", visited, 0);
	dtk_insert_theme(self, "hicolor", visited, 0);
	g_ptr_array_unref(visited);
	dtk_scan_unthemed_dirs(self);
	for (guint t = 0; t < self->themes->len; t++) {
		DtkIconThemeData *theme = g_ptr_array_index(self->themes, t);
		for (guint d = 0; d < theme->dirs->len; d++) {
			DtkIconDir *dir = g_ptr_array_index(theme->dirs, d);
			GHashTableIter iter;
			gpointer key = NULL;
			g_hash_table_iter_init(&iter, dir->icons);
			while (g_hash_table_iter_next(&iter, &key, NULL)) {
				if (!g_hash_table_contains(self->all_icons, key))
					g_hash_table_insert(self->all_icons, g_strdup(key), NULL);
			}
		}
	}
	{
		GHashTableIter iter;
		gpointer key = NULL;
		g_hash_table_iter_init(&iter, self->unthemed_icons);
		while (g_hash_table_iter_next(&iter, &key, NULL)) {
			if (!g_hash_table_contains(self->all_icons, key))
				g_hash_table_insert(self->all_icons, g_strdup(key), NULL);
		}
	}
	if (!g_hash_table_contains(self->all_icons, "image-missing"))
		g_hash_table_insert(self->all_icons, g_strdup("image-missing"), NULL);
	self->loaded = TRUE;
}

/* ------------------------------------------------------------------ */
/* Lookup                                                              */
/* ------------------------------------------------------------------ */

static void dtk_name_list_add(GPtrArray *names, const char *name, const char *dir_suffix)
{
	if (!name)
		return;
	if (dir_suffix)
		g_ptr_array_add(names, g_strconcat(name, dir_suffix, NULL));
	g_ptr_array_add(names, g_strdup(name));
}

static GtkIconPaintable *dtk_real_choose_icon(GtkIconTheme *self, const char *const *icon_names,
					      int size, int scale,
					      GtkIconLookupFlags flags)
{
	dtk_theme_ensure_loaded(self);
	GtkIconPaintable *icon = NULL;
	/* Prefer symbolic icons in any theme before regular icons. */
	for (guint t = 0; t < self->themes->len && !icon; t++) {
		DtkIconThemeData *theme = g_ptr_array_index(self->themes, t);
		for (int i = 0; icon_names[i] && dtk_icon_name_is_symbolic(icon_names[i]); i++) {
			icon = dtk_theme_lookup_icon(theme, icon_names[i], size, scale);
			if (icon)
				break;
		}
	}
	if (!icon) {
		for (guint t = 0; t < self->themes->len && !icon; t++) {
			DtkIconThemeData *theme = g_ptr_array_index(self->themes, t);
			for (int i = 0; icon_names[i]; i++) {
				icon = dtk_theme_lookup_icon(theme, icon_names[i], size, scale);
				if (icon)
					break;
			}
		}
	}
	if (!icon) {
		for (int i = 0; icon_names[i]; i++) {
			DtkUnthemedIcon *u = g_hash_table_lookup(self->unthemed_icons,
								 icon_names[i]);
			if (!u)
				continue;
			const char *path = u->other_path ? u->other_path : u->svg_path;
			if (!path)
				continue;
			if (u->is_resource) {
				icon = _dtk_icon_paintable_new_for_resource(path,
									    icon_names[i], size,
									    scale);
			} else {
				GFile *file = g_file_new_for_path(path);
				if (file) {
					icon = gtk_icon_paintable_new_for_file(file, size,
									       scale);
					if (icon)
						dtk_icon_paintable_set_icon_name_internal(
							icon, icon_names[i]);
					g_object_unref(file);
				}
			}
			if (icon)
				break;
		}
	}
	if (icon)
		return icon;
	if (icon_names[0] && strcmp(icon_names[0], "image-missing") == 0)
		return _dtk_icon_paintable_new_builtin_missing(size, scale);
	const char *missing[2] = { "image-missing", NULL };
	icon = dtk_real_choose_icon(self, missing, size, scale, flags);
	if (!icon)
		icon = _dtk_icon_paintable_new_builtin_missing(size, scale);
	return icon;
}

static char *dtk_lookup_cache_key(const char * const *names, int size, int scale,
				  GtkTextDirection direction, GtkIconLookupFlags flags)
{
	GString *key = g_string_new(NULL);
	g_string_append_printf(key, "%d|%d|%d|%d", (int)flags, size, scale, (int)direction);
	for (int i = 0; names[i]; i++) {
		g_string_append_c(key, '\n');
		g_string_append(key, names[i]);
	}
	return g_string_free(key, FALSE);
}

static char **dtk_build_raw_names(const char *icon_name, const char *fallbacks[])
{
	GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);
	g_ptr_array_add(arr, g_strdup(icon_name));
	if (fallbacks) {
		for (int i = 0; fallbacks[i]; i++)
			g_ptr_array_add(arr, g_strdup(fallbacks[i]));
	}
	char **result = g_new0(char *, arr->len + 1);
	for (guint i = 0; i < arr->len; i++)
		result[i] = g_strdup(g_ptr_array_index(arr, i));
	g_ptr_array_unref(arr);
	return result;
}

static void dtk_strip_symbolic_suffix(const char *name, char **base_out)
{
	gsize len = strlen(name);
	if (g_str_has_suffix(name, "-symbolic-ltr") ||
	    g_str_has_suffix(name, "-symbolic-rtl")) {
		*base_out = g_strndup(name, len >= 13 ? len - 13 : 0);
	} else if (g_str_has_suffix(name, "-symbolic")) {
		*base_out = g_strndup(name, len >= 9 ? len - 9 : 0);
	} else {
		*base_out = g_strdup(name);
	}
}

GtkIconPaintable *gtk_icon_theme_lookup_icon(GtkIconTheme *self, const char *icon_name,
					     const char *fallbacks[], int size, int scale,
					     GtkTextDirection direction, GtkIconLookupFlags flags)
{
	g_return_val_if_fail(GTK_IS_ICON_THEME(self), NULL);
	g_return_val_if_fail(icon_name != NULL, NULL);
	g_return_val_if_fail(scale >= 1, NULL);
	if (size < 1)
		size = 16;
	if (size > 65536)
		size = 65536;
	if (direction != GTK_TEXT_DIR_LTR && direction != GTK_TEXT_DIR_RTL)
		direction = GTK_TEXT_DIR_NONE;
	char **raw_names = dtk_build_raw_names(icon_name, fallbacks);
	char *cache_key = dtk_lookup_cache_key((const char *const *)raw_names, size, scale,
					       direction, flags);
	GtkIconPaintable *cached = g_hash_table_lookup(self->icon_cache, cache_key);
	if (cached) {
		g_free(cache_key);
		g_strfreev(raw_names);
		return g_object_ref(cached);
	}
	GPtrArray *names = g_ptr_array_new_with_free_func(g_free);
	gboolean has_regular = FALSE, has_symbolic = FALSE;
	for (int i = 0; raw_names[i]; i++) {
		if (dtk_icon_name_is_symbolic(raw_names[i]))
			has_symbolic = TRUE;
		else
			has_regular = TRUE;
	}
	const char *dir_suffix = direction == GTK_TEXT_DIR_LTR ? "-ltr" :
				 direction == GTK_TEXT_DIR_RTL ? "-rtl" : NULL;
	if ((flags & GTK_ICON_LOOKUP_FORCE_REGULAR) && has_symbolic) {
		for (int i = 0; raw_names[i]; i++) {
			if (dtk_icon_name_is_symbolic(raw_names[i])) {
				char *base = NULL;
				dtk_strip_symbolic_suffix(raw_names[i], &base);
				dtk_name_list_add(names, base, dir_suffix);
				g_free(base);
			} else {
				dtk_name_list_add(names, raw_names[i], dir_suffix);
			}
		}
		for (int i = 0; raw_names[i]; i++) {
			if (dtk_icon_name_is_symbolic(raw_names[i]))
				dtk_name_list_add(names, raw_names[i], dir_suffix);
		}
	} else if ((flags & GTK_ICON_LOOKUP_FORCE_SYMBOLIC) && has_regular) {
		for (int i = 0; raw_names[i]; i++) {
			if (!dtk_icon_name_is_symbolic(raw_names[i])) {
				char *sym = g_strconcat(raw_names[i], "-symbolic", NULL);
				dtk_name_list_add(names, sym, dir_suffix);
				g_free(sym);
			} else {
				dtk_name_list_add(names, raw_names[i], dir_suffix);
			}
		}
		for (int i = 0; raw_names[i]; i++) {
			if (!dtk_icon_name_is_symbolic(raw_names[i]))
				dtk_name_list_add(names, raw_names[i], dir_suffix);
		}
	} else {
		for (int i = 0; raw_names[i]; i++)
			dtk_name_list_add(names, raw_names[i], dir_suffix);
	}
	const char **candidates = g_new0(const char *, names->len + 1);
	for (guint i = 0; i < names->len; i++)
		candidates[i] = g_ptr_array_index(names, i);
	GtkIconPaintable *icon = dtk_real_choose_icon(
		self, candidates, size, scale,
		flags & ~(GTK_ICON_LOOKUP_FORCE_REGULAR | GTK_ICON_LOOKUP_FORCE_SYMBOLIC));
	g_free(candidates);
	g_ptr_array_unref(names);
	g_strfreev(raw_names);

	if (!icon)
		icon = _dtk_icon_paintable_new_builtin_missing(size, scale);
	if (g_hash_table_size(self->icon_cache) >= 128)
		g_hash_table_remove_all(self->icon_cache);
	g_hash_table_insert(self->icon_cache, cache_key, g_object_ref(icon));
	return icon;
}

static int *dtk_sizes_add(int *sizes, int *n, int *cap, int value)
{
	for (int i = 0; i < *n; i++)
		if (sizes[i] == value)
			return sizes;
	if (*n == *cap) {
		*cap = *cap ? *cap * 2 : 8;
		sizes = g_renew(int, sizes, *cap);
	}
	sizes[(*n)++] = value;
	return sizes;
}

int *gtk_icon_theme_get_icon_sizes(GtkIconTheme *self, const char *icon_name)
{
	g_return_val_if_fail(GTK_IS_ICON_THEME(self), NULL);
	if (!icon_name)
		return g_new0(int, 1);
	dtk_theme_ensure_loaded(self);
	int cap = 8, n = 0;
	int *sizes = g_new0(int, cap);
	for (guint t = 0; t < self->themes->len; t++) {
		DtkIconThemeData *theme = g_ptr_array_index(self->themes, t);
		for (guint d = 0; d < theme->dirs->len; d++) {
			DtkIconDir *dir = g_ptr_array_index(theme->dirs, d);
			if (!g_hash_table_contains(dir->icons, icon_name))
				continue;
			int value = dir->meta.type == ICON_DIR_SCALABLE ? -1 : dir->meta.size;
			sizes = dtk_sizes_add(sizes, &n, &cap, value);
		}
	}
	int *result = g_new0(int, n + 1);
	for (int i = 0; i < n; i++)
		result[i] = sizes[i];
	result[n] = 0;
	g_free(sizes);
	return result;
}

/* ------------------------------------------------------------------ */
/* G muted methods                                                     */
/* ------------------------------------------------------------------ */

GQuark gtk_icon_theme_error_quark(void)
{
	return g_quark_from_static_string("gtk-icon-theme-error-quark");
}

GtkIconTheme *gtk_icon_theme_new(void)
{
	return g_object_new(GTK_TYPE_ICON_THEME, NULL);
}

GtkIconTheme *gtk_icon_theme_get_for_display(GdkDisplay *display)
{
	g_return_val_if_fail(GDK_IS_DISPLAY(display), NULL);
	GtkIconTheme *self = g_object_get_data(G_OBJECT(display), "gtk-icon-theme");
	if (!self) {
		self = gtk_icon_theme_new();
		self->is_display_singleton = TRUE;
		self->display = display;
		g_object_add_weak_pointer(G_OBJECT(display), (gpointer *)&self->display);
		g_object_set_data_full(G_OBJECT(display), "gtk-icon-theme", self, g_object_unref);
	}
	return self;
}

GdkDisplay *gtk_icon_theme_get_display(GtkIconTheme *self)
{
	g_return_val_if_fail(GTK_IS_ICON_THEME(self), NULL);
	return self->display;
}

void gtk_icon_theme_set_search_path(GtkIconTheme *self, const char *const *path)
{
	g_return_if_fail(GTK_IS_ICON_THEME(self));
	char **new_path = path ? g_strdupv((char **)(void *)path) : g_new0(char *, 1);
	g_strfreev(self->search_path);
	self->search_path = new_path;
	char *old_theme = self->custom_theme ? NULL : g_strdup(self->current_theme);
	dtk_theme_invalidate(self);
	dtk_theme_update_default_name(self);
	g_object_notify_by_pspec(G_OBJECT(self), theme_props[PROP_SEARCH_PATH]);
	if (old_theme && g_strcmp0(old_theme, self->current_theme) != 0)
		g_object_notify_by_pspec(G_OBJECT(self), theme_props[PROP_THEME_NAME]);
	g_free(old_theme);
	g_signal_emit(self, theme_signals[0], 0);
}

char **gtk_icon_theme_get_search_path(GtkIconTheme *self)
{
	g_return_val_if_fail(GTK_IS_ICON_THEME(self), NULL);
	return self->search_path ? g_strdupv(self->search_path) : NULL;
}

void gtk_icon_theme_add_search_path(GtkIconTheme *self, const char *path)
{
	g_return_if_fail(GTK_IS_ICON_THEME(self));
	g_return_if_fail(path != NULL);
	guint len = self->search_path ? g_strv_length(self->search_path) : 0;
	char **paths = g_new0(char *, len + 2);
	for (guint i = 0; i < len; i++)
		paths[i] = self->search_path[i];
	paths[len] = (char *)path;
	gtk_icon_theme_set_search_path(self, (const char *const *)paths);
	g_free(paths);
}

void gtk_icon_theme_set_resource_path(GtkIconTheme *self, const char *const *path)
{
	g_return_if_fail(GTK_IS_ICON_THEME(self));
	char **new_path = path ? g_strdupv((char **)(void *)path) : g_new0(char *, 1);
	g_strfreev(self->resource_path);
	self->resource_path = new_path;
	dtk_theme_invalidate(self);
	g_object_notify_by_pspec(G_OBJECT(self), theme_props[PROP_RESOURCE_PATH]);
	g_signal_emit(self, theme_signals[0], 0);
}

char **gtk_icon_theme_get_resource_path(GtkIconTheme *self)
{
	g_return_val_if_fail(GTK_IS_ICON_THEME(self), NULL);
	return self->resource_path ? g_strdupv(self->resource_path) : NULL;
}

void gtk_icon_theme_add_resource_path(GtkIconTheme *self, const char *path)
{
	g_return_if_fail(GTK_IS_ICON_THEME(self));
	g_return_if_fail(path != NULL);
	guint len = self->resource_path ? g_strv_length(self->resource_path) : 0;
	char **paths = g_new0(char *, len + 2);
	for (guint i = 0; i < len; i++)
		paths[i] = self->resource_path[i];
	paths[len] = (char *)path;
	gtk_icon_theme_set_resource_path(self, (const char *const *)paths);
	g_free(paths);
}

void gtk_icon_theme_set_theme_name(GtkIconTheme *self, const char *theme_name)
{
	g_return_if_fail(GTK_IS_ICON_THEME(self));
	gboolean changed = FALSE;
	if (theme_name) {
		self->custom_theme = TRUE;
		if (g_strcmp0(self->current_theme, theme_name) != 0) {
			g_free(self->current_theme);
			self->current_theme = g_strdup(theme_name);
			changed = TRUE;
		}
	} else if (self->custom_theme) {
		self->custom_theme = FALSE;
		char *resolved = dtk_resolve_default_theme(self);
		if (g_strcmp0(self->current_theme, resolved) != 0) {
			g_free(self->current_theme);
			self->current_theme = resolved;
			changed = TRUE;
		} else {
			g_free(resolved);
		}
	}
	if (changed)
		dtk_theme_invalidate(self);
	g_object_notify_by_pspec(G_OBJECT(self), theme_props[PROP_THEME_NAME]);
	if (changed)
		g_signal_emit(self, theme_signals[0], 0);
}

char *gtk_icon_theme_get_theme_name(GtkIconTheme *self)
{
	g_return_val_if_fail(GTK_IS_ICON_THEME(self), NULL);
	return g_strdup(self->current_theme);
}

gboolean gtk_icon_theme_has_icon(GtkIconTheme *self, const char *icon_name)
{
	g_return_val_if_fail(GTK_IS_ICON_THEME(self), FALSE);
	g_return_val_if_fail(icon_name != NULL, FALSE);
	dtk_theme_ensure_loaded(self);
	return g_hash_table_contains(self->all_icons, icon_name);
}

gboolean gtk_icon_theme_has_gicon(GtkIconTheme *self, GIcon *gicon)
{
	g_return_val_if_fail(GTK_IS_ICON_THEME(self), FALSE);
	g_return_val_if_fail(G_IS_ICON(gicon), FALSE);
	(void)self;
	/* DTK GIO provides only GFileIcon (non-themed); upstream returns TRUE. */
	return TRUE;
}

char **gtk_icon_theme_get_icon_names(GtkIconTheme *self)
{
	g_return_val_if_fail(GTK_IS_ICON_THEME(self), NULL);
	dtk_theme_ensure_loaded(self);
	guint n = g_hash_table_size(self->all_icons);
	char **names = g_new0(char *, n + 1);
	GHashTableIter iter;
	gpointer key = NULL;
	guint i = 0;
	g_hash_table_iter_init(&iter, self->all_icons);
	while (g_hash_table_iter_next(&iter, &key, NULL)) {
		if (i < n)
			names[i++] = g_strdup(key);
	}
	names[i] = NULL;
	return names;
}

GtkIconPaintable *gtk_icon_theme_lookup_by_gicon(GtkIconTheme *self, GIcon *gicon, int size,
						 int scale, GtkTextDirection direction,
						 GtkIconLookupFlags flags)
{
	g_return_val_if_fail(GTK_IS_ICON_THEME(self), NULL);
	g_return_val_if_fail(G_IS_ICON(gicon), NULL);
	g_return_val_if_fail(size > 0, NULL);
	g_return_val_if_fail(scale > 0, NULL);
	if (G_IS_FILE_ICON(gicon)) {
		GFile *file = g_file_icon_get_file((GFileIcon *)gicon);
		if (!file)
			return _dtk_icon_paintable_new_builtin_missing(size, scale);
		return gtk_icon_paintable_new_for_file(file, size, scale);
	}
	return gtk_icon_theme_lookup_icon(self, "image-missing", NULL, size, scale, direction,
					 flags);
}

/* ------------------------------------------------------------------ */
/* GObject implementation                                              */
/* ------------------------------------------------------------------ */

static void dtk_add_unique_path(const char *base, const char *sub, GPtrArray *paths)
{
	char *path = sub ? g_build_filename(base, sub, NULL) : g_strdup(base);
	for (guint i = 0; i < paths->len; i++) {
		if (strcmp(g_ptr_array_index(paths, i), path) == 0) {
			g_free(path);
			return;
		}
	}
	g_ptr_array_add(paths, path);
}

static char **dtk_default_search_path(void)
{
	GPtrArray *paths = g_ptr_array_new_with_free_func(g_free);
	dtk_add_unique_path(g_get_user_data_dir(), "icons", paths);
	dtk_add_unique_path(g_get_home_dir(), ".icons", paths);
	const char *const *dirs = g_get_system_data_dirs();
	for (int i = 0; dirs && dirs[i]; i++)
		dtk_add_unique_path(dirs[i], "icons", paths);
	for (int i = 0; dirs && dirs[i]; i++)
		dtk_add_unique_path(dirs[i], "pixmaps", paths);
	char **result = g_new0(char *, paths->len + 1);
	for (guint i = 0; i < paths->len; i++)
		result[i] = g_strdup(g_ptr_array_index(paths, i));
	g_ptr_array_unref(paths);
	return result;
}

static void dtk_theme_get_property(GObject *object, guint prop_id, GValue *value,
				   GParamSpec *pspec)
{
	(void)pspec;
	GtkIconTheme *self = GTK_ICON_THEME(object);
	switch (prop_id) {
	case PROP_DISPLAY:
		g_value_set_object(value, self->display);
		break;
	case PROP_ICON_NAMES:
		g_value_take_boxed(value, gtk_icon_theme_get_icon_names(self));
		break;
	case PROP_SEARCH_PATH:
		g_value_set_boxed(value, self->search_path);
		break;
	case PROP_RESOURCE_PATH:
		g_value_set_boxed(value, self->resource_path);
		break;
	case PROP_THEME_NAME:
		g_value_take_string(value, gtk_icon_theme_get_theme_name(self));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void dtk_theme_set_display_internal(GtkIconTheme *self, GdkDisplay *display)
{
	if (self->display == display)
		return;
	if (self->display)
		g_object_remove_weak_pointer(G_OBJECT(self->display),
					     (gpointer *)&self->display);
	self->display = display;
	if (self->display)
		g_object_add_weak_pointer(G_OBJECT(self->display),
					  (gpointer *)&self->display);
}

static void dtk_theme_set_property(GObject *object, guint prop_id, const GValue *value,
				   GParamSpec *pspec)
{
	GtkIconTheme *self = GTK_ICON_THEME(object);
	switch (prop_id) {
	case PROP_DISPLAY:
		dtk_theme_set_display_internal(self, g_value_get_object(value));
		g_object_notify_by_pspec(object, pspec);
		break;
	case PROP_SEARCH_PATH:
		gtk_icon_theme_set_search_path(self, g_value_get_boxed(value));
		break;
	case PROP_RESOURCE_PATH:
		gtk_icon_theme_set_resource_path(self, g_value_get_boxed(value));
		break;
	case PROP_THEME_NAME:
		gtk_icon_theme_set_theme_name(self, g_value_get_string(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void dtk_theme_finalize(GObject *object)
{
	GtkIconTheme *self = GTK_ICON_THEME(object);
	if (self->display) {
		g_object_remove_weak_pointer(G_OBJECT(self->display),
					     (gpointer *)&self->display);
		self->display = NULL;
	}
	g_strfreev(self->search_path);
	g_strfreev(self->resource_path);
	g_free(self->current_theme);
	dtk_theme_invalidate(self);
	if (self->icon_cache)
		g_hash_table_destroy(self->icon_cache);
	G_OBJECT_CLASS(gtk_icon_theme_parent_class)->finalize(object);
}

static void gtk_icon_theme_class_init(GtkIconThemeClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = dtk_theme_get_property;
	object_class->set_property = dtk_theme_set_property;
	object_class->finalize = dtk_theme_finalize;
	theme_signals[0] = g_signal_new("changed", G_TYPE_FROM_CLASS(klass),
					G_SIGNAL_RUN_LAST,
					(guint)G_STRUCT_OFFSET(GtkIconThemeClass, changed),
					NULL, NULL, NULL, G_TYPE_NONE, 0);

	theme_props[PROP_DISPLAY] =
		g_param_spec_object("display", "Display", "The display of the icon theme",
				    GDK_TYPE_DISPLAY,
				    G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY |
				    G_PARAM_STATIC_NAME);
	theme_props[PROP_ICON_NAMES] =
		g_param_spec_boxed("icon-names", "Icon names", "The icon names in the theme",
				   G_TYPE_STRV, G_PARAM_READABLE | G_PARAM_STATIC_NAME);
	theme_props[PROP_SEARCH_PATH] =
		g_param_spec_boxed("search-path", "Search path", "The search path for icons",
				   G_TYPE_STRV,
				   G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY |
				   G_PARAM_STATIC_NAME);
	theme_props[PROP_RESOURCE_PATH] =
		g_param_spec_boxed("resource-path", "Resource path", "The resource path for icons",
				   G_TYPE_STRV,
				   G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY |
				   G_PARAM_STATIC_NAME);
	theme_props[PROP_THEME_NAME] =
		g_param_spec_string("theme-name", "Theme name", "The icon theme name", NULL,
				    G_PARAM_READWRITE | G_PARAM_EXPLICIT_NOTIFY |
				    G_PARAM_STATIC_NAME);
	g_object_class_install_properties(object_class, N_PROPS, theme_props);
}

static void gtk_icon_theme_init(GtkIconTheme *self)
{
	self->search_path = dtk_default_search_path();
	self->resource_path = g_new0(char *, 2);
	self->resource_path[0] = g_strdup("/org/gtk/libgtk/icons/");
	self->icon_cache = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_object_unref);
	self->current_theme = dtk_resolve_default_theme(self);
}
