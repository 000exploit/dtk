/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Headless tests for GTK/Adwaita/GDK APIs added for GNOME Console 51.0. */
#include <gtk/gtk.h>
#include <adwaita.h>
#include <gdk/gdkheadless.h>

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond)                                                                           \
	do {                                                                                  \
		if (!(cond)) {                                                                \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);       \
			failures++;                                                           \
		}                                                                             \
	} while (0)

static int watch_notifications;
static int watch_destroyed;
static void expression_notify(gpointer data)
{
	(void)data;
	watch_notifications++;
}
static void expression_user_destroy(gpointer data)
{
	(void)data;
	watch_destroyed++;
}

static void test_expressions_watch(void)
{
	GtkWidget *label = gtk_label_new("before");
	GtkExpression *expr = gtk_property_expression_new(GTK_TYPE_LABEL, NULL, "label");
	CHECK(expr != NULL);
	GValue value = G_VALUE_INIT;
	CHECK(gtk_expression_evaluate(expr, G_OBJECT(label), &value));
	CHECK(G_VALUE_HOLDS_STRING(&value));
	CHECK(g_strcmp0(g_value_get_string(&value), "before") == 0);
	g_value_unset(&value);

	watch_notifications = 0;
	watch_destroyed = 0;
	GtkExpressionWatch *watch = gtk_expression_watch(expr, G_OBJECT(label),
							 expression_notify, NULL,
							 expression_user_destroy);
	CHECK(watch != NULL);
	CHECK(gtk_expression_watch_get_type() == gtk_expression_get_type());
	gtk_label_set_text(GTK_LABEL(label), "after");
	CHECK(watch_notifications >= 1);
	value = (GValue)G_VALUE_INIT;
	CHECK(gtk_expression_watch_evaluate(watch, &value));
	CHECK(g_strcmp0(g_value_get_string(&value), "after") == 0);
	g_value_unset(&value);
	gtk_expression_watch_unwatch(watch);
	CHECK(watch_destroyed == 1);
	int before = watch_notifications;
	gtk_label_set_text(GTK_LABEL(label), "ignored");
	CHECK(watch_notifications == before);
	gtk_expression_watch_unref(watch);

	GtkStringObject *so = gtk_string_object_new("object-expr");
	GtkExpression *constant = gtk_object_expression_new(G_OBJECT(so));
	CHECK(constant != NULL);
	value = (GValue)G_VALUE_INIT;
	CHECK(gtk_expression_evaluate(constant, NULL, &value));
	CHECK(g_value_get_object(&value) == G_OBJECT(so));
	g_value_unset(&value);
	gtk_expression_unref(constant);
	g_object_unref(so);
	gtk_expression_unref(expr);
	g_object_ref_sink(label);
	g_object_unref(label);
}

static void count_notify(GObject *obj, GParamSpec *pspec, gpointer data)
{
	(void)obj; (void)pspec;
	(*(int *)data)++;
}

static void test_searchbar_and_settings(void)
{
	GtkWidget *bar = gtk_search_bar_new();
	CHECK(GTK_IS_SEARCH_BAR(bar));
	CHECK(GTK_IS_WIDGET(bar));
	GtkWidget *child = gtk_entry_new();
	gtk_search_bar_set_child(GTK_SEARCH_BAR(bar), child);
	CHECK(gtk_search_bar_get_child(GTK_SEARCH_BAR(bar)) == child);
	gtk_search_bar_connect_entry(GTK_SEARCH_BAR(bar), GTK_EDITABLE(child));
	CHECK(gtk_search_bar_get_search_mode(GTK_SEARCH_BAR(bar)) == FALSE);
	int notified = 0;
	gulong id = g_signal_connect(bar, "notify::search-mode-enabled",
				     G_CALLBACK(count_notify), &notified);
	gtk_search_bar_set_search_mode(GTK_SEARCH_BAR(bar), TRUE);
	CHECK(gtk_search_bar_get_search_mode(GTK_SEARCH_BAR(bar)) == TRUE);
	CHECK(notified == 1);
	g_signal_handler_disconnect(bar, id);
	CHECK(gtk_search_bar_get_show_close_button(GTK_SEARCH_BAR(bar)) == TRUE);
	gtk_search_bar_set_show_close_button(GTK_SEARCH_BAR(bar), FALSE);
	CHECK(gtk_search_bar_get_show_close_button(GTK_SEARCH_BAR(bar)) == FALSE);
	CHECK(gtk_search_bar_handle_event(GTK_SEARCH_BAR(bar), NULL) == FALSE);
	gtk_search_bar_set_search_mode(GTK_SEARCH_BAR(bar), FALSE);
	g_object_ref_sink(bar);
	g_object_unref(bar);

	GtkSettings *settings = gtk_settings_get_default();
	CHECK(settings != NULL && GTK_IS_SETTINGS(settings));
	char *layout = NULL;
	g_object_get(settings, "gtk-decoration-layout", &layout, NULL);
	CHECK(layout != NULL && strchr(layout, ':') != NULL);
	g_free(layout);
	notified = 0;
	id = g_signal_connect(settings, "notify::gtk-decoration-layout",
			      G_CALLBACK(count_notify), &notified);
	gtk_settings_set_string_property(settings, "gtk-decoration-layout", "close:", "test");
	CHECK(notified == 1);
	g_object_get(settings, "gtk-decoration-layout", &layout, NULL);
	CHECK(g_strcmp0(layout, "close:") == 0);
	g_free(layout);
	g_signal_handler_disconnect(settings, id);
}

