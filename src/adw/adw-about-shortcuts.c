/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * AdwAboutDialog, AdwAboutWindow, AdwShortcutsItem, AdwShortcutsSection,
 * AdwShortcutsDialog.
 */
#include "adw-private.h"

#include <stdarg.h>
#include <string.h>

/* ================================================================== */
/* Shared About model                                                 */
/* ================================================================== */

typedef struct {
	char *title;
	char *url;
} AboutLink;

typedef struct {
	char *name;
	char **people;
} AboutSection;

typedef struct {
	char *title;
	char *copyright;
	GtkLicense license_type;
	char *license;
} AboutLegal;

typedef struct {
	char *appid;
	char *name;
	char *summary;
} AboutOtherApp;

typedef struct {
	GObject *owner;
	GtkWidget *root;
	GtkWidget *nav_view;
	char *appdata_path;
	char *application_name;
	char *application_icon;
	char *developer_name;
	char *version;
	char *release_notes_version;
	char *release_notes;
	char *comments;
	char *website;
	char *support_url;
	char *issue_url;
	char *debug_info;
	char *debug_info_filename;
	char *translator_credits;
	char *copyright;
	char *license;
	char *other_apps_title;
	char **developers;
	char **designers;
	char **artists;
	char **documenters;
	GtkLicense license_type;
	GPtrArray *links;
	GPtrArray *credit_sections;
	GPtrArray *ack_sections;
	GPtrArray *legal_sections;
	GPtrArray *other_apps;
} AboutModel;

typedef struct {
	AboutModel model;
} AdwAboutDialogPrivate;

typedef struct {
	AboutModel model;
} AdwAboutWindowPrivate;

static void about_model_rebuild(AboutModel *m);

static char **about_strv_dup(const char *const *strv)
{
	if (!strv)
		return NULL;
	guint n = 0;
	while (strv[n])
		n++;
	char **out = g_new0(char *, n + 1);
	for (guint i = 0; i < n; i++)
		out[i] = g_strdup(strv[i]);
	return out;
}

static char **about_strv_copy_or_null(const char *const *strv)
{
	return about_strv_dup(strv);
}

static void about_strv_free(char **strv)
{
	if (!strv)
		return;
	for (guint i = 0; strv[i]; i++)
		g_free(strv[i]);
	g_free(strv);
}

static void about_link_free(gpointer p)
{
	AboutLink *l = p;
	g_free(l->title);
	g_free(l->url);
	g_free(l);
}
static void about_section_free(gpointer p)
{
	AboutSection *s = p;
	g_free(s->name);
	about_strv_free(s->people);
	g_free(s);
}
static void about_legal_free(gpointer p)
{
	AboutLegal *l = p;
	g_free(l->title);
	g_free(l->copyright);
	g_free(l->license);
	g_free(l);
}
static void about_other_app_free(gpointer p)
{
	AboutOtherApp *a = p;
	g_free(a->appid);
	g_free(a->name);
	g_free(a->summary);
	g_free(a);
}

static void about_model_init(AboutModel *m, GObject *owner, gboolean is_dialog)
{
	memset(m, 0, sizeof(*m));
	m->owner = owner;
	m->application_name = g_strdup("");
	m->application_icon = g_strdup("");
	m->developer_name = g_strdup("");
	m->version = g_strdup("");
	m->release_notes_version = g_strdup("");
	m->release_notes = g_strdup("");
	m->comments = g_strdup("");
	m->website = g_strdup("");
	m->support_url = g_strdup("");
	m->issue_url = g_strdup("");
	m->debug_info = g_strdup("");
	m->debug_info_filename = g_strdup("");
	m->translator_credits = g_strdup("");
	m->copyright = g_strdup("");
	m->license = g_strdup("");
	m->other_apps_title = g_strdup("");
	m->license_type = GTK_LICENSE_UNKNOWN;
	m->links = g_ptr_array_new_with_free_func(about_link_free);
	m->credit_sections = g_ptr_array_new_with_free_func(about_section_free);
	m->ack_sections = g_ptr_array_new_with_free_func(about_section_free);
	m->legal_sections = g_ptr_array_new_with_free_func(about_legal_free);
	m->other_apps = g_ptr_array_new_with_free_func(about_other_app_free);

	m->root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(m->root, "about");
	if (!is_dialog)
		gtk_widget_add_css_class(m->root, "about-window");
	gtk_widget_set_hexpand(m->root, TRUE);
	gtk_widget_set_vexpand(m->root, TRUE);
	m->nav_view = NULL;
}

static void about_model_dispose(AboutModel *m)
{
	g_clear_pointer(&m->appdata_path, g_free);
	g_clear_pointer(&m->application_name, g_free);
	g_clear_pointer(&m->application_icon, g_free);
	g_clear_pointer(&m->developer_name, g_free);
	g_clear_pointer(&m->version, g_free);
	g_clear_pointer(&m->release_notes_version, g_free);
	g_clear_pointer(&m->release_notes, g_free);
	g_clear_pointer(&m->comments, g_free);
	g_clear_pointer(&m->website, g_free);
	g_clear_pointer(&m->support_url, g_free);
	g_clear_pointer(&m->issue_url, g_free);
	g_clear_pointer(&m->debug_info, g_free);
	g_clear_pointer(&m->debug_info_filename, g_free);
	g_clear_pointer(&m->translator_credits, g_free);
	g_clear_pointer(&m->copyright, g_free);
	g_clear_pointer(&m->license, g_free);
	g_clear_pointer(&m->other_apps_title, g_free);
	about_strv_free(m->developers);
	about_strv_free(m->designers);
	about_strv_free(m->artists);
	about_strv_free(m->documenters);
	m->developers = m->designers = m->artists = m->documenters = NULL;
	if (m->links) {
		g_ptr_array_unref(m->links);
		m->links = NULL;
	}
	if (m->credit_sections) {
		g_ptr_array_unref(m->credit_sections);
		m->credit_sections = NULL;
	}
	if (m->ack_sections) {
		g_ptr_array_unref(m->ack_sections);
		m->ack_sections = NULL;
	}
	if (m->legal_sections) {
		g_ptr_array_unref(m->legal_sections);
		m->legal_sections = NULL;
	}
	if (m->other_apps) {
		g_ptr_array_unref(m->other_apps);
		m->other_apps = NULL;
	}
	m->root = NULL;
	m->nav_view = NULL;
}

static void about_notify(AboutModel *m, const char *prop)
{
	if (m->owner && g_object_class_find_property(G_OBJECT_GET_CLASS(m->owner), prop))
		g_object_notify(m->owner, prop);
}

static void about_set_string(AboutModel *m, char **field, const char *prop,
			     const char *value)
{
	if (!value)
		value = "";
	if (g_strcmp0(*field, value) == 0)
		return;
	g_free(*field);
	*field = g_strdup(value);
	about_notify(m, prop);
}

static gboolean about_activate_link(AboutModel *m, const char *uri)
{
	if (!m->owner || !uri)
		return FALSE;
	gboolean handled = FALSE;
	g_signal_emit_by_name(m->owner, "activate-link", uri, &handled);
	if (handled)
		return TRUE;
	GtkWidget *root = m->root;
	GtkRoot *widget_root = root ? gtk_widget_get_root(root) : NULL;
	gtk_show_uri(widget_root && GTK_IS_WINDOW(widget_root) ? GTK_WINDOW(widget_root) : NULL,
		     uri, 0);
	return FALSE;
}

/* ================================================================== */
/* About page builders                                                */
/* ================================================================== */

static GtkWidget *about_page_new(AboutModel *m, const char *title, const char *tag,
				 GtkWidget *content, gboolean show_title)
{
	AdwNavigationView *nav = ADW_NAVIGATION_VIEW(m->nav_view);
	GtkWidget *toolbar = adw_toolbar_view_new();
	gtk_widget_set_hexpand(toolbar, TRUE);
	gtk_widget_set_vexpand(toolbar, TRUE);
	GtkWidget *header = adw_header_bar_new();
	if (!show_title)
		adw_header_bar_set_show_title(ADW_HEADER_BAR(header), FALSE);
	adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(toolbar), header);
	adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(toolbar), content);
	GtkWidget *page = g_object_new(ADW_TYPE_NAVIGATION_PAGE,
				       "title", title ? title : "",
				       "child", toolbar, NULL);
	if (tag)
		adw_navigation_page_set_tag(ADW_NAVIGATION_PAGE(page), tag);
	adw_navigation_view_add(nav, ADW_NAVIGATION_PAGE(page));
	return page;
}

static GtkWidget *about_scrolled_page_start(const char *css_class, GtkWidget **out_box)
{
	GtkWidget *scrolled = gtk_scrolled_window_new();
	gtk_widget_add_css_class(scrolled, css_class);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled),
				       GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_hexpand(scrolled, TRUE);
	gtk_widget_set_vexpand(scrolled, TRUE);
	GtkWidget *clamp = adw_clamp_new();
	adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 400);
	adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp), 400);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 18);
	gtk_widget_set_margin_start(box, 12);
	gtk_widget_set_margin_end(box, 12);
	gtk_widget_set_margin_top(box, 18);
	gtk_widget_set_margin_bottom(box, 18);
	adw_clamp_set_child(ADW_CLAMP(clamp), box);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), clamp);
	if (out_box)
		*out_box = box;
	return scrolled;
}

static GtkWidget *about_label_new(const char *text, const char *css_class,
				  float xalign, gboolean wrap)
{
	GtkWidget *label = dtk_adw_label_new(text ? text : "", css_class);
	gtk_label_set_xalign(GTK_LABEL(label), xalign);
	if (wrap) {
		gtk_label_set_wrap(GTK_LABEL(label), TRUE);
		gtk_label_set_wrap_mode(GTK_LABEL(label), PANGO_WRAP_WORD_CHAR);
		gtk_label_set_justify(GTK_LABEL(label),
				      xalign >= 0.5f ? GTK_JUSTIFY_CENTER :
						       GTK_JUSTIFY_LEFT);
	}
	return label;
}

static GtkWidget *about_suffix_icon(void)
{
	GtkWidget *image = gtk_image_new_from_icon_name("go-next-symbolic");
	gtk_image_set_pixel_size(GTK_IMAGE(image), 16);
	gtk_widget_set_valign(image, GTK_ALIGN_CENTER);
	gtk_widget_set_can_target(image, FALSE);
	gtk_widget_set_accessible_role(image, GTK_ACCESSIBLE_ROLE_PRESENTATION);
	return image;
}

static GtkWidget *about_subpage_row_new(const char *title, const char *tag)
{
	GtkWidget *row = adw_action_row_new();
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), title);
	adw_action_row_add_suffix(ADW_ACTION_ROW(row), about_suffix_icon());
	g_object_set(row, "action-name", "navigation.push", NULL);
	GVariant *target = g_variant_ref_sink(g_variant_new_string(tag));
	g_object_set(row, "action-target", target, NULL);
	g_variant_unref(target);
	return row;
}

static void about_link_row_activated(AdwActionRow *row, gpointer data)
{
	AboutModel *m = data;
	const char *uri = g_object_get_data(G_OBJECT(row), "dtk-about-uri");
	if (uri)
		about_activate_link(m, uri);
}

