/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Shared GIO actions/menus compatibility test (DTK and system GIO 2.90):
 * GSimpleAction/GAction interface, GSimpleActionGroup implementing
 * GActionGroup/GActionMap, GActionEntry with parameters/state/change-state,
 * action signals, GMenuModel/GMenu/GMenuItem attributes/targets/links,
 * iterators, items-changed and freeze.
 */
#include <gio/gio.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void *user_data_marker = (void *)0x1234;

static gint quit_activated;
static gint open_activated;
static gchar *last_open_arg;
static gint toggle_changed;
static gint count_changed;

static void entry_quit_activate(GSimpleAction *action, GVariant *parameter, gpointer user_data)
{
	(void)action;
	(void)parameter;
	assert(user_data == user_data_marker);
	quit_activated++;
}

static void entry_open_activate(GSimpleAction *action, GVariant *parameter, gpointer user_data)
{
	(void)action;
	assert(user_data == user_data_marker);
	assert(parameter != NULL);
	const gchar *s = g_variant_get_string(parameter, NULL);
	g_free(last_open_arg);
	last_open_arg = g_strdup(s);
	open_activated++;
}

static void entry_toggle_change(GSimpleAction *action, GVariant *value, gpointer user_data)
{
	(void)user_data;
	toggle_changed++;
	g_simple_action_set_state(action, value);
}

static void entry_count_change(GSimpleAction *action, GVariant *value, gpointer user_data)
{
	(void)user_data;
	count_changed++;
	g_simple_action_set_state(action, value);
}

static const GActionEntry action_entries[] = {
	{ "quit", entry_quit_activate, NULL, NULL, NULL, { 0 } },
	{ "open", entry_open_activate, "s", NULL, NULL, { 0 } },
	{ "toggle", NULL, NULL, "true", entry_toggle_change, { 0 } },
	{ "count", NULL, "i", "5", entry_count_change, { 0 } }
};

static gboolean action_added_seen, action_removed_seen;
static gint enabled_changed_count;
static gint state_changed_count;
static gchar *last_state_changed_name;
static gboolean last_state_changed_bool;

static void on_action_added(GActionGroup *group, const gchar *name, gpointer data)
{
	(void)group;
	(void)data;
	if (strcmp(name, "extra") == 0)
		action_added_seen = TRUE;
	(void)name;
}

static void on_action_removed(GActionGroup *group, const gchar *name, gpointer data)
{
	(void)group;
	(void)data;
	if (strcmp(name, "extra") == 0)
		action_removed_seen = TRUE;
}

static void on_action_enabled(GActionGroup *group, const gchar *name, gboolean enabled,
			      gpointer data)
{
	(void)group;
	(void)data;
	(void)name;
	(void)enabled;
	enabled_changed_count++;
}

static void on_action_state(GActionGroup *group, const gchar *name, GVariant *state,
			    gpointer data)
{
	(void)group;
	(void)data;
	g_free(last_state_changed_name);
	last_state_changed_name = g_strdup(name);
	last_state_changed_bool = state && g_variant_is_of_type(state, G_VARIANT_TYPE_BOOLEAN) ?
					  g_variant_get_boolean(state) : FALSE;
	state_changed_count++;
}

static gint plain_activations;
static gchar *plain_arg;

static void plain_no_param_cb(GSimpleAction *action, GVariant *parameter, gpointer data)
{
	(void)action;
	(void)parameter;
	(*(gint *)data)++;
}

static void plain_activate_cb(GSimpleAction *action, GVariant *parameter, gpointer data)
{
	(void)action;
	(void)data;
	assert(parameter != NULL);
	const gchar *s = g_variant_get_string(parameter, NULL);
	g_free(plain_arg);
	plain_arg = g_strdup(s);
	plain_activations++;
}