static void test_window_and_helpers(void)
{
	GtkWidget *window = gtk_window_new();
	GtkWidget *other = gtk_window_new();
	CHECK(!gtk_window_is_active(GTK_WINDOW(window)));
	gboolean active = TRUE;
	g_object_get(window, "maximized", &active, NULL);
	CHECK(active == FALSE);
	g_object_set(window, "maximized", TRUE, NULL);
	CHECK(gtk_window_is_maximized(GTK_WINDOW(window)));
	g_object_get(window, "maximized", &active, NULL);
	CHECK(active == TRUE);
	g_object_set(window, "maximized", FALSE, NULL);
	CHECK(!gtk_window_is_maximized(GTK_WINDOW(window)));
	g_object_set(window, "fullscreened", TRUE, NULL);
	CHECK(gtk_window_is_fullscreen(GTK_WINDOW(window)));
	g_object_set(window, "fullscreened", FALSE, NULL);
	CHECK(!gtk_window_is_fullscreen(GTK_WINDOW(window)));

	GtkWindowGroup *group = gtk_window_group_new();
	gtk_window_group_add_window(group, GTK_WINDOW(window));
	gtk_window_group_add_window(group, GTK_WINDOW(other));
	gtk_window_group_add_window(group, GTK_WINDOW(window));
	GList *windows = gtk_window_group_list_windows(group);
	CHECK(g_list_length(windows) == 2);
	gtk_window_group_remove_window(group, GTK_WINDOW(window));
	CHECK(g_list_length(gtk_window_group_list_windows(group)) == 1);
	g_object_unref(group);

	GtkWidget *label = gtk_label_new("plain");
	gtk_label_set_markup(GTK_LABEL(label), "<b>bold</b> &amp; <i>italic</i>");
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "bold & italic") == 0);
	g_object_ref_sink(label);
	g_object_unref(label);

	GtkWidget *bin = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	GtkLayoutManager *lm = gtk_bin_layout_new();
	gtk_widget_set_layout_manager(bin, lm);
	CHECK(gtk_widget_get_layout_manager(bin) == lm);
	g_object_unref(lm);
	g_object_ref_sink(bin);
	g_object_unref(bin);

	CHECK(gtk_message_type_get_type() != G_TYPE_INVALID);
	GMountOperation *mount = gtk_mount_operation_new(NULL);
	CHECK(mount != NULL && G_TYPE_CHECK_INSTANCE_TYPE(mount, G_TYPE_MOUNT_OPERATION));
	g_object_unref(mount);
	GdkDisplay *display = gdk_display_get_default();
	CHECK(display != NULL);
	GdkAppLaunchContext *launch = gdk_display_get_app_launch_context(display);
	CHECK(launch != NULL && GDK_IS_APP_LAUNCH_CONTEXT(launch));
	CHECK(GDK_IS_APP_LAUNCH_CONTEXT(launch));
	g_object_unref(launch);

	gtk_window_destroy(GTK_WINDOW(other));
	gtk_window_destroy(GTK_WINDOW(window));
}