static GtkWidget *about_link_row_new(AboutModel *m, const char *title, const char *uri)
{
	GtkWidget *row = adw_action_row_new();
	adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), title);
	if (uri)
		g_object_set_data_full(G_OBJECT(row), "dtk-about-uri", g_strdup(uri),
				       g_free);
	adw_action_row_add_suffix(ADW_ACTION_ROW(row), about_suffix_icon());
	g_signal_connect(row, "activated", G_CALLBACK(about_link_row_activated), m);
	return row;
}

static void about_group_add_row(GtkWidget *group, GtkWidget *row, gboolean *any)
{
	adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), row);
	*any = TRUE;
}

static void about_copy_version_clicked(GtkButton *button, gpointer data)
{
	AboutModel *m = data;
	GdkClipboard *clipboard = gtk_widget_get_clipboard(GTK_WIDGET(button));
	if (clipboard && m->version && *m->version)
		gdk_clipboard_set_text(clipboard, m->version);
}

static char *about_release_notes_text(const char *src)
{
	if (!src || !*src)
		return g_strdup("");
	GString *out = g_string_new(NULL);
	for (const char *p = src; *p;) {
		if (g_str_has_prefix(p, "<li>") || g_str_has_prefix(p, "<li ")) {
			if (out->len > 0 && out->str[out->len - 1] != '\n')
				g_string_append_c(out, '\n');
			g_string_append(out, "• ");
			p = strchr(p, '>') ? strchr(p, '>') + 1 : p + strlen(p);
		} else if (g_str_has_prefix(p, "</p>") ||
			   g_str_has_prefix(p, "</li>") ||
			   g_str_has_prefix(p, "</ul>") ||
			   g_str_has_prefix(p, "</ol>")) {
			g_string_append_c(out, '\n');
			p = strchr(p, '>') + 1;
		} else if (*p == '<') {
			const char *end = strchr(p, '>');
			if (!end)
				break;
			p = end + 1;
		} else {
			g_string_append_c(out, *p);
			p++;
		}
	}
	char *text = g_string_free(out, FALSE);
	g_strstrip(text);
	return text;
}

static gboolean about_has_credits(AboutModel *m)
{
	if (m->developers && m->developers[0])
		return TRUE;
	if (m->designers && m->designers[0])
		return TRUE;
	if (m->artists && m->artists[0])
		return TRUE;
	if (m->documenters && m->documenters[0])
		return TRUE;
	if (m->translator_credits && *m->translator_credits &&
	    g_strcmp0(m->translator_credits, "translator-credits") != 0 &&
	    g_strcmp0(m->translator_credits, "translator_credits") != 0)
		return TRUE;
	return m->credit_sections->len > 0;
}

static gboolean about_has_copyright_or_license(AboutModel *m)
{
	if (m->copyright && *m->copyright)
		return TRUE;
	if (m->license && *m->license)
		return TRUE;
	if (m->license_type != GTK_LICENSE_UNKNOWN &&
	    m->license_type != GTK_LICENSE_CUSTOM)
		return TRUE;
	return m->legal_sections->len > 0;
}

static GtkWidget *about_build_main_page(AboutModel *m)
{
	GtkWidget *scrolled = gtk_scrolled_window_new();
	gtk_widget_add_css_class(scrolled, "main-page");
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled),
				       GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_hexpand(scrolled, TRUE);
	gtk_widget_set_vexpand(scrolled, TRUE);
	GtkWidget *clamp = adw_clamp_new();
	adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 400);
	adw_clamp_set_tightening_threshold(ADW_CLAMP(clamp), 400);
	GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 18);
	gtk_widget_add_css_class(content, "about-main-content");
	gtk_widget_set_margin_start(content, 12);
	gtk_widget_set_margin_end(content, 12);
	gtk_widget_set_margin_top(content, 12);
	gtk_widget_set_margin_bottom(content, 18);
	adw_clamp_set_child(ADW_CLAMP(clamp), content);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), clamp);

	/* App identity block. */
	GtkWidget *header = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	if (m->application_icon && *m->application_icon) {
		GtkWidget *icon = gtk_image_new_from_icon_name(m->application_icon);
		gtk_image_set_pixel_size(GTK_IMAGE(icon), 128);
		gtk_widget_add_css_class(icon, "icon-dropshadow");
		gtk_widget_add_css_class(icon, "about-icon");
		gtk_widget_set_halign(icon, GTK_ALIGN_CENTER);
		gtk_widget_set_accessible_role(icon, GTK_ACCESSIBLE_ROLE_PRESENTATION);
		gtk_box_append(GTK_BOX(header), icon);
	}
	if (m->application_name && *m->application_name) {
		GtkWidget *name = about_label_new(m->application_name, "title-1", 0.5f,
						  TRUE);
		gtk_widget_add_css_class(name, "about-app-name");
		gtk_widget_set_halign(name, GTK_ALIGN_CENTER);
		gtk_box_append(GTK_BOX(header), name);
	}
	if (m->developer_name && *m->developer_name) {
		GtkWidget *dev = about_label_new(m->developer_name, "about-developer",
						 0.5f, TRUE);
		gtk_widget_set_halign(dev, GTK_ALIGN_CENTER);
		gtk_box_append(GTK_BOX(header), dev);
	}
	if (m->version && *m->version) {
		GtkWidget *version = gtk_button_new_with_label(m->version);
		gtk_widget_add_css_class(version, "app-version");
		gtk_widget_set_halign(version, GTK_ALIGN_CENTER);
		gtk_widget_set_tooltip_text(version, "Copy version");
		g_signal_connect(version, "clicked",
				 G_CALLBACK(about_copy_version_clicked), m);
		gtk_box_append(GTK_BOX(header), version);
	}
	gtk_box_append(GTK_BOX(content), header);

	GtkWidget *groups = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
	gboolean has_details = (m->comments && *m->comments) || m->links->len > 0;
	gboolean has_notes = m->release_notes && *m->release_notes;
	gboolean has_website = m->website && *m->website;
	gboolean show_website_main = has_website && !has_details;

	if (has_notes || has_details || show_website_main) {
		GtkWidget *group = adw_preferences_group_new();
		gboolean any = FALSE;
		if (has_notes)
			about_group_add_row(group,
					    about_subpage_row_new("What’s New", "whatsnew"),
					    &any);
		if (has_details)
			about_group_add_row(group,
					    about_subpage_row_new("Details", "details"),
					    &any);
		if (show_website_main)
			about_group_add_row(group,
					    about_link_row_new(m, "Website", m->website),
					    &any);
		if (any)
			gtk_box_append(GTK_BOX(groups), group);
		else {
			g_object_ref_sink(group);
			g_object_unref(group);
		}
	}

	if ((m->support_url && *m->support_url) ||
	    (m->issue_url && *m->issue_url) ||
	    (m->debug_info && *m->debug_info)) {
		GtkWidget *group = adw_preferences_group_new();
		gboolean any = FALSE;
		if (m->support_url && *m->support_url)
			about_group_add_row(group,
					    about_link_row_new(m, "Support",
							       m->support_url),
					    &any);
		if (m->issue_url && *m->issue_url)
			about_group_add_row(group,
					    about_link_row_new(m, "Report an Issue",
							       m->issue_url),
					    &any);
		if (m->debug_info && *m->debug_info)
			about_group_add_row(group,
					    about_subpage_row_new("Troubleshooting",
								  "troubleshooting"),
					    &any);
		if (any)
			gtk_box_append(GTK_BOX(groups), group);
	}

	if (about_has_credits(m) || about_has_copyright_or_license(m) ||
	    m->ack_sections->len > 0) {
		GtkWidget *group = adw_preferences_group_new();
		gboolean any = FALSE;
		if (about_has_credits(m))
			about_group_add_row(group,
					    about_subpage_row_new("Credits", "credits"),
					    &any);
		if (about_has_copyright_or_license(m))
			about_group_add_row(group,
					    about_subpage_row_new("Legal", "legal"),
					    &any);
		if (m->ack_sections->len > 0)
			about_group_add_row(group,
					    about_subpage_row_new("Acknowledgements",
								  "acknowledgements"),
					    &any);
		if (any)
			gtk_box_append(GTK_BOX(groups), group);
	}

	if (m->other_apps->len > 0) {
		GtkWidget *group = adw_preferences_group_new();
		if (m->other_apps_title && *m->other_apps_title) {
			adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(group),
							m->other_apps_title);
		} else if (m->developer_name && *m->developer_name) {
			char *title = g_strdup_printf("Other Apps by %s",
						      m->developer_name);
			adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(group),
							title);
			g_free(title);
		} else {
			adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(group),
							"Other Apps");
		}
		for (guint i = 0; i < m->other_apps->len; i++) {
			AboutOtherApp *app = g_ptr_array_index(m->other_apps, i);
			GtkWidget *row = adw_action_row_new();
			adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row),
						      app->name && *app->name ? app->name :
						      (app->appid ? app->appid : ""));
			if (app->summary && *app->summary)
				adw_action_row_set_subtitle(ADW_ACTION_ROW(row),
							    app->summary);
			adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), row);
		}
		gtk_box_append(GTK_BOX(groups), group);
	}
	gtk_box_append(GTK_BOX(content), groups);

	about_page_new(m, "About", NULL, scrolled, FALSE);
	return scrolled;
}

static GtkWidget *about_build_whatsnew_page(AboutModel *m)
{
	GtkWidget *box = NULL;
	GtkWidget *scrolled = about_scrolled_page_start("subpage", &box);
	const char *ver = (m->release_notes_version && *m->release_notes_version) ?
				  m->release_notes_version :
				  (m->version && *m->version ? m->version : "");
	if (*ver) {
		char *heading = g_strdup_printf("Version %s", ver);
		GtkWidget *label = about_label_new(heading, "heading", 0.0f, TRUE);
		g_free(heading);
		gtk_box_append(GTK_BOX(box), label);
	}
	char *text = about_release_notes_text(m->release_notes);
	GtkWidget *label = about_label_new(text, "body", 0.0f, TRUE);
	gtk_label_set_selectable(GTK_LABEL(label), TRUE);
	g_free(text);
	gtk_box_append(GTK_BOX(box), label);
	about_page_new(m, "What’s New", "whatsnew", scrolled, TRUE);
	return scrolled;
}

static GtkWidget *about_build_details_page(AboutModel *m)
{
	GtkWidget *box = NULL;
	GtkWidget *scrolled = about_scrolled_page_start("subpage", &box);
	if (m->comments && *m->comments) {
		GtkWidget *comments = about_label_new(m->comments, "body", 0.0f, TRUE);
		gtk_label_set_selectable(GTK_LABEL(comments), TRUE);
		gtk_box_append(GTK_BOX(box), comments);
	}
	if ((m->website && *m->website) || m->links->len > 0) {
		GtkWidget *group = adw_preferences_group_new();
		gboolean any = FALSE;
		if (m->website && *m->website)
			about_group_add_row(group,
					    about_link_row_new(m, "Website", m->website),
					    &any);
		for (guint i = 0; i < m->links->len; i++) {
			AboutLink *l = g_ptr_array_index(m->links, i);
			about_group_add_row(group,
					    about_link_row_new(m,
							       l->title && *l->title ?
								       l->title :
								       l->url,
							       l->url),
					    &any);
		}
		if (any)
			gtk_box_append(GTK_BOX(box), group);
	}
	about_page_new(m, "Details", "details", scrolled, TRUE);
	return scrolled;
}