static void test_simple_action(void)
{
	GSimpleAction *plain = g_simple_action_new("plain", NULL);
	assert(plain != NULL);
	assert(G_IS_SIMPLE_ACTION(plain));
	assert(G_IS_ACTION(plain));
	assert(strcmp(g_action_get_name(G_ACTION(plain)), "plain") == 0);
	assert(g_action_get_parameter_type(G_ACTION(plain)) == NULL);
	assert(g_action_get_state_type(G_ACTION(plain)) == NULL);
	assert(g_action_get_enabled(G_ACTION(plain)) == TRUE);
	gboolean enabled = FALSE;
	g_object_get(plain, "enabled", &enabled, NULL);
	assert(enabled == TRUE);

	gint activations = 0;
	g_signal_connect(plain, "activate", G_CALLBACK(plain_no_param_cb), &activations);
	g_action_activate(G_ACTION(plain), NULL);
	assert(activations == 1);
	g_simple_action_set_enabled(plain, FALSE);
	assert(g_action_get_enabled(G_ACTION(plain)) == FALSE);
	g_object_get(plain, "enabled", &enabled, NULL);
	assert(enabled == FALSE);
	g_action_activate(G_ACTION(plain), NULL);
	assert(activations == 1);
	g_simple_action_set_enabled(plain, TRUE);
	g_object_unref(plain);

	GSimpleAction *param = g_simple_action_new("open", G_VARIANT_TYPE_STRING);
	assert(param != NULL);
	assert(g_action_get_parameter_type(G_ACTION(param)) != NULL);
	assert(g_variant_type_equal(g_action_get_parameter_type(G_ACTION(param)),
				   G_VARIANT_TYPE_STRING));
	g_signal_connect(param, "activate", G_CALLBACK(plain_activate_cb), NULL);
	GVariant *arg = g_variant_ref_sink(g_variant_new_string("file.txt"));
	g_action_activate(G_ACTION(param), arg);
	assert(plain_activations == 1 && strcmp(plain_arg, "file.txt") == 0);
	g_action_activate(G_ACTION(param), arg);
	assert(plain_activations == 2);
	g_variant_unref(arg);
	g_object_unref(param);

	GSimpleAction *toggle = g_simple_action_new_stateful("toggle", NULL,
							     g_variant_new_boolean(FALSE));
	assert(toggle != NULL);
	const GVariantType *st = g_action_get_state_type(G_ACTION(toggle));
	assert(st != NULL && g_variant_type_equal(st, G_VARIANT_TYPE_BOOLEAN));
	GVariant *state = g_action_get_state(G_ACTION(toggle));
	assert(state != NULL && g_variant_get_boolean(state) == FALSE);
	g_variant_unref(state);
	GVariant *newval = g_variant_ref_sink(g_variant_new_boolean(TRUE));
	g_action_change_state(G_ACTION(toggle), newval);
	state = g_action_get_state(G_ACTION(toggle));
	assert(state != NULL && g_variant_get_boolean(state) == TRUE);
	g_variant_unref(state);
	g_variant_unref(newval);
	g_simple_action_set_state_hint(toggle, g_variant_new_string("hint"));
	GVariant *hint = g_action_get_state_hint(G_ACTION(toggle));
	assert(hint != NULL && strcmp(g_variant_get_string(hint, NULL), "hint") == 0);
	g_variant_unref(hint);
	g_object_unref(toggle);

	/* GAction detailed names */
	assert(g_action_name_is_valid("app.quit"));
	assert(!g_action_name_is_valid(""));
	assert(!g_action_name_is_valid("has space"));
	gchar *name = NULL;
	GVariant *target = NULL;
	GError *error = NULL;
	assert(g_action_parse_detailed_name("app.open::file", &name, &target, &error));
	assert(error == NULL && strcmp(name, "app.open") == 0 && target != NULL);
	assert(g_variant_is_of_type(target, G_VARIANT_TYPE_STRING));
	assert(strcmp(g_variant_get_string(target, NULL), "file") == 0);
	gchar *printed = g_action_print_detailed_name(name, target);
	assert(printed != NULL && strcmp(printed, "app.open::file") == 0);
	g_free(printed);
	g_free(name);
	g_variant_unref(target);
	assert(g_action_parse_detailed_name("app.toggle(true)", &name, &target, &error));
	assert(error == NULL && strcmp(name, "app.toggle") == 0 && target != NULL);
	assert(g_variant_is_of_type(target, G_VARIANT_TYPE_BOOLEAN) &&
	       g_variant_get_boolean(target) == TRUE);
	printed = g_action_print_detailed_name(name, target);
	assert(printed != NULL && strcmp(printed, "app.toggle(true)") == 0);
	g_free(printed);
	g_free(name);
	g_variant_unref(target);
	assert(!g_action_parse_detailed_name("bad name", NULL, NULL, &error));
	assert(error != NULL);
	g_clear_error(&error);
}