static int attached_count, detached_count;
static void on_page_attached(AdwTabView *view, AdwTabPage *page, int pos, gpointer data)
{
	(void)view; (void)page; (void)pos; (void)data;
	attached_count++;
}
static void on_page_detached(AdwTabView *view, AdwTabPage *page, int pos, gpointer data)
{
	(void)view; (void)page; (void)pos; (void)data;
	detached_count++;
}

static void test_adw_tabs(void)
{
	AdwTabView *view = ADW_TAB_VIEW(adw_tab_view_new());
	AdwTabView *other = ADW_TAB_VIEW(adw_tab_view_new());
	CHECK(view != NULL && GTK_IS_WIDGET(view));
	attached_count = detached_count = 0;
	g_signal_connect(view, "page-attached", G_CALLBACK(on_page_attached), NULL);
	g_signal_connect(view, "page-detached", G_CALLBACK(on_page_detached), NULL);
	GtkWidget *w1 = g_object_ref_sink(gtk_label_new("one"));
	GtkWidget *w2 = g_object_ref_sink(gtk_label_new("two"));
	GtkWidget *w3 = g_object_ref_sink(gtk_label_new("three"));
	AdwTabPage *p1 = adw_tab_view_append(view, w1);
	CHECK(p1 != NULL);
	CHECK(adw_tab_page_get_parent(p1) == view);
	CHECK(adw_tab_page_get_child(p1) == w1);
	CHECK(adw_tab_view_get_selected_page(view) == p1);
	CHECK(adw_tab_page_get_selected(p1));
	CHECK(gtk_widget_get_parent(w1) == GTK_WIDGET(view));
	AdwTabPage *p2 = adw_tab_view_prepend(view, w2);
	AdwTabPage *p3 = adw_tab_view_append_pinned(view, w3);
	CHECK(adw_tab_view_get_n_pages(view) == 3);
	CHECK(adw_tab_view_get_n_pinned_pages(view) == 1);
	CHECK(adw_tab_view_get_page_position(view, p2) == 0);
	CHECK(adw_tab_view_get_page(view, w3) == p3);
	CHECK(adw_tab_view_get_nth_page(view, 2) == p3);
	CHECK(adw_tab_page_get_pinned(p3));
	CHECK(attached_count == 3);

	adw_tab_page_set_title(p1, "First");
	adw_tab_page_set_tooltip(p1, "tip");
	adw_tab_page_set_keyword(p1, "kw");
	adw_tab_page_set_loading(p1, TRUE);
	adw_tab_page_set_needs_attention(p1, TRUE);
	adw_tab_page_set_indicator_tooltip(p1, "ind");
	CHECK(g_strcmp0(adw_tab_page_get_title(p1), "First") == 0);
	CHECK(g_strcmp0(adw_tab_page_get_tooltip(p1), "tip") == 0);
	CHECK(g_strcmp0(adw_tab_page_get_keyword(p1), "kw") == 0);
	CHECK(adw_tab_page_get_loading(p1));
	CHECK(adw_tab_page_get_needs_attention(p1));
	CHECK(g_strcmp0(adw_tab_page_get_indicator_tooltip(p1), "ind") == 0);

	adw_tab_view_set_selected_page(view, p2);
	CHECK(adw_tab_view_get_selected_page(view) == p2);
	CHECK(!adw_tab_page_get_selected(p1));
	CHECK(gtk_widget_get_parent(w2) == GTK_WIDGET(view));
	CHECK(gtk_widget_get_parent(w1) == NULL);
	CHECK(adw_tab_view_select_next_page(view));
	CHECK(adw_tab_view_get_selected_page(view) == p1);
	CHECK(adw_tab_view_select_previous_page(view));
	CHECK(adw_tab_view_get_selected_page(view) == p2);

	CHECK(adw_tab_view_reorder_last(view, p2));
	CHECK(adw_tab_view_get_page_position(view, p2) == 2);
	CHECK(adw_tab_view_reorder_first(view, p2));
	CHECK(adw_tab_view_get_page_position(view, p2) == 0);
	CHECK(adw_tab_view_reorder_forward(view, p2));
	CHECK(adw_tab_view_get_page_position(view, p2) == 1);
	CHECK(adw_tab_view_reorder_backward(view, p2));
	CHECK(adw_tab_view_get_page_position(view, p2) == 0);

	adw_tab_view_set_shortcuts(view, ADW_TAB_VIEW_SHORTCUT_CONTROL_TAB);
	adw_tab_view_add_shortcuts(view, ADW_TAB_VIEW_SHORTCUT_CONTROL_SHIFT_TAB);
	CHECK((adw_tab_view_get_shortcuts(view) & ADW_TAB_VIEW_SHORTCUT_CONTROL_TAB) != 0);
	adw_tab_view_remove_shortcuts(view, ADW_TAB_VIEW_SHORTCUT_CONTROL_TAB);
	CHECK((adw_tab_view_get_shortcuts(view) & ADW_TAB_VIEW_SHORTCUT_CONTROL_TAB) == 0);

	AdwTabBar *bar = ADW_TAB_BAR(adw_tab_bar_new());
	adw_tab_bar_set_view(bar, view);
	CHECK(adw_tab_bar_get_view(bar) == view);
	adw_tab_bar_set_expand_tabs(bar, TRUE);
	CHECK(adw_tab_bar_get_expand_tabs(bar));
	adw_tab_bar_set_autohide(bar, TRUE);
	CHECK(adw_tab_bar_get_autohide(bar));
	CHECK(!adw_tab_bar_get_is_overflowing(bar));

	AdwTabOverview *overview = ADW_TAB_OVERVIEW(adw_tab_overview_new());
	GtkWidget *overview_child = g_object_ref_sink(gtk_label_new("content"));
	adw_tab_overview_set_view(overview, view);
	CHECK(adw_tab_overview_get_view(overview) == view);
	adw_tab_overview_set_child(overview, overview_child);
	CHECK(adw_tab_overview_get_child(overview) == overview_child);
	CHECK(gtk_widget_get_parent(overview_child) == GTK_WIDGET(overview));
	adw_tab_overview_set_open(overview, TRUE);
	CHECK(adw_tab_overview_get_open(overview));

	AdwTabButton *button = ADW_TAB_BUTTON(adw_tab_button_new());
	adw_tab_button_set_view(button, view);
	CHECK(adw_tab_button_get_view(button) == view);

	adw_tab_view_transfer_page(view, p2, other, -1);
	CHECK(adw_tab_view_get_n_pages(view) == 2);
	CHECK(adw_tab_view_get_n_pages(other) == 1);
	CHECK(adw_tab_page_get_parent(p2) == other);
	CHECK(adw_tab_view_get_selected_page(other) == p2);

	adw_tab_view_close_page(view, p1);
	CHECK(adw_tab_view_get_n_pages(view) == 1);
	CHECK(detached_count >= 1);
	adw_tab_view_close_other_pages(other, p2);
	CHECK(adw_tab_view_get_n_pages(other) == 1);

	GtkWidget *dummy_window = gtk_window_new();
	gtk_window_destroy(GTK_WINDOW(dummy_window));
	g_object_ref_sink(overview);
	g_object_unref(overview);
	g_object_unref(overview_child);
	g_object_ref_sink(bar);
	g_object_unref(bar);
	g_object_ref_sink(button);
	g_object_unref(button);
	g_object_ref_sink(view);
	g_object_unref(view);
	g_object_ref_sink(other);
	g_object_unref(other);
	g_object_unref(w1);
	g_object_unref(w2);
	g_object_unref(w3);
}