static GtkWidget *about_build_troubleshooting_page(AboutModel *m)
{
	GtkWidget *box = NULL;
	GtkWidget *scrolled = about_scrolled_page_start("subpage", &box);
	GtkWidget *info = about_label_new(
		"To assist in troubleshooting, you can view your debugging information. "
		"Providing this information to the application developers can help "
		"diagnose any problems you encounter when you report an issue.",
		"body", 0.0f, TRUE);
	gtk_box_append(GTK_BOX(box), info);
	GtkWidget *group = adw_preferences_group_new();
	GtkWidget *row = about_subpage_row_new("Debugging Information", "debuginfo");
	adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), row);
	gtk_box_append(GTK_BOX(box), group);
	about_page_new(m, "Troubleshooting", "troubleshooting", scrolled, TRUE);
	return scrolled;
}

static GtkWidget *about_build_debuginfo_page(AboutModel *m)
{
	GtkWidget *box = NULL;
	GtkWidget *scrolled = about_scrolled_page_start("subpage", &box);
	GtkWidget *label = about_label_new(m->debug_info, "monospace", 0.0f, TRUE);
	gtk_widget_add_css_class(label, "body");
	gtk_label_set_selectable(GTK_LABEL(label), TRUE);
	gtk_box_append(GTK_BOX(box), label);
	about_page_new(m, "Debugging Information", "debuginfo", scrolled, TRUE);
	return scrolled;
}

static const char *about_license_name(GtkLicense license_type)
{
	switch (license_type) {
	case GTK_LICENSE_GPL_2_0: return "GNU General Public License v2.0 or later";
	case GTK_LICENSE_GPL_3_0: return "GNU General Public License v3.0 or later";
	case GTK_LICENSE_LGPL_2_1: return "GNU Lesser General Public License v2.1 or later";
	case GTK_LICENSE_LGPL_3_0: return "GNU Lesser General Public License v3.0 or later";
	case GTK_LICENSE_BSD: return "BSD License";
	case GTK_LICENSE_MIT_X11: return "MIT/X11 License";
	case GTK_LICENSE_ARTISTIC: return "Artistic License 2.0";
	case GTK_LICENSE_GPL_2_0_ONLY: return "GNU General Public License v2.0 only";
	case GTK_LICENSE_GPL_3_0_ONLY: return "GNU General Public License v3.0 only";
	case GTK_LICENSE_LGPL_2_1_ONLY: return "GNU Lesser General Public License v2.1 only";
	case GTK_LICENSE_LGPL_3_0_ONLY: return "GNU Lesser General Public License v3.0 only";
	case GTK_LICENSE_AGPL_3_0: return "GNU Affero General Public License v3.0 or later";
	case GTK_LICENSE_AGPL_3_0_ONLY: return "GNU Affero General Public License v3.0 only";
	case GTK_LICENSE_BSD_3: return "BSD 3-Clause License";
	case GTK_LICENSE_APACHE_2_0: return "Apache License 2.0";
	case GTK_LICENSE_MPL_2_0: return "Mozilla Public License 2.0";
	default: return NULL;
	}
}

static gboolean about_append_legal_section(GtkWidget *box, const char *title,
					   const char *copyright,
					   GtkLicense license_type,
					   const char *license,
					   gboolean force_title)
{
	char *license_text = NULL;
	if (license_type == GTK_LICENSE_CUSTOM)
		license_text = g_strdup(license ? license : "");
	else if (license_type != GTK_LICENSE_UNKNOWN) {
		const char *name = about_license_name(license_type);
		license_text = g_strdup(name ? name : "");
	}
	if ((!copyright || !*copyright) && (!license_text || !*license_text) &&
	    !force_title) {
		g_free(license_text);
		return FALSE;
	}
	if (title && *title) {
		GtkWidget *heading = about_label_new(title, "heading", 0.0f, TRUE);
		gtk_box_append(GTK_BOX(box), heading);
	}
	if ((copyright && *copyright) || (license_text && *license_text)) {
		char *text;
		if (copyright && *copyright && license_text && *license_text)
			text = g_strdup_printf("%s\n\n%s", copyright, license_text);
		else
			text = g_strdup(copyright && *copyright ? copyright :
							      license_text);
		GtkWidget *label = about_label_new(text, "body", 0.0f, TRUE);
		gtk_label_set_selectable(GTK_LABEL(label), TRUE);
		g_free(text);
		gtk_box_append(GTK_BOX(box), label);
	}
	g_free(license_text);
	return TRUE;
}

static GtkWidget *about_build_legal_page(AboutModel *m)
{
	GtkWidget *box = NULL;
	GtkWidget *scrolled = about_scrolled_page_start("subpage", &box);
	about_append_legal_section(box,
				   m->legal_sections->len > 0 ? "This Application" : NULL,
				   m->copyright, m->license_type, m->license,
				   m->legal_sections->len > 0);
	for (guint i = 0; i < m->legal_sections->len; i++) {
		AboutLegal *l = g_ptr_array_index(m->legal_sections, i);
		about_append_legal_section(box, l->title, l->copyright,
					   l->license_type, l->license, TRUE);
	}
	about_page_new(m, "Legal", "legal", scrolled, TRUE);
	return scrolled;
}

static gboolean about_add_credit_group(GtkWidget *box, const char *title,
				       const char *const *people)
{
	if (!people || !people[0])
		return FALSE;
	GtkWidget *group = adw_preferences_group_new();
	if (title && *title)
		adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(group), title);
	gboolean any = FALSE;
	for (guint i = 0; people[i]; i++) {
		if (!people[i][0])
			continue;
		GtkWidget *row = adw_action_row_new();
		adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), people[i]);
		adw_preferences_group_add(ADW_PREFERENCES_GROUP(group), row);
		any = TRUE;
	}
	if (!any) {
		g_object_ref_sink(group);
		g_object_unref(group);
		return FALSE;
	}
	gtk_box_append(GTK_BOX(box), group);
	return TRUE;
}

static GtkWidget *about_build_credits_page(AboutModel *m)
{
	GtkWidget *box = NULL;
	GtkWidget *scrolled = about_scrolled_page_start("subpage", &box);
	about_add_credit_group(box, "Code by", (const char *const *)m->developers);
	about_add_credit_group(box, "Design by", (const char *const *)m->designers);
	about_add_credit_group(box, "Artwork by", (const char *const *)m->artists);
	about_add_credit_group(box, "Documentation by",
			       (const char *const *)m->documenters);
	if (m->translator_credits && *m->translator_credits &&
	    g_strcmp0(m->translator_credits, "translator-credits") != 0 &&
	    g_strcmp0(m->translator_credits, "translator_credits") != 0) {
		char **lines = g_strsplit(m->translator_credits, "\n", -1);
		about_add_credit_group(box, "Translated by",
				       (const char *const *)lines);
		g_strfreev(lines);
	}
	for (guint i = 0; i < m->credit_sections->len; i++) {
		AboutSection *s = g_ptr_array_index(m->credit_sections, i);
		about_add_credit_group(box, s->name, (const char *const *)s->people);
	}
	about_page_new(m, "Credits", "credits", scrolled, TRUE);
	return scrolled;
}

static GtkWidget *about_build_ack_page(AboutModel *m)
{
	GtkWidget *box = NULL;
	GtkWidget *scrolled = about_scrolled_page_start("subpage", &box);
	for (guint i = 0; i < m->ack_sections->len; i++) {
		AboutSection *s = g_ptr_array_index(m->ack_sections, i);
		about_add_credit_group(box, s->name, (const char *const *)s->people);
	}
	about_page_new(m, "Acknowledgements", "acknowledgements", scrolled, TRUE);
	return scrolled;
}

static void about_model_rebuild(AboutModel *m)
{
	if (!m->root)
		return;
	GtkWidget *child;
	while ((child = gtk_widget_get_first_child(m->root)))
		gtk_box_remove(GTK_BOX(m->root), child);
	m->nav_view = adw_navigation_view_new();
	gtk_widget_set_hexpand(m->nav_view, TRUE);
	gtk_widget_set_vexpand(m->nav_view, TRUE);
	gtk_box_append(GTK_BOX(m->root), m->nav_view);

	about_build_main_page(m);
	if (m->release_notes && *m->release_notes)
		about_build_whatsnew_page(m);
	if ((m->comments && *m->comments) || m->links->len > 0 ||
	    (m->website && *m->website))
		about_build_details_page(m);
	if (m->debug_info && *m->debug_info)
		about_build_troubleshooting_page(m);
	if (m->debug_info && *m->debug_info)
		about_build_debuginfo_page(m);
	if (about_has_credits(m))
		about_build_credits_page(m);
	if (about_has_copyright_or_license(m))
		about_build_legal_page(m);
	if (m->ack_sections->len > 0)
		about_build_ack_page(m);
	dtk_adw_queue_update(m->root);
}

/* ================================================================== */
/* AdwAboutDialog                                                      */
/* ================================================================== */

struct _AdwAboutDialog {
	AdwDialog parent_instance;
};

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwAboutDialog, adw_about_dialog, ADW_TYPE_DIALOG)

enum {
	ABOUT_PROP_0 = 6800,
	ABOUT_PROP_APPDATA_RESOURCE_PATH,
	ABOUT_PROP_APPLICATION_NAME,
	ABOUT_PROP_APPLICATION_ICON,
	ABOUT_PROP_DEVELOPER_NAME,
	ABOUT_PROP_VERSION,
	ABOUT_PROP_RELEASE_NOTES_VERSION,
	ABOUT_PROP_RELEASE_NOTES,
	ABOUT_PROP_COMMENTS,
	ABOUT_PROP_WEBSITE,
	ABOUT_PROP_SUPPORT_URL,
	ABOUT_PROP_ISSUE_URL,
	ABOUT_PROP_DEBUG_INFO,
	ABOUT_PROP_DEBUG_INFO_FILENAME,
	ABOUT_PROP_DEVELOPERS,
	ABOUT_PROP_DESIGNERS,
	ABOUT_PROP_ARTISTS,
	ABOUT_PROP_DOCUMENTERS,
	ABOUT_PROP_TRANSLATOR_CREDITS,
	ABOUT_PROP_COPYRIGHT,
	ABOUT_PROP_LICENSE_TYPE,
	ABOUT_PROP_LICENSE,
	ABOUT_PROP_OTHER_APPS_TITLE,
	N_ABOUT_PROPS
};
static GParamSpec *about_props[N_ABOUT_PROPS];

static AdwAboutDialogPrivate *abd_priv(AdwAboutDialog *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_ABOUT_DIALOG);
}