static void test_action_group(void)
{
	quit_activated = 0;
	open_activated = 0;
	g_clear_pointer(&last_open_arg, g_free);
	toggle_changed = 0;
	count_changed = 0;
	action_added_seen = action_removed_seen = FALSE;
	enabled_changed_count = 0;
	state_changed_count = 0;
	g_clear_pointer(&last_state_changed_name, g_free);

	GSimpleActionGroup *group = g_simple_action_group_new();
	assert(group != NULL);
	assert(G_IS_ACTION_GROUP(group));
	assert(G_IS_ACTION_MAP(group));
	GActionGroup *ag = G_ACTION_GROUP(group);
	GActionMap *am = G_ACTION_MAP(group);
	g_action_map_add_action_entries(am, action_entries,
					(gint)G_N_ELEMENTS(action_entries), user_data_marker);
	assert(g_action_group_has_action(ag, "quit"));
	assert(g_action_group_has_action(ag, "open"));
	assert(!g_action_group_has_action(ag, "nope"));
	gchar **actions = g_action_group_list_actions(ag);
	assert(actions != NULL && g_strv_length(actions) == 4);
	assert(g_strv_contains((const gchar *const *)actions, "quit"));
	assert(g_strv_contains((const gchar *const *)actions, "toggle"));
	g_strfreev(actions);

	const GVariantType *pt = g_action_group_get_action_parameter_type(ag, "open");
	assert(pt != NULL && g_variant_type_equal(pt, G_VARIANT_TYPE_STRING));
	assert(g_action_group_get_action_parameter_type(ag, "quit") == NULL);
	const GVariantType *st = g_action_group_get_action_state_type(ag, "toggle");
	assert(st != NULL && g_variant_type_equal(st, G_VARIANT_TYPE_BOOLEAN));
	assert(g_action_group_get_action_enabled(ag, "quit"));
	GVariant *tstate = g_action_group_get_action_state(ag, "toggle");
	assert(tstate != NULL && g_variant_get_boolean(tstate) == TRUE);
	g_variant_unref(tstate);
	tstate = g_action_group_get_action_state(ag, "count");
	assert(tstate != NULL && g_variant_get_int32(tstate) == 5);
	g_variant_unref(tstate);

	g_signal_connect(group, "action-added", G_CALLBACK(on_action_added), NULL);
	g_signal_connect(group, "action-removed", G_CALLBACK(on_action_removed), NULL);
	g_signal_connect(group, "action-enabled-changed", G_CALLBACK(on_action_enabled), NULL);
	g_signal_connect(group, "action-state-changed", G_CALLBACK(on_action_state), NULL);

	g_action_group_activate_action(ag, "quit", NULL);
	assert(quit_activated == 1);
	GVariant *open_arg = g_variant_ref_sink(g_variant_new_string("hello"));
	g_action_group_activate_action(ag, "open", open_arg);
	g_variant_unref(open_arg);
	assert(open_activated == 1 && g_strcmp0(last_open_arg, "hello") == 0);

	GVariant *false_val = g_variant_ref_sink(g_variant_new_boolean(FALSE));
	g_action_group_change_action_state(ag, "toggle", false_val);
	g_variant_unref(false_val);
	assert(toggle_changed == 1);
	tstate = g_action_group_get_action_state(ag, "toggle");
	assert(tstate != NULL && g_variant_get_boolean(tstate) == FALSE);
	g_variant_unref(tstate);
	assert(state_changed_count >= 1);
	assert(g_strcmp0(last_state_changed_name, "toggle") == 0);
	assert(last_state_changed_bool == FALSE);

	GSimpleAction *count_action = G_SIMPLE_ACTION(g_action_map_lookup_action(am, "count"));
	assert(count_action != NULL && G_IS_SIMPLE_ACTION(count_action));
	GVariant *ten = g_variant_ref_sink(g_variant_new_int32(10));
	g_action_group_change_action_state(ag, "count", ten);
	g_variant_unref(ten);
	assert(count_changed == 1);
	tstate = g_action_group_get_action_state(ag, "count");
	assert(tstate != NULL && g_variant_get_int32(tstate) == 10);
	g_variant_unref(tstate);

	/* add/remove dynamic action */
	GSimpleAction *extra = g_simple_action_new("extra", NULL);
	assert(g_action_map_lookup_action(am, "extra") == NULL);
	g_action_map_add_action(am, G_ACTION(extra));
	assert(g_action_map_lookup_action(am, "extra") == G_ACTION(extra));
	assert(g_action_group_has_action(ag, "extra"));
	assert(action_added_seen);
	g_simple_action_set_enabled(extra, FALSE);
	assert(enabled_changed_count >= 1);
	assert(!g_action_group_get_action_enabled(ag, "extra"));
	g_action_map_remove_action(am, "extra");
	assert(!g_action_group_has_action(ag, "extra"));
	assert(action_removed_seen);
	g_object_unref(extra);

	/* query_action */
	gboolean enabled = FALSE;
	const GVariantType *param_type = NULL, *state_type = NULL;
	GVariant *state_hint = NULL, *state = NULL;
	assert(g_action_group_query_action(ag, "toggle", &enabled, &param_type, &state_type,
					   &state_hint, &state));
	assert(enabled == TRUE);
	assert(param_type == NULL);
	assert(state_type != NULL && g_variant_type_equal(state_type, G_VARIANT_TYPE_BOOLEAN));
	assert(state != NULL && g_variant_get_boolean(state) == FALSE);
	if (state_hint)
		g_variant_unref(state_hint);
	if (state)
		g_variant_unref(state);
	assert(!g_action_group_query_action(ag, "none", NULL, NULL, NULL, NULL, NULL));

	g_action_map_remove_action_entries(am, action_entries,
					   (gint)G_N_ELEMENTS(action_entries));
	assert(!g_action_group_has_action(ag, "quit"));
	assert(!g_action_group_has_action(ag, "toggle"));
	g_object_unref(group);

	/* standalone GSimpleActionGroup add entries deprecated API not needed */
}