static char *builder_test_wrap(GObject *self, const char *text)
{
	(void)self;
	return g_strdup_printf("[%s]", text ? text : "");
}

static void test_builder_scope_and_expressions(void)
{
	GtkBuilder *builder = gtk_builder_new();
	GtkBuilderScope *scope = gtk_builder_cscope_new();
	CHECK(GTK_IS_BUILDER(builder));
	CHECK(GTK_IS_BUILDER_SCOPE(scope));
	CHECK(GTK_IS_BUILDER_CSCOPE(scope));
	gtk_builder_set_scope(builder, scope);
	CHECK(gtk_builder_get_scope(builder) == scope);
	gtk_builder_cscope_add_callback_symbol(GTK_BUILDER_CSCOPE(scope), "builder_test_wrap",
					       G_CALLBACK(builder_test_wrap));
	CHECK(gtk_builder_cscope_lookup_callback_symbol(GTK_BUILDER_CSCOPE(scope),
							 "builder_test_wrap") != NULL);
	const char *xml =
		"<interface><template class='GtkLabel'>"
		"<binding name='label'>"
		"<closure type='gchararray' function='builder_test_wrap'>"
		"<lookup name='label'>GtkLabel</lookup>"
		"</closure></binding>"
		"</template></interface>";
	GtkWidget *label = gtk_label_new("init");
	g_object_ref_sink(label);
	gtk_builder_set_current_object(builder, G_OBJECT(label));
	GError *error = NULL;
	CHECK(gtk_builder_extend_with_template(builder, G_OBJECT(label), GTK_TYPE_LABEL,
					       xml, -1, &error));
	CHECK(error == NULL);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "[init]") == 0);
	gtk_label_set_text(GTK_LABEL(label), "changed");
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "[changed]") == 0);
	g_object_unref(label);
	g_object_unref(scope);
	g_object_unref(builder);
}