static void about_bind_common_props(GObjectClass *object_class, GParamSpec **props,
				    gboolean dialog)
{
	props[ABOUT_PROP_APPLICATION_NAME] = g_param_spec_string(
		"application-name", "Application name", "Application name", "",
		G_PARAM_READWRITE);
	props[ABOUT_PROP_APPLICATION_ICON] = g_param_spec_string(
		"application-icon", "Application icon", "Application icon", "",
		G_PARAM_READWRITE);
	props[ABOUT_PROP_DEVELOPER_NAME] = g_param_spec_string(
		"developer-name", "Developer name", "Developer name", "",
		G_PARAM_READWRITE);
	props[ABOUT_PROP_VERSION] = g_param_spec_string(
		"version", "Version", "Version", "", G_PARAM_READWRITE);
	props[ABOUT_PROP_RELEASE_NOTES_VERSION] = g_param_spec_string(
		"release-notes-version", "Release notes version",
		"Release notes version", "", G_PARAM_READWRITE);
	props[ABOUT_PROP_RELEASE_NOTES] = g_param_spec_string(
		"release-notes", "Release notes", "Release notes", "",
		G_PARAM_READWRITE);
	props[ABOUT_PROP_COMMENTS] = g_param_spec_string(
		"comments", "Comments", "Comments", "", G_PARAM_READWRITE);
	props[ABOUT_PROP_WEBSITE] = g_param_spec_string(
		"website", "Website", "Website", "", G_PARAM_READWRITE);
	props[ABOUT_PROP_SUPPORT_URL] = g_param_spec_string(
		"support-url", "Support URL", "Support URL", "", G_PARAM_READWRITE);
	props[ABOUT_PROP_ISSUE_URL] = g_param_spec_string(
		"issue-url", "Issue URL", "Issue URL", "", G_PARAM_READWRITE);
	props[ABOUT_PROP_DEBUG_INFO] = g_param_spec_string(
		"debug-info", "Debug info", "Debug info", "", G_PARAM_READWRITE);
	props[ABOUT_PROP_DEBUG_INFO_FILENAME] = g_param_spec_string(
		"debug-info-filename", "Debug info filename", "Debug info filename",
		"", G_PARAM_READWRITE);
	props[ABOUT_PROP_DEVELOPERS] = g_param_spec_boxed(
		"developers", "Developers", "Developers", G_TYPE_STRV,
		G_PARAM_READWRITE);
	props[ABOUT_PROP_DESIGNERS] = g_param_spec_boxed(
		"designers", "Designers", "Designers", G_TYPE_STRV, G_PARAM_READWRITE);
	props[ABOUT_PROP_ARTISTS] = g_param_spec_boxed(
		"artists", "Artists", "Artists", G_TYPE_STRV, G_PARAM_READWRITE);
	props[ABOUT_PROP_DOCUMENTERS] = g_param_spec_boxed(
		"documenters", "Documenters", "Documenters", G_TYPE_STRV,
		G_PARAM_READWRITE);
	props[ABOUT_PROP_TRANSLATOR_CREDITS] = g_param_spec_string(
		"translator-credits", "Translator credits", "Translator credits", "",
		G_PARAM_READWRITE);
	props[ABOUT_PROP_COPYRIGHT] = g_param_spec_string(
		"copyright", "Copyright", "Copyright", "", G_PARAM_READWRITE);
	props[ABOUT_PROP_LICENSE_TYPE] = g_param_spec_int(
		"license-type", "License type", "License type", GTK_LICENSE_UNKNOWN,
		GTK_LICENSE_MPL_2_0, GTK_LICENSE_UNKNOWN, G_PARAM_READWRITE);
	props[ABOUT_PROP_LICENSE] = g_param_spec_string(
		"license", "License", "License", "", G_PARAM_READWRITE);
	if (dialog) {
		props[ABOUT_PROP_APPDATA_RESOURCE_PATH] = g_param_spec_string(
			"appdata-resource-path", "Appdata resource path",
			"Appdata resource path", NULL, G_PARAM_READABLE);
		props[ABOUT_PROP_OTHER_APPS_TITLE] = g_param_spec_string(
			"other-apps-title", "Other apps title", "Other apps title", "",
			G_PARAM_READWRITE);
	}
	g_object_class_install_properties(object_class,
					  dialog ? N_ABOUT_PROPS : ABOUT_PROP_OTHER_APPS_TITLE,
					  props);
}

static void about_get_common(AboutModel *m, guint prop_id, GValue *value,
			     gboolean dialog)
{
	(void)dialog;
	switch (prop_id) {
	case ABOUT_PROP_APPLICATION_NAME: g_value_set_string(value, m->application_name); break;
	case ABOUT_PROP_APPLICATION_ICON: g_value_set_string(value, m->application_icon); break;
	case ABOUT_PROP_DEVELOPER_NAME: g_value_set_string(value, m->developer_name); break;
	case ABOUT_PROP_VERSION: g_value_set_string(value, m->version); break;
	case ABOUT_PROP_RELEASE_NOTES_VERSION:
		g_value_set_string(value, m->release_notes_version); break;
	case ABOUT_PROP_RELEASE_NOTES: g_value_set_string(value, m->release_notes); break;
	case ABOUT_PROP_COMMENTS: g_value_set_string(value, m->comments); break;
	case ABOUT_PROP_WEBSITE: g_value_set_string(value, m->website); break;
	case ABOUT_PROP_SUPPORT_URL: g_value_set_string(value, m->support_url); break;
	case ABOUT_PROP_ISSUE_URL: g_value_set_string(value, m->issue_url); break;
	case ABOUT_PROP_DEBUG_INFO: g_value_set_string(value, m->debug_info); break;
	case ABOUT_PROP_DEBUG_INFO_FILENAME:
		g_value_set_string(value, m->debug_info_filename); break;
	case ABOUT_PROP_DEVELOPERS: g_value_set_boxed(value, m->developers); break;
	case ABOUT_PROP_DESIGNERS: g_value_set_boxed(value, m->designers); break;
	case ABOUT_PROP_ARTISTS: g_value_set_boxed(value, m->artists); break;
	case ABOUT_PROP_DOCUMENTERS: g_value_set_boxed(value, m->documenters); break;
	case ABOUT_PROP_TRANSLATOR_CREDITS:
		g_value_set_string(value, m->translator_credits); break;
	case ABOUT_PROP_COPYRIGHT: g_value_set_string(value, m->copyright); break;
	case ABOUT_PROP_LICENSE_TYPE: g_value_set_int(value, (int)m->license_type); break;
	case ABOUT_PROP_LICENSE: g_value_set_string(value, m->license); break;
	case ABOUT_PROP_APPDATA_RESOURCE_PATH:
		g_value_set_string(value, m->appdata_path); break;
	case ABOUT_PROP_OTHER_APPS_TITLE:
		g_value_set_string(value, m->other_apps_title); break;
	default: break;
	}
}

static char **about_strv_copy_or_null(const char *const *strv);