/* ------------------------------------------------------------------ */
/* Menus                                                               */
/* ------------------------------------------------------------------ */

static gint menu_events;
static gint last_pos, last_removed, last_added;

static void items_changed_cb(GMenuModel *model, gint position, gint removed, gint added,
			     gpointer data)
{
	(void)model;
	(void)data;
	menu_events++;
	last_pos = position;
	last_removed = removed;
	last_added = added;
}

static void test_menu(void)
{
	menu_events = 0;
	GMenu *menu = g_menu_new();
	assert(menu != NULL);
	GMenuModel *model = G_MENU_MODEL(menu);
	assert(G_IS_MENU_MODEL(model));
	assert(G_IS_MENU(menu));
	assert(g_menu_model_is_mutable(model));
	assert(g_menu_model_get_n_items(model) == 0);
	g_signal_connect(menu, "items-changed", G_CALLBACK(items_changed_cb), NULL);

	GMenuItem *item = g_menu_item_new("Open", "app.open");
	assert(item != NULL && G_IS_MENU_ITEM(item));
	g_menu_append_item(menu, item);
	g_object_unref(item);
	assert(g_menu_model_get_n_items(model) == 1);
	assert(menu_events == 1 && last_pos == 0 && last_removed == 0 && last_added == 1);

	gchar *label = NULL;
	assert(g_menu_model_get_item_attribute(model, 0, G_MENU_ATTRIBUTE_LABEL, "s", &label));
	assert(label != NULL && strcmp(label, "Open") == 0);
	g_free(label);
	GVariant *action = g_menu_model_get_item_attribute_value(
		model, 0, G_MENU_ATTRIBUTE_ACTION, G_VARIANT_TYPE_STRING);
	assert(action != NULL && strcmp(g_variant_get_string(action, NULL), "app.open") == 0);
	g_variant_unref(action);

	GMenuItem *toggle = g_menu_item_new("Toggle", "app.toggle(true)");
	g_menu_append_item(menu, toggle);
	g_object_unref(toggle);
	assert(g_menu_model_get_n_items(model) == 2);
	GVariant *target = g_menu_model_get_item_attribute_value(
		model, 1, G_MENU_ATTRIBUTE_TARGET, G_VARIANT_TYPE_BOOLEAN);
	assert(target != NULL && g_variant_get_boolean(target) == TRUE);
	g_variant_unref(target);
	action = g_menu_model_get_item_attribute_value(model, 1, G_MENU_ATTRIBUTE_ACTION,
						       G_VARIANT_TYPE_STRING);
	assert(action != NULL && strcmp(g_variant_get_string(action, NULL), "app.toggle") == 0);
	g_variant_unref(action);

	/* insert/prepend/remove */
	GMenuItem *prepend = g_menu_item_new("First", NULL);
	g_menu_prepend_item(menu, prepend);
	g_object_unref(prepend);
	assert(g_menu_model_get_n_items(model) == 3);
	assert(last_pos == 0 && last_added == 1);
	action = g_menu_model_get_item_attribute_value(model, 0, G_MENU_ATTRIBUTE_ACTION,
						       G_VARIANT_TYPE_STRING);
	assert(action == NULL);
	g_menu_remove(menu, 0);
	assert(g_menu_model_get_n_items(model) == 2);
	assert(last_pos == 0 && last_removed == 1 && last_added == 0);

	/* attributes and targets via GMenuItem */
	GMenuItem *custom = g_menu_item_new(NULL, NULL);
	g_menu_item_set_label(custom, "Custom");
	assert(g_menu_item_get_attribute(custom, G_MENU_ATTRIBUTE_LABEL, "s", &label));
	assert(strcmp(label, "Custom") == 0);
	g_free(label);
	g_menu_item_set_action_and_target_value(custom, "app.count",
						g_variant_new_int32(5));
	action = g_menu_item_get_attribute_value(custom, G_MENU_ATTRIBUTE_ACTION,
						 G_VARIANT_TYPE_STRING);
	assert(action != NULL && strcmp(g_variant_get_string(action, NULL), "app.count") == 0);
	g_variant_unref(action);
	target = g_menu_item_get_attribute_value(custom, G_MENU_ATTRIBUTE_TARGET,
						 G_VARIANT_TYPE_INT32);
	assert(target != NULL && g_variant_get_int32(target) == 5);
	g_variant_unref(target);
	g_menu_append_item(menu, custom);
	g_object_unref(custom);
	assert(g_menu_model_get_n_items(model) == 3);

	GMenu *submenu = g_menu_new();
	g_menu_append(submenu, "Sub Item", "app.sub");
	g_menu_append_submenu(menu, "Submenu", G_MENU_MODEL(submenu));
	assert(g_menu_model_get_n_items(model) == 4);
	GMenuModel *link = g_menu_model_get_item_link(model, 3, G_MENU_LINK_SUBMENU);
	assert(link != NULL && g_menu_model_get_n_items(link) == 1);
	g_object_unref(link);

	GMenu *section = g_menu_new();
	g_menu_append(section, "Section Item", "app.section");
	g_menu_append_section(menu, "Section", G_MENU_MODEL(section));
	assert(g_menu_model_get_n_items(model) == 5);
	link = g_menu_model_get_item_link(model, 4, G_MENU_LINK_SECTION);
	assert(link != NULL && g_menu_model_get_n_items(link) == 1);
	g_object_unref(link);

	/* attribute iterator over item 0 */
	GMenuAttributeIter *aiter = g_menu_model_iterate_item_attributes(model, 0);
	assert(aiter != NULL);
	gboolean saw_label = FALSE, saw_action = FALSE;
	const gchar *attr_name = NULL;
	GVariant *attr_value = NULL;
	while (g_menu_attribute_iter_get_next(aiter, &attr_name, &attr_value)) {
		assert(attr_name != NULL && attr_value != NULL);
		if (strcmp(attr_name, G_MENU_ATTRIBUTE_LABEL) == 0) {
			saw_label = TRUE;
			assert(strcmp(g_variant_get_string(attr_value, NULL), "Open") == 0);
		}
		if (strcmp(attr_name, G_MENU_ATTRIBUTE_ACTION) == 0) {
			saw_action = TRUE;
			assert(strcmp(g_variant_get_string(attr_value, NULL), "app.open") == 0);
		}
		g_variant_unref(attr_value);
		attr_value = NULL;
	}
	assert(saw_label && saw_action);
	g_object_unref(aiter);

	/* link iterator over submenu item */
	GMenuLinkIter *liter = g_menu_model_iterate_item_links(model, 3);
	assert(liter != NULL);
	gboolean saw_submenu = FALSE;
	const gchar *link_name = NULL;
	GMenuModel *link_model = NULL;
	while (g_menu_link_iter_get_next(liter, &link_name, &link_model)) {
		assert(link_name != NULL && link_model != NULL);
		if (strcmp(link_name, G_MENU_LINK_SUBMENU) == 0) {
			saw_submenu = TRUE;
			assert(g_menu_model_get_n_items(link_model) == 1);
		}
		g_object_unref(link_model);
		link_model = NULL;
	}
	assert(saw_submenu);
	g_object_unref(liter);

	/* new_from_model copy */
	GMenuItem *copied = g_menu_item_new_from_model(model, 0);
	assert(copied != NULL);
	assert(g_menu_item_get_attribute(copied, G_MENU_ATTRIBUTE_LABEL, "s", &label));
	assert(strcmp(label, "Open") == 0);
	g_free(label);
	g_object_unref(copied);

	/* remove_all + freeze */
	gint before = g_menu_model_get_n_items(model);
	g_menu_remove_all(menu);
	assert(g_menu_model_get_n_items(model) == 0);
	assert(last_pos == 0 && last_removed == before && last_added == 0);
	g_menu_freeze(menu);
	assert(!g_menu_model_is_mutable(model));
	/* GLib 2.90 still allows mutators on a frozen menu. */
	g_menu_append(menu, "After Freeze", "app.ignored");
	assert(g_menu_model_get_n_items(model) == 1);
	g_menu_remove_all(menu);
	assert(g_menu_model_get_n_items(model) == 0);

	g_object_unref(submenu);
	g_object_unref(section);
	g_object_unref(menu);
}

int main(void)
{
	test_simple_action();
	test_action_group();
	test_menu();
	printf("test-gio-actions: OK\n");
	return 0;
}