static void test_content_formats(void)
{
	const char *mimes[] = { "text/plain;charset=utf-8", "text/uri-list" };
	GdkContentFormats *formats = gdk_content_formats_new(mimes, 2);
	guint n = 0;
	const char *const *list = gdk_content_formats_get_mime_types(formats, &n);
	CHECK(list != NULL && n == 2);
	CHECK(gdk_content_formats_contain_mime_type(formats, "text/uri-list"));
	CHECK(!gdk_content_formats_contain_mime_type(formats, "image/png"));
	char *text = gdk_content_formats_to_string(formats);
	CHECK(text != NULL && strstr(text, "text/plain") != NULL);
	GdkContentFormats *parsed = gdk_content_formats_parse(text);
	CHECK(parsed != NULL);
	CHECK(gdk_content_formats_contain_mime_type(parsed, "text/uri-list"));
	g_free(text);
	gdk_content_formats_unref(parsed);
	gdk_content_formats_unref(formats);

	GdkContentFormats *str_formats = gdk_content_formats_new_for_gtype(G_TYPE_STRING);
	CHECK(gdk_content_formats_contain_mime_type(str_formats, "text/plain;charset=utf-8"));
	gdk_content_formats_unref(str_formats);

	GFile *file = g_file_new_for_path("/tmp/example");
	GFile *files[] = { file };
	void *file_list = gdk_file_list_new_from_array(files, 1);
	CHECK(file_list != NULL);
	GSList *lst = gdk_file_list_get_files(file_list);
	CHECK(lst != NULL && lst->data == file);
	g_boxed_free(GDK_TYPE_FILE_LIST, file_list);
	g_object_unref(file);

	const char *drop_mimes[] = { "text/uri-list" };
	GdkContentFormats *drop_formats = gdk_content_formats_new(drop_mimes, 1);
	GtkDropTargetAsync *target = gtk_drop_target_async_new(drop_formats, GDK_ACTION_COPY);
	CHECK(target != NULL);
	CHECK(gtk_drop_target_async_get_formats(target) == drop_formats);
	CHECK(gtk_drop_target_async_get_actions(target) == GDK_ACTION_COPY);
	gtk_drop_target_async_set_actions(target, GDK_ACTION_MOVE);
	CHECK(gtk_drop_target_async_get_actions(target) == GDK_ACTION_MOVE);
	gtk_drop_target_async_reject_drop(target, NULL);
	g_object_unref(target);
}

static void hit_counter_inc(gpointer data)
{
	(*(int *)data)++;
}