static void about_set_common(AboutModel *m, guint prop_id, const GValue *value)
{
	switch (prop_id) {
	case ABOUT_PROP_APPLICATION_NAME:
		about_set_string(m, &m->application_name, "application-name",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_APPLICATION_ICON:
		about_set_string(m, &m->application_icon, "application-icon",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_DEVELOPER_NAME:
		about_set_string(m, &m->developer_name, "developer-name",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_VERSION:
		about_set_string(m, &m->version, "version",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_RELEASE_NOTES_VERSION:
		about_set_string(m, &m->release_notes_version,
				 "release-notes-version", g_value_get_string(value));
		break;
	case ABOUT_PROP_RELEASE_NOTES:
		about_set_string(m, &m->release_notes, "release-notes",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_COMMENTS:
		about_set_string(m, &m->comments, "comments",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_WEBSITE:
		about_set_string(m, &m->website, "website",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_SUPPORT_URL:
		about_set_string(m, &m->support_url, "support-url",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_ISSUE_URL:
		about_set_string(m, &m->issue_url, "issue-url",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_DEBUG_INFO:
		about_set_string(m, &m->debug_info, "debug-info",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_DEBUG_INFO_FILENAME:
		about_set_string(m, &m->debug_info_filename, "debug-info-filename",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_TRANSLATOR_CREDITS:
		about_set_string(m, &m->translator_credits, "translator-credits",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_COPYRIGHT:
		about_set_string(m, &m->copyright, "copyright",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_LICENSE:
		about_set_string(m, &m->license, "license",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_OTHER_APPS_TITLE:
		about_set_string(m, &m->other_apps_title, "other-apps-title",
				 g_value_get_string(value)); break;
	case ABOUT_PROP_LICENSE_TYPE: {
		GtkLicense t = g_value_get_int(value);
		if (m->license_type == t)
			break;
		m->license_type = t;
		about_notify(m, "license-type");
		break;
	}
	case ABOUT_PROP_DEVELOPERS:
	case ABOUT_PROP_DESIGNERS:
	case ABOUT_PROP_ARTISTS:
	case ABOUT_PROP_DOCUMENTERS: {
		const char *prop = prop_id == ABOUT_PROP_DEVELOPERS ? "developers" :
				   prop_id == ABOUT_PROP_DESIGNERS ? "designers" :
				   prop_id == ABOUT_PROP_ARTISTS ? "artists" :
								  "documenters";
		char ***dst = prop_id == ABOUT_PROP_DEVELOPERS ? &m->developers :
			      prop_id == ABOUT_PROP_DESIGNERS ? &m->designers :
			      prop_id == ABOUT_PROP_ARTISTS ? &m->artists :
							     &m->documenters;
		const char *const *src = g_value_get_boxed(value);
		about_strv_free(*dst);
		*dst = about_strv_copy_or_null(src);
		about_notify(m, prop);
		break;
	}
	default: break;
	}
}

/* Helper referenced above (declared after use in C requires prototype). */
static char **about_strv_copy_or_null(const char *const *strv);

static void adw_about_dialog_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	about_get_common(&abd_priv(ADW_ABOUT_DIALOG(object))->model, prop_id, value, TRUE);
}
static void adw_about_dialog_set_property(GObject *object, guint prop_id,
					  const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AboutModel *m = &abd_priv(ADW_ABOUT_DIALOG(object))->model;
	about_set_common(m, prop_id, value);
	about_model_rebuild(m);
}
static void adw_about_dialog_dispose(GObject *object)
{
	AdwAboutDialog *self = ADW_ABOUT_DIALOG(object);
	about_model_dispose(&abd_priv(self)->model);
	G_OBJECT_CLASS(adw_about_dialog_parent_class)->dispose(object);
}
static void adw_about_dialog_class_init(AdwAboutDialogClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_about_dialog_get_property;
	object_class->set_property = adw_about_dialog_set_property;
	object_class->dispose = adw_about_dialog_dispose;
	about_bind_common_props(object_class, about_props, TRUE);
	g_signal_new(
		"activate-link", ADW_TYPE_ABOUT_DIALOG, G_SIGNAL_RUN_LAST, 0, NULL,
		NULL, NULL, G_TYPE_BOOLEAN, 1, G_TYPE_STRING);
}
static void adw_about_dialog_init(AdwAboutDialog *self)
{
	AdwAboutDialogPrivate *priv = abd_priv(self);
	about_model_init(&priv->model, G_OBJECT(self), TRUE);
	adw_dialog_set_child(ADW_DIALOG(self), priv->model.root);
	adw_dialog_set_content_width(ADW_DIALOG(self), 360);
	adw_dialog_set_content_height(ADW_DIALOG(self), 560);
	about_model_rebuild(&priv->model);
}

AdwDialog *adw_about_dialog_new(void)
{
	return ADW_DIALOG(g_object_new(ADW_TYPE_ABOUT_DIALOG, NULL));
}
AdwDialog *adw_about_dialog_new_from_appdata(const char *resource_path,
					     const char *release_notes_version)
{
	AdwAboutDialog *self = g_object_new(ADW_TYPE_ABOUT_DIALOG, NULL);
	AboutModel *m = &abd_priv(self)->model;
	g_free(m->appdata_path);
	m->appdata_path = g_strdup(resource_path);
	if (release_notes_version)
		about_set_string(m, &m->release_notes_version,
				 "release-notes-version", release_notes_version);
	about_model_rebuild(m);
	return ADW_DIALOG(self);
}
const char *adw_about_dialog_get_appdata_resource_path(AdwAboutDialog *self)
{
	g_return_val_if_fail(ADW_IS_ABOUT_DIALOG(self), NULL);
	return abd_priv(self)->model.appdata_path;
}

/* String accessor helper macros */
#define ABOUT_STR_GETTER_DIALOG(field, prop) \
const char *adw_about_dialog_get_##field(AdwAboutDialog *self) \
{ \
	g_return_val_if_fail(ADW_IS_ABOUT_DIALOG(self), NULL); \
	return abd_priv(self)->model.field; \
}
#define ABOUT_STR_SETTER_DIALOG(field, prop) \
void adw_about_dialog_set_##field(AdwAboutDialog *self, const char *value) \
{ \
	g_return_if_fail(ADW_IS_ABOUT_DIALOG(self)); \
	AboutModel *m = &abd_priv(self)->model; \
	about_set_string(m, &m->field, prop, value); \
	about_model_rebuild(m); \
}
#define ABOUT_STR_GETTER_WINDOW(field, prop) \
const char *adw_about_window_get_##field(AdwAboutWindow *self) \
{ \
	g_return_val_if_fail(ADW_IS_ABOUT_WINDOW(self), NULL); \
	return abw_priv(self)->model.field; \
}
#define ABOUT_STR_SETTER_WINDOW(field, prop) \
void adw_about_window_set_##field(AdwAboutWindow *self, const char *value) \
{ \
	g_return_if_fail(ADW_IS_ABOUT_WINDOW(self)); \
	AboutModel *m = &abw_priv(self)->model; \
	about_set_string(m, &m->field, prop, value); \
	about_model_rebuild(m); \
}

ABOUT_STR_GETTER_DIALOG(application_name, "application-name")
ABOUT_STR_SETTER_DIALOG(application_name, "application-name")
ABOUT_STR_GETTER_DIALOG(application_icon, "application-icon")
ABOUT_STR_SETTER_DIALOG(application_icon, "application-icon")
ABOUT_STR_GETTER_DIALOG(developer_name, "developer-name")
ABOUT_STR_SETTER_DIALOG(developer_name, "developer-name")
ABOUT_STR_GETTER_DIALOG(version, "version")
ABOUT_STR_SETTER_DIALOG(version, "version")
ABOUT_STR_GETTER_DIALOG(release_notes_version, "release-notes-version")
ABOUT_STR_SETTER_DIALOG(release_notes_version, "release-notes-version")
ABOUT_STR_GETTER_DIALOG(release_notes, "release-notes")
ABOUT_STR_SETTER_DIALOG(release_notes, "release-notes")
ABOUT_STR_GETTER_DIALOG(comments, "comments")
ABOUT_STR_SETTER_DIALOG(comments, "comments")
ABOUT_STR_GETTER_DIALOG(website, "website")
ABOUT_STR_SETTER_DIALOG(website, "website")
ABOUT_STR_GETTER_DIALOG(support_url, "support-url")
ABOUT_STR_SETTER_DIALOG(support_url, "support-url")
ABOUT_STR_GETTER_DIALOG(issue_url, "issue-url")
ABOUT_STR_SETTER_DIALOG(issue_url, "issue-url")
ABOUT_STR_GETTER_DIALOG(debug_info, "debug-info")
ABOUT_STR_SETTER_DIALOG(debug_info, "debug-info")
ABOUT_STR_GETTER_DIALOG(debug_info_filename, "debug-info-filename")
ABOUT_STR_SETTER_DIALOG(debug_info_filename, "debug-info-filename")
ABOUT_STR_GETTER_DIALOG(translator_credits, "translator-credits")
ABOUT_STR_SETTER_DIALOG(translator_credits, "translator-credits")
ABOUT_STR_GETTER_DIALOG(copyright, "copyright")
ABOUT_STR_SETTER_DIALOG(copyright, "copyright")
ABOUT_STR_GETTER_DIALOG(license, "license")
void adw_about_dialog_set_license(AdwAboutDialog *self, const char *license)
{
	g_return_if_fail(ADW_IS_ABOUT_DIALOG(self));
	AboutModel *m = &abd_priv(self)->model;
	gboolean was_custom = m->license_type == GTK_LICENSE_CUSTOM;
	about_set_string(m, &m->license, "license", license);
	if (license && *license) {
		if (!was_custom) {
			m->license_type = GTK_LICENSE_CUSTOM;
			about_notify(m, "license-type");
		}
	}
	about_model_rebuild(m);
}
const char *adw_about_dialog_get_other_apps_title(AdwAboutDialog *self)
{
	g_return_val_if_fail(ADW_IS_ABOUT_DIALOG(self), NULL);
	return abd_priv(self)->model.other_apps_title;
}
void adw_about_dialog_set_other_apps_title(AdwAboutDialog *self, const char *title)
{
	g_return_if_fail(ADW_IS_ABOUT_DIALOG(self));
	AboutModel *m = &abd_priv(self)->model;
	about_set_string(m, &m->other_apps_title, "other-apps-title", title);
	about_model_rebuild(m);
}

#define ABOUT_STRV_DIALOG(field, prop) \
const char * const *adw_about_dialog_get_##field(AdwAboutDialog *self) \
{ \
	g_return_val_if_fail(ADW_IS_ABOUT_DIALOG(self), NULL); \
	return (const char * const *)abd_priv(self)->model.field; \
} \
void adw_about_dialog_set_##field(AdwAboutDialog *self, const char **value) \
{ \
	g_return_if_fail(ADW_IS_ABOUT_DIALOG(self)); \
	AboutModel *m = &abd_priv(self)->model; \
	about_strv_free(m->field); \
	m->field = about_strv_copy_or_null((const char *const *)value); \
	about_notify(m, prop); \
	about_model_rebuild(m); \
}
ABOUT_STRV_DIALOG(developers, "developers")
ABOUT_STRV_DIALOG(designers, "designers")
ABOUT_STRV_DIALOG(artists, "artists")
ABOUT_STRV_DIALOG(documenters, "documenters")

GtkLicense adw_about_dialog_get_license_type(AdwAboutDialog *self)
{
	g_return_val_if_fail(ADW_IS_ABOUT_DIALOG(self), GTK_LICENSE_UNKNOWN);
	return abd_priv(self)->model.license_type;
}
void adw_about_dialog_set_license_type(AdwAboutDialog *self, GtkLicense license_type)
{
	g_return_if_fail(ADW_IS_ABOUT_DIALOG(self));
	AboutModel *m = &abd_priv(self)->model;
	if (m->license_type == license_type)
		return;
	m->license_type = license_type;
	if (license_type != GTK_LICENSE_CUSTOM && m->license && *m->license)
		about_set_string(m, &m->license, "license", "");
	about_notify(m, "license-type");
	about_model_rebuild(m);
}
void adw_about_dialog_add_link(AdwAboutDialog *self, const char *title, const char *url)
{
	g_return_if_fail(ADW_IS_ABOUT_DIALOG(self));
	AboutModel *m = &abd_priv(self)->model;
	AboutLink *l = g_new0(AboutLink, 1);
	l->title = g_strdup(title);
	l->url = g_strdup(url);
	g_ptr_array_add(m->links, l);
	about_model_rebuild(m);
}
void adw_about_dialog_add_credit_section(AdwAboutDialog *self, const char *name,
					 const char **people)
{
	g_return_if_fail(ADW_IS_ABOUT_DIALOG(self));
	AboutModel *m = &abd_priv(self)->model;
	AboutSection *s = g_new0(AboutSection, 1);
	s->name = g_strdup(name);
	s->people = about_strv_copy_or_null((const char *const *)people);
	g_ptr_array_add(m->credit_sections, s);
	about_model_rebuild(m);
}
void adw_about_dialog_add_acknowledgement_section(AdwAboutDialog *self,
						  const char *name,
						  const char **people)
{
	g_return_if_fail(ADW_IS_ABOUT_DIALOG(self));
	AboutModel *m = &abd_priv(self)->model;
	AboutSection *s = g_new0(AboutSection, 1);
	s->name = g_strdup(name);
	s->people = about_strv_copy_or_null((const char *const *)people);
	g_ptr_array_add(m->ack_sections, s);
	about_model_rebuild(m);
}
void adw_about_dialog_add_legal_section(AdwAboutDialog *self, const char *title,
					const char *copyright, GtkLicense license_type,
					const char *license)
{
	g_return_if_fail(ADW_IS_ABOUT_DIALOG(self));
	AboutModel *m = &abd_priv(self)->model;
	AboutLegal *l = g_new0(AboutLegal, 1);
	l->title = g_strdup(title);
	l->copyright = g_strdup(copyright);
	l->license_type = license_type;
	l->license = g_strdup(license);
	g_ptr_array_add(m->legal_sections, l);
	about_model_rebuild(m);
}
void adw_about_dialog_add_other_app(AdwAboutDialog *self, const char *appid,
				    const char *name, const char *summary)
{
	g_return_if_fail(ADW_IS_ABOUT_DIALOG(self));
	AboutModel *m = &abd_priv(self)->model;
	AboutOtherApp *a = g_new0(AboutOtherApp, 1);
	a->appid = g_strdup(appid);
	a->name = g_strdup(name);
	a->summary = g_strdup(summary);
	g_ptr_array_add(m->other_apps, a);
	about_model_rebuild(m);
}

void adw_show_about_dialog(GtkWidget *parent, const char *first_property_name, ...)
{
	AdwDialog *dialog = adw_about_dialog_new();
	if (first_property_name) {
		va_list ap;
		va_start(ap, first_property_name);
		g_object_set_valist(G_OBJECT(dialog), first_property_name, ap);
		va_end(ap);
	}
	adw_dialog_present(dialog, parent);
}
void adw_show_about_dialog_from_appdata(GtkWidget *parent, const char *resource_path,
					const char *release_notes_version,
					const char *first_property_name, ...)
{
	AdwDialog *dialog = adw_about_dialog_new_from_appdata(resource_path,
							      release_notes_version);
	if (first_property_name) {
		va_list ap;
		va_start(ap, first_property_name);
		g_object_set_valist(G_OBJECT(dialog), first_property_name, ap);
		va_end(ap);
	}
	adw_dialog_present(dialog, parent);
}

/* ================================================================== */
/* AdwAboutWindow                                                      */
/* ================================================================== */

struct _AdwAboutWindow {
	AdwWindow parent_instance;
};

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwAboutWindow, adw_about_window, ADW_TYPE_WINDOW)

static GParamSpec *about_w_props[ABOUT_PROP_OTHER_APPS_TITLE];
static AdwAboutWindowPrivate *abw_priv(AdwAboutWindow *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_ABOUT_WINDOW);
}

static void adw_about_window_get_property(GObject *object, guint prop_id, GValue *value,
					  GParamSpec *pspec)
{
	(void)pspec;
	about_get_common(&abw_priv(ADW_ABOUT_WINDOW(object))->model, prop_id, value,
			 FALSE);
}
static void adw_about_window_set_property(GObject *object, guint prop_id,
					  const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AboutModel *m = &abw_priv(ADW_ABOUT_WINDOW(object))->model;
	about_set_common(m, prop_id, value);
	about_model_rebuild(m);
}
static void adw_about_window_dispose(GObject *object)
{
	AdwAboutWindow *self = ADW_ABOUT_WINDOW(object);
	about_model_dispose(&abw_priv(self)->model);
	G_OBJECT_CLASS(adw_about_window_parent_class)->dispose(object);
}
static void adw_about_window_class_init(AdwAboutWindowClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_about_window_get_property;
	object_class->set_property = adw_about_window_set_property;
	object_class->dispose = adw_about_window_dispose;
	about_bind_common_props(object_class, about_w_props, FALSE);
	g_signal_new(
		"activate-link", ADW_TYPE_ABOUT_WINDOW, G_SIGNAL_RUN_LAST, 0, NULL,
		NULL, NULL, G_TYPE_BOOLEAN, 1, G_TYPE_STRING);
}
static void adw_about_window_init(AdwAboutWindow *self)
{
	AdwAboutWindowPrivate *priv = abw_priv(self);
	about_model_init(&priv->model, G_OBJECT(self), FALSE);
	adw_window_set_content(ADW_WINDOW(self), priv->model.root);
	about_model_rebuild(&priv->model);
}
GtkWidget *adw_about_window_new(void)
{
	AdwAboutWindow *self = g_object_new(ADW_TYPE_ABOUT_WINDOW, NULL);
	g_object_ref_sink(self);
	gtk_window_set_default_size(GTK_WINDOW(self), 360, 560);
	return GTK_WIDGET(self);
}
GtkWidget *adw_about_window_new_from_appdata(const char *resource_path,
					     const char *release_notes_version)
{
	AdwAboutWindow *self = g_object_new(ADW_TYPE_ABOUT_WINDOW, NULL);
	g_object_ref_sink(self);
	AboutModel *m = &abw_priv(self)->model;
	g_free(m->appdata_path);
	m->appdata_path = g_strdup(resource_path);
	if (release_notes_version)
		about_set_string(m, &m->release_notes_version,
				 "release-notes-version", release_notes_version);
	about_model_rebuild(m);
	gtk_window_set_default_size(GTK_WINDOW(self), 360, 560);
	return GTK_WIDGET(self);
}
ABOUT_STR_GETTER_WINDOW(application_name, "application-name")
ABOUT_STR_SETTER_WINDOW(application_name, "application-name")
ABOUT_STR_GETTER_WINDOW(application_icon, "application-icon")
ABOUT_STR_SETTER_WINDOW(application_icon, "application-icon")
ABOUT_STR_GETTER_WINDOW(developer_name, "developer-name")
ABOUT_STR_SETTER_WINDOW(developer_name, "developer-name")
ABOUT_STR_GETTER_WINDOW(version, "version")
ABOUT_STR_SETTER_WINDOW(version, "version")
ABOUT_STR_GETTER_WINDOW(release_notes_version, "release-notes-version")
ABOUT_STR_SETTER_WINDOW(release_notes_version, "release-notes-version")
ABOUT_STR_GETTER_WINDOW(release_notes, "release-notes")
ABOUT_STR_SETTER_WINDOW(release_notes, "release-notes")
ABOUT_STR_GETTER_WINDOW(comments, "comments")
ABOUT_STR_SETTER_WINDOW(comments, "comments")
ABOUT_STR_GETTER_WINDOW(website, "website")
ABOUT_STR_SETTER_WINDOW(website, "website")
ABOUT_STR_GETTER_WINDOW(support_url, "support-url")
ABOUT_STR_SETTER_WINDOW(support_url, "support-url")
ABOUT_STR_GETTER_WINDOW(issue_url, "issue-url")
ABOUT_STR_SETTER_WINDOW(issue_url, "issue-url")
ABOUT_STR_GETTER_WINDOW(debug_info, "debug-info")
ABOUT_STR_SETTER_WINDOW(debug_info, "debug-info")
ABOUT_STR_GETTER_WINDOW(debug_info_filename, "debug-info-filename")
ABOUT_STR_SETTER_WINDOW(debug_info_filename, "debug-info-filename")
ABOUT_STR_GETTER_WINDOW(translator_credits, "translator-credits")
ABOUT_STR_SETTER_WINDOW(translator_credits, "translator-credits")
ABOUT_STR_GETTER_WINDOW(copyright, "copyright")
ABOUT_STR_SETTER_WINDOW(copyright, "copyright")
ABOUT_STR_GETTER_WINDOW(license, "license")
void adw_about_window_set_license(AdwAboutWindow *self, const char *license)
{
	g_return_if_fail(ADW_IS_ABOUT_WINDOW(self));
	AboutModel *m = &abw_priv(self)->model;
	gboolean was_custom = m->license_type == GTK_LICENSE_CUSTOM;
	about_set_string(m, &m->license, "license", license);
	if (license && *license) {
		if (!was_custom) {
			m->license_type = GTK_LICENSE_CUSTOM;
			about_notify(m, "license-type");
		}
	}
	about_model_rebuild(m);
}
#define ABOUT_STRV_WINDOW(field, prop) \
const char * const *adw_about_window_get_##field(AdwAboutWindow *self) \
{ \
	g_return_val_if_fail(ADW_IS_ABOUT_WINDOW(self), NULL); \
	return (const char * const *)abw_priv(self)->model.field; \
} \
void adw_about_window_set_##field(AdwAboutWindow *self, const char **value) \
{ \
	g_return_if_fail(ADW_IS_ABOUT_WINDOW(self)); \
	AboutModel *m = &abw_priv(self)->model; \
	about_strv_free(m->field); \
	m->field = about_strv_copy_or_null((const char *const *)value); \
	about_notify(m, prop); \
	about_model_rebuild(m); \
}
ABOUT_STRV_WINDOW(developers, "developers")
ABOUT_STRV_WINDOW(designers, "designers")
ABOUT_STRV_WINDOW(artists, "artists")
ABOUT_STRV_WINDOW(documenters, "documenters")
GtkLicense adw_about_window_get_license_type(AdwAboutWindow *self)
{
	g_return_val_if_fail(ADW_IS_ABOUT_WINDOW(self), GTK_LICENSE_UNKNOWN);
	return abw_priv(self)->model.license_type;
}
void adw_about_window_set_license_type(AdwAboutWindow *self, GtkLicense license_type)
{
	g_return_if_fail(ADW_IS_ABOUT_WINDOW(self));
	AboutModel *m = &abw_priv(self)->model;
	if (m->license_type == license_type)
		return;
	m->license_type = license_type;
	if (license_type != GTK_LICENSE_CUSTOM && m->license && *m->license)
		about_set_string(m, &m->license, "license", "");
	about_notify(m, "license-type");
	about_model_rebuild(m);
}
void adw_about_window_add_link(AdwAboutWindow *self, const char *title, const char *url)
{
	g_return_if_fail(ADW_IS_ABOUT_WINDOW(self));
	AboutModel *m = &abw_priv(self)->model;
	AboutLink *l = g_new0(AboutLink, 1);
	l->title = g_strdup(title);
	l->url = g_strdup(url);
	g_ptr_array_add(m->links, l);
	about_model_rebuild(m);
}
void adw_about_window_add_credit_section(AdwAboutWindow *self, const char *name,
					 const char **people)
{
	g_return_if_fail(ADW_IS_ABOUT_WINDOW(self));
	AboutModel *m = &abw_priv(self)->model;
	AboutSection *s = g_new0(AboutSection, 1);
	s->name = g_strdup(name);
	s->people = about_strv_copy_or_null((const char *const *)people);
	g_ptr_array_add(m->credit_sections, s);
	about_model_rebuild(m);
}
void adw_about_window_add_acknowledgement_section(AdwAboutWindow *self,
						  const char *name,
						  const char **people)
{
	g_return_if_fail(ADW_IS_ABOUT_WINDOW(self));
	AboutModel *m = &abw_priv(self)->model;
	AboutSection *s = g_new0(AboutSection, 1);
	s->name = g_strdup(name);
	s->people = about_strv_copy_or_null((const char *const *)people);
	g_ptr_array_add(m->ack_sections, s);
	about_model_rebuild(m);
}
void adw_about_window_add_legal_section(AdwAboutWindow *self, const char *title,
					const char *copyright, GtkLicense license_type,
					const char *license)
{
	g_return_if_fail(ADW_IS_ABOUT_WINDOW(self));
	AboutModel *m = &abw_priv(self)->model;
	AboutLegal *l = g_new0(AboutLegal, 1);
	l->title = g_strdup(title);
	l->copyright = g_strdup(copyright);
	l->license_type = license_type;
	l->license = g_strdup(license);
	g_ptr_array_add(m->legal_sections, l);
	about_model_rebuild(m);
}
void adw_show_about_window(GtkWindow *parent, const char *first_property_name, ...)
{
	GtkWidget *window = adw_about_window_new();
	if (first_property_name) {
		va_list ap;
		va_start(ap, first_property_name);
		g_object_set_valist(G_OBJECT(window), first_property_name, ap);
		va_end(ap);
	}
	(void)parent;
	gtk_window_present(GTK_WINDOW(window));
}
void adw_show_about_window_from_appdata(GtkWindow *parent, const char *resource_path,
					const char *release_notes_version,
					const char *first_property_name, ...)
{
	GtkWidget *window = adw_about_window_new_from_appdata(resource_path,
							      release_notes_version);
	if (first_property_name) {
		va_list ap;
		va_start(ap, first_property_name);
		g_object_set_valist(G_OBJECT(window), first_property_name, ap);
		va_end(ap);
	}
	(void)parent;
	gtk_window_present(GTK_WINDOW(window));
}

/* Fix forward-declared helper naming. */

/* ================================================================== */
/* AdwShortcutsItem                                                   */
/* ================================================================== */

typedef struct {
	char *title;
	char *subtitle;
	char *accelerator;
	char *action_name;
	GtkTextDirection direction;
} AdwShortcutsItemPrivate;

struct _AdwShortcutsItem {
	GObject parent_instance;
};

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwShortcutsItem, adw_shortcuts_item, G_TYPE_OBJECT)

enum {
	SI_PROP_0 = 7000,
	SI_PROP_TITLE,
	SI_PROP_SUBTITLE,
	SI_PROP_ACCELERATOR,
	SI_PROP_ACTION_NAME,
	SI_PROP_DIRECTION,
	N_SI_PROPS
};
static GParamSpec *si_props[N_SI_PROPS];

static AdwShortcutsItemPrivate *si_priv(AdwShortcutsItem *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_SHORTCUTS_ITEM);
}

static void si_set_str(AdwShortcutsItem *self, GParamSpec *pspec, char **field,
		       const char *value)
{
	if (!value)
		value = "";
	if (g_strcmp0(*field, value) == 0)
		return;
	g_free(*field);
	*field = g_strdup(value);
	g_object_notify_by_pspec(G_OBJECT(self), pspec);
}

static void adw_shortcuts_item_get_property(GObject *object, guint prop_id, GValue *value,
					    GParamSpec *pspec)
{
	(void)pspec;
	AdwShortcutsItemPrivate *priv = si_priv(ADW_SHORTCUTS_ITEM(object));
	switch (prop_id) {
	case SI_PROP_TITLE: g_value_set_string(value, priv->title); break;
	case SI_PROP_SUBTITLE: g_value_set_string(value, priv->subtitle); break;
	case SI_PROP_ACCELERATOR: g_value_set_string(value, priv->accelerator); break;
	case SI_PROP_ACTION_NAME: g_value_set_string(value, priv->action_name); break;
	case SI_PROP_DIRECTION: g_value_set_int(value, (int)priv->direction); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}
static void adw_shortcuts_item_set_property(GObject *object, guint prop_id,
					    const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwShortcutsItem *self = ADW_SHORTCUTS_ITEM(object);
	switch (prop_id) {
	case SI_PROP_TITLE: adw_shortcuts_item_set_title(self, g_value_get_string(value)); break;
	case SI_PROP_SUBTITLE:
		adw_shortcuts_item_set_subtitle(self, g_value_get_string(value)); break;
	case SI_PROP_ACCELERATOR:
		adw_shortcuts_item_set_accelerator(self, g_value_get_string(value)); break;
	case SI_PROP_ACTION_NAME:
		adw_shortcuts_item_set_action_name(self, g_value_get_string(value)); break;
	case SI_PROP_DIRECTION:
		adw_shortcuts_item_set_direction(self, g_value_get_int(value)); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}
static void adw_shortcuts_item_dispose(GObject *object)
{
	AdwShortcutsItemPrivate *priv = si_priv(ADW_SHORTCUTS_ITEM(object));
	g_clear_pointer(&priv->title, g_free);
	g_clear_pointer(&priv->subtitle, g_free);
	g_clear_pointer(&priv->accelerator, g_free);
	g_clear_pointer(&priv->action_name, g_free);
	G_OBJECT_CLASS(adw_shortcuts_item_parent_class)->dispose(object);
}
static void adw_shortcuts_item_class_init(AdwShortcutsItemClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_shortcuts_item_get_property;
	object_class->set_property = adw_shortcuts_item_set_property;
	object_class->dispose = adw_shortcuts_item_dispose;
	si_props[SI_PROP_TITLE] = g_param_spec_string(
		"title", "Title", "Title", "", G_PARAM_READWRITE);
	si_props[SI_PROP_SUBTITLE] = g_param_spec_string(
		"subtitle", "Subtitle", "Subtitle", "", G_PARAM_READWRITE);
	si_props[SI_PROP_ACCELERATOR] = g_param_spec_string(
		"accelerator", "Accelerator", "Accelerator", "", G_PARAM_READWRITE);
	si_props[SI_PROP_ACTION_NAME] = g_param_spec_string(
		"action-name", "Action name", "Action name", "", G_PARAM_READWRITE);
	si_props[SI_PROP_DIRECTION] = g_param_spec_int(
		"direction", "Direction", "Direction", GTK_TEXT_DIR_NONE,
		GTK_TEXT_DIR_RTL, GTK_TEXT_DIR_NONE, G_PARAM_READWRITE);
	g_object_class_install_properties(object_class, N_SI_PROPS, si_props);
}
static void adw_shortcuts_item_init(AdwShortcutsItem *self)
{
	AdwShortcutsItemPrivate *priv = si_priv(self);
	priv->title = g_strdup("");
	priv->subtitle = g_strdup("");
	priv->accelerator = g_strdup("");
	priv->action_name = g_strdup("");
	priv->direction = GTK_TEXT_DIR_NONE;
}
AdwShortcutsItem *adw_shortcuts_item_new(const char *title, const char *accelerator)
{
	AdwShortcutsItem *self = g_object_new(ADW_TYPE_SHORTCUTS_ITEM, NULL);
	adw_shortcuts_item_set_title(self, title);
	adw_shortcuts_item_set_accelerator(self, accelerator);
	return self;
}
AdwShortcutsItem *adw_shortcuts_item_new_from_action(const char *title,
						     const char *action_name)
{
	AdwShortcutsItem *self = g_object_new(ADW_TYPE_SHORTCUTS_ITEM, NULL);
	adw_shortcuts_item_set_title(self, title);
	adw_shortcuts_item_set_action_name(self, action_name);
	return self;
}
const char *adw_shortcuts_item_get_title(AdwShortcutsItem *self)
{
	g_return_val_if_fail(ADW_IS_SHORTCUTS_ITEM(self), NULL);
	return si_priv(self)->title;
}
void adw_shortcuts_item_set_title(AdwShortcutsItem *self, const char *title)
{
	g_return_if_fail(ADW_IS_SHORTCUTS_ITEM(self));
	si_set_str(self, si_props[SI_PROP_TITLE], &si_priv(self)->title, title);
}
const char *adw_shortcuts_item_get_subtitle(AdwShortcutsItem *self)
{
	g_return_val_if_fail(ADW_IS_SHORTCUTS_ITEM(self), NULL);
	return si_priv(self)->subtitle;
}
void adw_shortcuts_item_set_subtitle(AdwShortcutsItem *self, const char *subtitle)
{
	g_return_if_fail(ADW_IS_SHORTCUTS_ITEM(self));
	si_set_str(self, si_props[SI_PROP_SUBTITLE], &si_priv(self)->subtitle,
		   subtitle);
}
const char *adw_shortcuts_item_get_accelerator(AdwShortcutsItem *self)
{
	g_return_val_if_fail(ADW_IS_SHORTCUTS_ITEM(self), NULL);
	return si_priv(self)->accelerator;
}
void adw_shortcuts_item_set_accelerator(AdwShortcutsItem *self, const char *accelerator)
{
	g_return_if_fail(ADW_IS_SHORTCUTS_ITEM(self));
	si_set_str(self, si_props[SI_PROP_ACCELERATOR],
		   &si_priv(self)->accelerator, accelerator);
}
const char *adw_shortcuts_item_get_action_name(AdwShortcutsItem *self)
{
	g_return_val_if_fail(ADW_IS_SHORTCUTS_ITEM(self), NULL);
	return si_priv(self)->action_name;
}
void adw_shortcuts_item_set_action_name(AdwShortcutsItem *self, const char *action_name)
{
	g_return_if_fail(ADW_IS_SHORTCUTS_ITEM(self));
	si_set_str(self, si_props[SI_PROP_ACTION_NAME],
		   &si_priv(self)->action_name, action_name);
}
GtkTextDirection adw_shortcuts_item_get_direction(AdwShortcutsItem *self)
{
	g_return_val_if_fail(ADW_IS_SHORTCUTS_ITEM(self), GTK_TEXT_DIR_NONE);
	return si_priv(self)->direction;
}
void adw_shortcuts_item_set_direction(AdwShortcutsItem *self, GtkTextDirection direction)
{
	g_return_if_fail(ADW_IS_SHORTCUTS_ITEM(self));
	AdwShortcutsItemPrivate *priv = si_priv(self);
	if (priv->direction == direction)
		return;
	priv->direction = direction;
	g_object_notify_by_pspec(G_OBJECT(self), si_props[SI_PROP_DIRECTION]);
}

/* ================================================================== */
/* AdwShortcutsSection                                                */
/* ================================================================== */

typedef struct {
	char *title;
	GPtrArray *items; /* AdwShortcutsItem* owned */
} AdwShortcutsSectionPrivate;

struct _AdwShortcutsSection {
	GObject parent_instance;
};

static void adw_shortcuts_section_list_model_init(GListModelInterface *iface);
G_DEFINE_FINAL_TYPE_WITH_CODE(AdwShortcutsSection, adw_shortcuts_section, G_TYPE_OBJECT,
			      G_ADD_PRIVATE(AdwShortcutsSection)
			      G_IMPLEMENT_INTERFACE(G_TYPE_LIST_MODEL,
						    adw_shortcuts_section_list_model_init))

enum {
	SS_PROP_0 = 7200,
	SS_PROP_TITLE,
	SS_PROP_ITEM_TYPE,
	SS_PROP_N_ITEMS,
	N_SS_PROPS
};
static GParamSpec *ss_props[N_SS_PROPS];

static AdwShortcutsSectionPrivate *ss_priv(AdwShortcutsSection *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_SHORTCUTS_SECTION);
}
static GType ss_get_item_type(GListModel *model)
{
	(void)model;
	return ADW_TYPE_SHORTCUTS_ITEM;
}
static guint ss_get_n_items(GListModel *model)
{
	return ss_priv(ADW_SHORTCUTS_SECTION(model))->items->len;
}
static gpointer ss_get_item(GListModel *model, guint position)
{
	AdwShortcutsSectionPrivate *priv = ss_priv(ADW_SHORTCUTS_SECTION(model));
	if (position >= priv->items->len)
		return NULL;
	return g_object_ref(g_ptr_array_index(priv->items, position));
}
static void adw_shortcuts_section_list_model_init(GListModelInterface *iface)
{
	iface->get_item_type = ss_get_item_type;
	iface->get_n_items = ss_get_n_items;
	iface->get_item = ss_get_item;
}
static void adw_shortcuts_section_get_property(GObject *object, guint prop_id,
					       GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwShortcutsSection *self = ADW_SHORTCUTS_SECTION(object);
	switch (prop_id) {
	case SS_PROP_TITLE: g_value_set_string(value, ss_priv(self)->title); break;
	case SS_PROP_ITEM_TYPE: g_value_set_gtype(value, ADW_TYPE_SHORTCUTS_ITEM); break;
	case SS_PROP_N_ITEMS: g_value_set_uint(value, ss_priv(self)->items->len); break;
	default: G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec); break;
	}
}
static void adw_shortcuts_section_set_property(GObject *object, guint prop_id,
					       const GValue *value, GParamSpec *pspec)
{
	(void)pspec;
	AdwShortcutsSection *self = ADW_SHORTCUTS_SECTION(object);
	if (prop_id == SS_PROP_TITLE)
		adw_shortcuts_section_set_title(self, g_value_get_string(value));
	else
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
}
static void adw_shortcuts_section_dispose(GObject *object)
{
	AdwShortcutsSection *self = ADW_SHORTCUTS_SECTION(object);
	AdwShortcutsSectionPrivate *priv = ss_priv(self);
	g_clear_pointer(&priv->title, g_free);
	if (priv->items) {
		g_ptr_array_unref(priv->items);
		priv->items = NULL;
	}
	G_OBJECT_CLASS(adw_shortcuts_section_parent_class)->dispose(object);
}
static void adw_shortcuts_section_class_init(AdwShortcutsSectionClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->get_property = adw_shortcuts_section_get_property;
	object_class->set_property = adw_shortcuts_section_set_property;
	object_class->dispose = adw_shortcuts_section_dispose;
	ss_props[SS_PROP_TITLE] = g_param_spec_string(
		"title", "Title", "Title", NULL, G_PARAM_READWRITE);
	ss_props[SS_PROP_ITEM_TYPE] = g_param_spec_gtype(
		"item-type", "Item type", "Item type", G_TYPE_OBJECT,
		G_PARAM_READABLE);
	ss_props[SS_PROP_N_ITEMS] = g_param_spec_uint(
		"n-items", "N items", "Number of items", 0, G_MAXUINT, 0,
		G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_SS_PROPS, ss_props);
}
static void adw_shortcuts_section_init(AdwShortcutsSection *self)
{
	AdwShortcutsSectionPrivate *priv = ss_priv(self);
	priv->title = NULL;
	priv->items = g_ptr_array_new_with_free_func(g_object_unref);
}
AdwShortcutsSection *adw_shortcuts_section_new(const char *title)
{
	AdwShortcutsSection *self = g_object_new(ADW_TYPE_SHORTCUTS_SECTION, NULL);
	adw_shortcuts_section_set_title(self, title);
	return self;
}
const char *adw_shortcuts_section_get_title(AdwShortcutsSection *self)
{
	g_return_val_if_fail(ADW_IS_SHORTCUTS_SECTION(self), NULL);
	return ss_priv(self)->title;
}
void adw_shortcuts_section_set_title(AdwShortcutsSection *self, const char *title)
{
	g_return_if_fail(ADW_IS_SHORTCUTS_SECTION(self));
	AdwShortcutsSectionPrivate *priv = ss_priv(self);
	if (g_strcmp0(priv->title, title) == 0)
		return;
	g_free(priv->title);
	priv->title = g_strdup(title);
	g_object_notify_by_pspec(G_OBJECT(self), ss_props[SS_PROP_TITLE]);
}
void adw_shortcuts_section_add(AdwShortcutsSection *self, AdwShortcutsItem *item)
{
	g_return_if_fail(ADW_IS_SHORTCUTS_SECTION(self));
	g_return_if_fail(ADW_IS_SHORTCUTS_ITEM(item));
	AdwShortcutsSectionPrivate *priv = ss_priv(self);
	guint pos = priv->items->len;
	g_ptr_array_add(priv->items, item); /* transfer full */
	g_list_model_items_changed(G_LIST_MODEL(self), pos, 0, 1);
	g_object_notify_by_pspec(G_OBJECT(self), ss_props[SS_PROP_N_ITEMS]);
}

/* ================================================================== */
/* AdwShortcutsDialog                                                 */
/* ================================================================== */

typedef struct {
	GtkWidget *root;
	GtkWidget *content;
	GPtrArray *sections; /* AdwShortcutsSection* owned */
} AdwShortcutsDialogPrivate;

struct _AdwShortcutsDialog {
	AdwDialog parent_instance;
};

G_DEFINE_FINAL_TYPE_WITH_PRIVATE(AdwShortcutsDialog, adw_shortcuts_dialog,
				 ADW_TYPE_DIALOG)

static AdwShortcutsDialogPrivate *sd_priv(AdwShortcutsDialog *self)
{
	return g_type_instance_get_private((GTypeInstance *)self,
					   ADW_TYPE_SHORTCUTS_DIALOG);
}

static char *shortcut_accel_for_item(AdwShortcutsItem *item)
{
	const char *accel = adw_shortcuts_item_get_accelerator(item);
	if (accel && *accel)
		return g_strdup(accel);
	const char *action = adw_shortcuts_item_get_action_name(item);
	if (!action || !*action)
		return g_strdup("");
	GApplication *app = g_application_get_default();
	if (!app || !GTK_IS_APPLICATION(app))
		return g_strdup("");
	char **accels = gtk_application_get_accels_for_action(GTK_APPLICATION(app),
							      action);
	if (!accels || !accels[0]) {
		if (accels)
			g_strfreev(accels);
		return g_strdup("");
	}
	char *result = g_strdup(accels[0]);
	g_strfreev(accels);
	return result;
}

static void shortcuts_dialog_rebuild(AdwShortcutsDialog *self)
{
	AdwShortcutsDialogPrivate *priv = sd_priv(self);
	while (gtk_widget_get_first_child(priv->content)) {
		GtkWidget *c = gtk_widget_get_first_child(priv->content);
		gtk_box_remove(GTK_BOX(priv->content), c);
	}
	for (guint s = 0; s < priv->sections->len; s++) {
		AdwShortcutsSection *section = g_ptr_array_index(priv->sections, s);
		const char *title = adw_shortcuts_section_get_title(section);
		if (title && *title) {
			GtkWidget *heading = dtk_adw_label_new(title, "heading");
			gtk_widget_add_css_class(heading, "shortcuts-section-title");
			gtk_label_set_xalign(GTK_LABEL(heading), 0.0f);
			gtk_box_append(GTK_BOX(priv->content), heading);
		}
		guint n = g_list_model_get_n_items(G_LIST_MODEL(section));
		for (guint i = 0; i < n; i++) {
			gpointer item_ptr = g_list_model_get_item(G_LIST_MODEL(section), i);
			if (!item_ptr)
				continue;
			AdwShortcutsItem *item = ADW_SHORTCUTS_ITEM(item_ptr);
			GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
			gtk_widget_add_css_class(row, "shortcut-row");
			GtkWidget *text_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
			gtk_widget_set_hexpand(text_box, TRUE);
			GtkWidget *title_label = dtk_adw_label_new(
				adw_shortcuts_item_get_title(item), "shortcut-title");
			gtk_label_set_xalign(GTK_LABEL(title_label), 0.0f);
			gtk_label_set_ellipsize(GTK_LABEL(title_label),
						PANGO_ELLIPSIZE_END);
			gtk_box_append(GTK_BOX(text_box), title_label);
			const char *subtitle = adw_shortcuts_item_get_subtitle(item);
			if (subtitle && *subtitle) {
				GtkWidget *sl = dtk_adw_label_new(subtitle,
								  "shortcut-subtitle");
				gtk_widget_add_css_class(sl, "dim-label");
				gtk_label_set_xalign(GTK_LABEL(sl), 0.0f);
				gtk_label_set_ellipsize(GTK_LABEL(sl),
							PANGO_ELLIPSIZE_END);
				gtk_box_append(GTK_BOX(text_box), sl);
			}
			gtk_box_append(GTK_BOX(row), text_box);
			char *accel = shortcut_accel_for_item(item);
			if (accel && *accel) {
				GtkWidget *al = dtk_adw_label_new(accel,
								  "shortcut-accelerator");
				gtk_widget_add_css_class(al, "dim-label");
				gtk_label_set_xalign(GTK_LABEL(al), 1.0f);
				gtk_widget_set_valign(al, GTK_ALIGN_CENTER);
				gtk_box_append(GTK_BOX(row), al);
			}
			g_free(accel);
			GtkTextDirection dir = adw_shortcuts_item_get_direction(item);
			if (dir != GTK_TEXT_DIR_NONE)
				gtk_widget_set_direction(row, dir);
			gtk_box_append(GTK_BOX(priv->content), row);
			g_object_unref(item_ptr);
		}
	}
	dtk_adw_queue_update(priv->content);
}

static void shortcuts_dialog_items_changed(AdwShortcutsSection *section,
					   guint position, guint removed, guint added,
					   gpointer data)
{
	(void)section; (void)position; (void)removed; (void)added;
	shortcuts_dialog_rebuild(ADW_SHORTCUTS_DIALOG(data));
}

static void shortcuts_dialog_title_changed(AdwShortcutsSection *section,
					   GParamSpec *pspec, gpointer data)
{
	(void)section; (void)pspec;
	shortcuts_dialog_rebuild(ADW_SHORTCUTS_DIALOG(data));
}

static void shortcuts_dialog_close_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	adw_dialog_force_close(ADW_DIALOG(data));
}

static void adw_shortcuts_dialog_dispose(GObject *object)
{
	AdwShortcutsDialog *self = ADW_SHORTCUTS_DIALOG(object);
	AdwShortcutsDialogPrivate *priv = sd_priv(self);
	if (priv->sections) {
		for (guint i = 0; i < priv->sections->len; i++) {
			AdwShortcutsSection *s = g_ptr_array_index(priv->sections, i);
			g_signal_handlers_disconnect_by_data(s, self);
		}
		g_ptr_array_unref(priv->sections);
		priv->sections = NULL;
	}
	priv->root = NULL;
	priv->content = NULL;
	G_OBJECT_CLASS(adw_shortcuts_dialog_parent_class)->dispose(object);
}
static void adw_shortcuts_dialog_class_init(AdwShortcutsDialogClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	object_class->dispose = adw_shortcuts_dialog_dispose;
}
static void adw_shortcuts_dialog_init(AdwShortcutsDialog *self)
{
	AdwShortcutsDialogPrivate *priv = sd_priv(self);
	priv->sections = g_ptr_array_new_with_free_func(g_object_unref);
	adw_dialog_set_title(ADW_DIALOG(self), "Shortcuts");
	adw_dialog_set_content_width(ADW_DIALOG(self), 480);
	adw_dialog_set_content_height(ADW_DIALOG(self), 600);

	priv->root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(priv->root, "shortcuts-dialog");
	adw_dialog_set_child(ADW_DIALOG(self), priv->root);

	GtkWidget *header = gtk_center_box_new();
	gtk_widget_add_css_class(header, "shortcuts-dialog-header");
	gtk_box_append(GTK_BOX(priv->root), header);
	GtkWidget *title = dtk_adw_label_new("Shortcuts", "title");
	gtk_widget_add_css_class(title, "heading");
	gtk_label_set_xalign(GTK_LABEL(title), 0.5f);
	gtk_label_set_justify(GTK_LABEL(title), GTK_JUSTIFY_CENTER);
	gtk_label_set_ellipsize(GTK_LABEL(title), PANGO_ELLIPSIZE_END);
	gtk_widget_set_halign(title, GTK_ALIGN_CENTER);
	gtk_center_box_set_center_widget(GTK_CENTER_BOX(header), title);
	GtkWidget *close = gtk_button_new_from_icon_name("window-close-symbolic");
	gtk_widget_add_css_class(close, "flat");
	gtk_widget_add_css_class(close, "close-button");
	gtk_widget_add_css_class(close, "dialog-close-button");
	gtk_widget_set_valign(close, GTK_ALIGN_CENTER);
	gtk_widget_set_tooltip_text(close, "Close");
	gtk_widget_set_accessible_role(close, GTK_ACCESSIBLE_ROLE_BUTTON);
	gtk_accessible_update_property(GTK_ACCESSIBLE(close),
				       GTK_ACCESSIBLE_PROPERTY_LABEL, "Close", -1);
	gtk_center_box_set_end_widget(GTK_CENTER_BOX(header), close);
	g_signal_connect(close, "clicked", G_CALLBACK(shortcuts_dialog_close_clicked),
			 self);

	GtkWidget *scrolled = gtk_scrolled_window_new();
	gtk_widget_set_vexpand(scrolled, TRUE);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled),
				       GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_box_append(GTK_BOX(priv->root), scrolled);
	priv->content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	gtk_widget_add_css_class(priv->content, "shortcuts-dialog-content");
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), priv->content);
}

AdwDialog *adw_shortcuts_dialog_new(void)
{
	return ADW_DIALOG(g_object_new(ADW_TYPE_SHORTCUTS_DIALOG, NULL));
}
void adw_shortcuts_dialog_add(AdwShortcutsDialog *self, AdwShortcutsSection *section)
{
	g_return_if_fail(ADW_IS_SHORTCUTS_DIALOG(self));
	g_return_if_fail(ADW_IS_SHORTCUTS_SECTION(section));
	AdwShortcutsDialogPrivate *priv = sd_priv(self);
	g_ptr_array_add(priv->sections, section); /* transfer full */
	g_signal_connect(section, "items-changed",
			 G_CALLBACK(shortcuts_dialog_items_changed), self);
	g_signal_connect(section, "notify::title",
			 G_CALLBACK(shortcuts_dialog_title_changed), self);
	shortcuts_dialog_rebuild(self);
}