static void test_g2_console_runtime_fixes(void)
{
	/* GtkApplication:register-session (GNOME Console main.c). */
	GtkApplication *app = gtk_application_new("org.dtk.TestConsoleG2", 0);
	GParamSpec *ps = g_object_class_find_property(G_OBJECT_GET_CLASS(app),
						       "register-session");
	CHECK(ps != NULL);
	g_object_set(app, "register-session", TRUE, NULL);
	gboolean reg = FALSE;
	g_object_get(app, "register-session", &reg, NULL);
	CHECK(reg == TRUE);
	g_object_unref(app);

	/* AdwStyleManager:color-scheme is an enum property. */
	AdwStyleManager *sm = adw_style_manager_get_default();
	ps = g_object_class_find_property(G_OBJECT_GET_CLASS(sm), "color-scheme");
	CHECK(ps != NULL && ps->value_type == ADW_TYPE_COLOR_SCHEME);
	GValue ev = G_VALUE_INIT;
	g_value_init(&ev, ADW_TYPE_COLOR_SCHEME);
	g_value_set_enum(&ev, ADW_COLOR_SCHEME_FORCE_LIGHT);
	g_object_set_property(G_OBJECT(sm), "color-scheme", &ev);
	GValue out = G_VALUE_INIT;
	g_value_init(&out, ADW_TYPE_COLOR_SCHEME);
	g_object_get_property(G_OBJECT(sm), "color-scheme", &out);
	CHECK(g_value_get_enum(&out) == ADW_COLOR_SCHEME_FORCE_LIGHT);
	g_value_unset(&ev);
	g_value_unset(&out);

	/* GdkDropTargetAsync is an event controller. */
	GdkContentFormats *formats = gdk_content_formats_new(NULL, 0);
	GtkDropTargetAsync *dt = gtk_drop_target_async_new(formats, GDK_ACTION_COPY);
	CHECK(GTK_IS_EVENT_CONTROLLER(dt));
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_controller(box, GTK_EVENT_CONTROLLER(g_object_ref(dt)));
	g_object_unref(dt);
	g_object_ref_sink(box);
	g_object_unref(box);

	/* GtkWidget:accessible-role + GtkAccessibleRole enum. */
	GtkWidget *revealer = gtk_revealer_new();
	CHECK(g_object_class_find_property(G_OBJECT_GET_CLASS(revealer),
					   "accessible-role") != NULL);
	CHECK(gtk_widget_get_accessible_role(revealer) == GTK_ACCESSIBLE_ROLE_WIDGET);
	gtk_widget_set_accessible_role(revealer, GTK_ACCESSIBLE_ROLE_STATUS);
	CHECK(gtk_widget_get_accessible_role(revealer) == GTK_ACCESSIBLE_ROLE_STATUS);
	g_clear_object(&revealer);

	/* GtkWindow default-width/height accept unset (-1). */
	GtkWidget *win = gtk_window_new();
	GParamSpecInt *ips = (GParamSpecInt *)g_object_class_find_property(
		G_OBJECT_GET_CLASS(win), "default-width");
	CHECK(ips != NULL && ips->minimum <= -1);
	ips = (GParamSpecInt *)g_object_class_find_property(G_OBJECT_GET_CLASS(win),
							 "default-height");
	CHECK(ips != NULL && ips->minimum <= -1);
	g_object_set(win, "default-width", -1, "default-height", -1, NULL);
	g_object_ref_sink(win);
	g_object_unref(win);

	/* GtkSearchBar hides/shows child and focuses the delegate entry. */
	GtkWidget *swin = gtk_window_new();
	GtkWidget *sbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *bar = gtk_search_bar_new();
	GtkWidget *se = gtk_search_entry_new();
	gtk_search_bar_set_child(GTK_SEARCH_BAR(bar), se);
	gtk_search_bar_connect_entry(GTK_SEARCH_BAR(bar), GTK_EDITABLE(se));
	CHECK(gtk_widget_get_visible(se) == FALSE);
	gtk_box_append(GTK_BOX(sbox), bar);
	gtk_window_set_child(GTK_WINDOW(swin), sbox);
	gtk_window_present(GTK_WINDOW(swin));
	gtk_search_bar_set_search_mode(GTK_SEARCH_BAR(bar), TRUE);
	CHECK(gtk_widget_get_visible(se) == TRUE);
	GtkWidget *focus = gtk_window_get_focus(GTK_WINDOW(swin));
	CHECK(focus != NULL && GTK_IS_ENTRY(focus));
	gtk_search_bar_set_search_mode(GTK_SEARCH_BAR(bar), FALSE);
	CHECK(gtk_widget_get_visible(se) == FALSE);
	gtk_window_destroy(GTK_WINDOW(swin));

	/* GtkShortcutController activates signal() shortcuts. */
	GtkWidget *swin2 = gtk_window_new();
	GtkWidget *se2 = gtk_search_entry_new();
	gtk_window_set_child(GTK_WINDOW(swin2), se2);
	gtk_window_present(GTK_WINDOW(swin2));
	GtkEventController *sc = gtk_shortcut_controller_new();
	GtkShortcutTrigger *tr = gtk_shortcut_trigger_parse_string("Return");
	GtkShortcutAction *act = gtk_shortcut_action_parse_string("signal(next-match)");
	GtkShortcut *shortcut = gtk_shortcut_new(tr, act);
	gtk_shortcut_controller_add_shortcut(GTK_SHORTCUT_CONTROLLER(sc), shortcut);
	g_object_unref(shortcut);
	g_object_unref(tr);
	g_object_unref(act);
	gtk_widget_add_controller(se2, sc);
	int hits = 0;
	g_signal_connect_swapped(se2, "next-match", G_CALLBACK(hit_counter_inc), &hits);
	gtk_widget_grab_focus(se2);
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(swin2));
	gdk_headless_inject_key_full(surface, TRUE, GDK_KEY_Return, 0);
	gdk_headless_inject_key_full(surface, FALSE, GDK_KEY_Return, 0);
	gdk_display_sync(gdk_surface_get_display(surface));
	CHECK(hits == 1);
	gtk_window_destroy(GTK_WINDOW(swin2));

	/* GtkOverlay child Buildable attachment + property. */
	GtkWidget *ov = gtk_overlay_new();
	GtkWidget *main_child = gtk_label_new("main");
	gtk_overlay_set_child(GTK_OVERLAY(ov), main_child);
	CHECK(gtk_overlay_get_child(GTK_OVERLAY(ov)) == main_child);
	g_object_ref_sink(ov);
	g_object_unref(ov);
	const char *xml = "<interface><object class='GtkOverlay' id='ov'>"
		"<child><object class='GtkLabel' id='lbl'>"
		"<property name='label'>inside</property>"
		"</object></child></object></interface>";
	GtkBuilder *b = gtk_builder_new();
	GError *err = NULL;
	CHECK(gtk_builder_add_from_string(b, xml, -1, &err));
	CHECK(err == NULL);
	GtkWidget *bov = GTK_WIDGET(gtk_builder_get_object(b, "ov"));
	GtkWidget *blbl = GTK_WIDGET(gtk_builder_get_object(b, "lbl"));
	CHECK(bov != NULL && GTK_IS_OVERLAY(bov));
	CHECK(gtk_overlay_get_child(GTK_OVERLAY(bov)) == blbl);
	g_object_ref_sink(bov);
	g_object_unref(bov);
	g_object_unref(b);

	/* CSS parser skips unknown at-rule blocks such as @media. */
	GtkCssProvider *css = gtk_css_provider_new();
	const char *css_text =
		"@media (prefers-color-scheme: dark) { :root { --x: 1; } }\n"
		"button { color: red; }";
	CHECK(gtk_css_provider_load_from_string_full(css, css_text, &err));
	CHECK(err == NULL);
	g_object_unref(css);

	/* Expression binding swaps dependencies across intermediate objects. */
	GtkWidget *stack = gtk_stack_new();
	GtkWidget *l1 = gtk_label_new("one");
	GtkWidget *l2 = gtk_label_new("two");
	gtk_stack_add_child(GTK_STACK(stack), l1);
	gtk_stack_add_child(GTK_STACK(stack), l2);
	g_object_ref_sink(stack);
	GtkWidget *target = gtk_label_new("init");
	g_object_ref_sink(target);
	GtkExpression *inner = gtk_property_expression_new(GTK_TYPE_STACK, NULL,
							 "visible-child");
	GtkExpression *outer = gtk_property_expression_new(GTK_TYPE_LABEL, inner, "label");
	GtkExpressionWatch *binding = gtk_expression_bind(outer, target, "label", stack);
	gtk_expression_unref(inner); /* outer took a ref; bind consumes outer */
	CHECK(binding != NULL);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(target)), "one") == 0);
	gtk_stack_set_visible_child(GTK_STACK(stack), l2);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(target)), "two") == 0);
	gtk_label_set_text(GTK_LABEL(l2), "second");
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(target)), "second") == 0);
	gtk_label_set_text(GTK_LABEL(l1), "ignored");
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(target)), "second") == 0);
	(void)binding; /* owned by target binding list */
	g_object_unref(target);
	g_object_unref(stack);
}
int main(void)
{
	if (!gtk_init_check()) {
		fprintf(stderr, "test-console-compat: no display\n");
		return 77;
	}
	test_expressions_watch();
	test_searchbar_and_settings();
	test_window_and_helpers();
	test_adw_tabs();
	test_content_formats();
	test_builder_scope_and_expressions();
	test_g2_console_runtime_fixes();
	if (failures) {
		fprintf(stderr, "test-console-compat: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-console-compat: all checks passed\n");
	return 0;
}
