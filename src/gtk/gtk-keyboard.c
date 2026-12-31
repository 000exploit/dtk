/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GTK keyboard/focus dispatch.
 *
 * dtk_keyboard_handle_key() is the single entry point intended to be called
 * by GtkWindow for GDK_KEY_PRESS/RELEASE events. It delegates to the focused
 * widget's registered key handler (bubbling unhandled keys through ancestors),
 * performs Tab/Shift+Tab focus traversal and activates focused buttons on
 * Enter/Space.
 */
#include "gtk-keyboard-private.h"
#include "gtk-private.h"
#include "gtk-action-private.h"

typedef struct {
	DtkWidgetKeyHandler handler;
	gpointer data;
} DtkWidgetKeyHandlerData;

static GQuark key_handler_quark(void)
{
	static GQuark quark;
	if (!quark)
		quark = g_quark_from_static_string("dtk-widget-key-handler");
	return quark;
}

static void key_handler_data_free(gpointer data)
{
	g_free(data);
}

void dtk_widget_set_key_handler(GtkWidget *widget, DtkWidgetKeyHandler handler, gpointer data)
{
	g_return_if_fail(GTK_IS_WIDGET(widget));
	if (!handler) {
		g_object_set_qdata_full(G_OBJECT(widget), key_handler_quark(), NULL, NULL);
		return;
	}
	DtkWidgetKeyHandlerData *info = g_new0(DtkWidgetKeyHandlerData, 1);
	info->handler = handler;
	info->data = data;
	g_object_set_qdata_full(G_OBJECT(widget), key_handler_quark(), info,
				key_handler_data_free);
}

gboolean dtk_widget_handle_key(GtkWidget *widget, GdkEvent *event)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), FALSE);
	DtkWidgetKeyHandlerData *info =
		g_object_get_qdata(G_OBJECT(widget), key_handler_quark());
	if (!info || !info->handler)
		return FALSE;
	return info->handler(widget, event, info->data);
}

static void collect_text_rec(GtkWidget *widget, GString *out, int depth)
{
	if (!widget || depth > 64)
		return;
	gboolean added = FALSE;
	if (GTK_IS_LABEL(widget)) {
		const char *text = gtk_label_get_text(GTK_LABEL(widget));
		if (text && *text) {
			if (out->len > 0)
				g_string_append_c(out, ' ');
			g_string_append(out, text);
			added = TRUE;
		}
	} else if (GTK_IS_EDITABLE(widget)) {
		const char *text = gtk_editable_get_text(GTK_EDITABLE(widget));
		if (text && *text) {
			if (out->len > 0)
				g_string_append_c(out, ' ');
			g_string_append(out, text);
			added = TRUE;
		}
	}
	(void)added;
	for (GList *l = dtk_widget_get_children(widget); l; l = l->next)
		collect_text_rec(l->data, out, depth + 1);
}

char *dtk_widget_collect_text(GtkWidget *widget)
{
	if (!widget)
		return NULL;
	GString *out = g_string_new(NULL);
	collect_text_rec(widget, out, 0);
	if (out->len == 0) {
		g_string_free(out, TRUE);
		return NULL;
	}
	return g_string_free(out, FALSE);
}

static gboolean widget_is_focus_eligible(GtkWidget *widget)
{
	if (!widget || !gtk_widget_should_layout(widget) || !gtk_widget_is_sensitive(widget))
		return FALSE;
	if (gtk_widget_get_can_focus(widget))
		return TRUE;
	/* Existing GtkButton (and subclasses such as GtkToggleButton) predate
	 * the can-focus flag; keep them keyboard reachable. */
	return GTK_IS_BUTTON(widget);
}

static void collect_focusable(GtkWidget *widget, GPtrArray *out)
{
	if (!widget || !gtk_widget_should_layout(widget))
		return;
	if (widget_is_focus_eligible(widget))
		g_ptr_array_add(out, widget);
	for (GList *l = dtk_widget_get_children(widget); l; l = l->next)
		collect_focusable(l->data, out);
}

static gboolean handle_tab(GtkWindow *window, gboolean backward)
{
	GtkWidget *root = GTK_WIDGET(window);
	GPtrArray *list = g_ptr_array_new();
	collect_focusable(root, list);
	if (list->len == 0) {
		g_ptr_array_free(list, TRUE);
		return FALSE;
	}
	GtkWidget *focus = gtk_window_get_focus(window);
	guint idx = 0;
	gboolean found = FALSE;
	for (guint i = 0; i < list->len; i++) {
		if (g_ptr_array_index(list, i) == focus) {
			idx = i;
			found = TRUE;
			break;
		}
	}
	guint target;
	if (backward)
		target = found ? (idx + list->len - 1) % list->len : list->len - 1;
	else
		target = found ? (idx + 1) % list->len : 0;
	GtkWidget *next = g_ptr_array_index(list, target);
	g_ptr_array_free(list, TRUE);
	if (next == focus)
		return TRUE;
	gtk_widget_grab_focus(next);
	return TRUE;
}

static gboolean is_activate_key(guint keyval)
{
	return keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter ||
	       keyval == GDK_KEY_space;
}

static gboolean is_tab_key(guint keyval)
{
	return keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab;
}

static guint keyval_ascii_lower(guint kv)
{
	if (kv >= 'A' && kv <= 'Z')
		return kv + ('a' - 'A');
	return kv;
}

static gboolean keyval_match(guint ev, guint expected)
{
	if (ev == expected)
		return TRUE;
	if (keyval_ascii_lower(ev) == keyval_ascii_lower(expected))
		return TRUE;
	/* Common shifted/unshifted symbol equivalences. */
	if (expected == GDK_KEY_plus)
		return ev == GDK_KEY_KP_Add;
	if (expected == GDK_KEY_minus)
		return ev == GDK_KEY_KP_Subtract;
	return FALSE;
}

static gboolean accel_modifier_from_token(const char *name, GdkModifierType *mods)
{
	if (!name || !*name)
		return FALSE;
	if (!g_ascii_strcasecmp(name, "shift"))
		*mods |= GDK_SHIFT_MASK;
	else if (!g_ascii_strcasecmp(name, "ctrl") ||
		 !g_ascii_strcasecmp(name, "control") ||
		 !g_ascii_strcasecmp(name, "primary"))
		*mods |= GDK_CONTROL_MASK;
	else if (!g_ascii_strcasecmp(name, "alt") || !g_ascii_strcasecmp(name, "mod1"))
		*mods |= GDK_ALT_MASK;
	else if (!g_ascii_strcasecmp(name, "super") ||
		 !g_ascii_strcasecmp(name, "meta") ||
		 !g_ascii_strcasecmp(name, "logo"))
		*mods |= GDK_SUPER_MASK;
	else
		return FALSE;
	return TRUE;
}

static guint accel_keyval_from_name(const char *key)
{
	if (!key || !*key)
		return 0;
	size_t kl = strlen(key);
	if (kl == 1)
		return (guint)(guchar)g_ascii_tolower((guchar)key[0]);
	if (!g_ascii_strcasecmp(key, "plus"))
		return GDK_KEY_plus;
	if (!g_ascii_strcasecmp(key, "minus"))
		return GDK_KEY_minus;
	if (!g_ascii_strcasecmp(key, "equal"))
		return GDK_KEY_equal;
	if (!g_ascii_strcasecmp(key, "space"))
		return GDK_KEY_space;
	if (!g_ascii_strcasecmp(key, "return") || !g_ascii_strcasecmp(key, "enter"))
		return GDK_KEY_Return;
	if (!g_ascii_strcasecmp(key, "escape") || !g_ascii_strcasecmp(key, "esc"))
		return GDK_KEY_Escape;
	if (!g_ascii_strcasecmp(key, "tab"))
		return GDK_KEY_Tab;
	if (!g_ascii_strcasecmp(key, "backspace"))
		return GDK_KEY_BackSpace;
	if (!g_ascii_strcasecmp(key, "delete"))
		return GDK_KEY_Delete;
	if (!g_ascii_strcasecmp(key, "home"))
		return GDK_KEY_Home;
	if (!g_ascii_strcasecmp(key, "end"))
		return GDK_KEY_End;
	if (!g_ascii_strcasecmp(key, "left"))
		return GDK_KEY_Left;
	if (!g_ascii_strcasecmp(key, "right"))
		return GDK_KEY_Right;
	if (!g_ascii_strcasecmp(key, "up"))
		return GDK_KEY_Up;
	if (!g_ascii_strcasecmp(key, "down"))
		return GDK_KEY_Down;
	if (!g_ascii_strcasecmp(key, "pageup") || !g_ascii_strcasecmp(key, "page_up"))
		return GDK_KEY_Page_Up;
	if (!g_ascii_strcasecmp(key, "pagedown") || !g_ascii_strcasecmp(key, "page_down"))
		return GDK_KEY_Page_Down;
	if (key[0] == 'f' && g_ascii_isdigit(key[1])) {
		int n = atoi(key + 1);
		if (n >= 1 && n <= 24)
			return 0xffbe + (guint)(n - 1);
	}
	return 0;
}

gboolean dtk_accel_parse(const char *accel, guint *out_keyval, GdkModifierType *out_mods)
{
	if (!accel || !*accel)
		return FALSE;
	GdkModifierType mods = 0;
	gboolean angle_style = FALSE;
	const char *p = accel;
	while (*p == '<') {
		angle_style = TRUE;
		const char *end = strchr(p, '>');
		if (!end)
			return FALSE;
		size_t n = (size_t)(end - p - 1);
		char tok[32];
		if (n == 0 || n >= sizeof(tok))
			return FALSE;
		memcpy(tok, p + 1, n);
		tok[n] = '\0';
		if (!accel_modifier_from_token(tok, &mods))
			return FALSE; /* unknown modifier: not a key accel */
		p = end + 1;
	}
	/* Human-readable GTK accelerator labels such as "Ctrl+Shift+F". */
	if (!angle_style && strchr(p, '+')) {
		char *copy = g_strdup(p);
		char **parts = g_strsplit(copy, "+", -1);
		guint n = 0;
		while (parts[n])
			n++;
		for (guint i = 0; i + 1 < n; i++) {
			if (!accel_modifier_from_token(parts[i], &mods)) {
				g_strfreev(parts);
				g_free(copy);
				return FALSE;
			}
		}
		GString *keybuf = g_string_new(NULL);
		for (guint i = n > 0 ? n - 1 : 0; i < n; i++) {
			if (keybuf->len)
				g_string_append_c(keybuf, '+');
			g_string_append(keybuf, parts[i]);
		}
		g_strfreev(parts);
		g_free(copy);
		guint kv = accel_keyval_from_name(keybuf->str);
		g_string_free(keybuf, TRUE);
		if (!kv)
			return FALSE;
		if (out_keyval)
			*out_keyval = kv;
		if (out_mods)
			*out_mods = mods;
		return TRUE;
	}
	if (!*p)
		return FALSE;
	guint kv = accel_keyval_from_name(p);
	if (!kv)
		return FALSE;
	/* In angle-bracket accelerators an uppercase single-letter key
	 * implies Shift; human labels like "Ctrl+F" carry Shift explicitly. */
	if (angle_style && strlen(p) == 1 && g_ascii_isupper(p[0]) && g_ascii_isalpha(p[0]))
		mods |= GDK_SHIFT_MASK;
	if (out_keyval)
		*out_keyval = kv;
	if (out_mods)
		*out_mods = mods;
	return TRUE;
}

static void accel_append_key_name(GString *out, guint keyval)
{
	switch (keyval) {
	case GDK_KEY_plus: g_string_append(out, "+"); return;
	case GDK_KEY_minus: g_string_append(out, "-"); return;
	case GDK_KEY_equal: g_string_append(out, "="); return;
	case GDK_KEY_space: g_string_append(out, "Space"); return;
	case GDK_KEY_Return: g_string_append(out, "Return"); return;
	case GDK_KEY_Escape: g_string_append(out, "Escape"); return;
	case GDK_KEY_Tab: g_string_append(out, "Tab"); return;
	case GDK_KEY_BackSpace: g_string_append(out, "BackSpace"); return;
	case GDK_KEY_Delete: g_string_append(out, "Delete"); return;
	case GDK_KEY_Home: g_string_append(out, "Home"); return;
	case GDK_KEY_End: g_string_append(out, "End"); return;
	case GDK_KEY_Left: g_string_append(out, "Left"); return;
	case GDK_KEY_Right: g_string_append(out, "Right"); return;
	case GDK_KEY_Up: g_string_append(out, "Up"); return;
	case GDK_KEY_Down: g_string_append(out, "Down"); return;
	case GDK_KEY_Page_Up: g_string_append(out, "PageUp"); return;
	case GDK_KEY_Page_Down: g_string_append(out, "PageDown"); return;
	default: break;
	}
	if (keyval >= 'a' && keyval <= 'z') {
		g_string_append_c(out, g_ascii_toupper((gchar)keyval));
	} else if (keyval >= 'A' && keyval <= 'Z') {
		g_string_append_c(out, (gchar)keyval);
	} else if (keyval >= 0xffbe && keyval <= 0xffd5) {
		g_string_append_printf(out, "F%u", keyval - 0xffbe + 1);
	} else if (keyval > 0x20 && keyval < 0x7f) {
		g_string_append_c(out, (gchar)keyval);
	} else {
		g_string_append_printf(out, "U+%04X", keyval);
	}
}

char *dtk_accel_format_label(const char *accel)
{
	if (!accel || !*accel)
		return g_strdup("");
	/* Explicit human-readable labels ("Ctrl+F", "Shift+Tab") are already in
	 * label form; canonicalize common synonyms while preserving the key. */
	if (!strchr(accel, '<')) {
		char *copy = g_strdup(accel);
		char **parts = g_strsplit(copy, "+", -1);
		GString *out = g_string_new(NULL);
		guint n = 0;
		while (parts[n])
			n++;
		for (guint i = 0; i < n; i++) {
			const char *part = parts[i];
			gboolean is_last = (i + 1 == n);
			if (!is_last) {
				GdkModifierType mods = 0;
				if (accel_modifier_from_token(part, &mods)) {
					const char *name = (mods & GDK_CONTROL_MASK) ? "Ctrl" :
							   (mods & GDK_SHIFT_MASK) ? "Shift" :
							   (mods & GDK_ALT_MASK) ? "Alt" :
							   (mods & GDK_SUPER_MASK) ? "Super" :
							   part;
					if (out->len)
						g_string_append_c(out, '+');
					g_string_append(out, name);
					continue;
				}
			}
			if (out->len)
				g_string_append_c(out, '+');
			if (is_last && strlen(part) == 1 && g_ascii_isalpha((guchar)part[0])) {
				g_string_append_c(out, g_ascii_toupper(part[0]));
			} else {
				g_string_append(out, part);
			}
		}
		g_strfreev(parts);
		g_free(copy);
		return g_string_free(out, FALSE);
	}
	guint keyval = 0;
	GdkModifierType mods = 0;
	if (!dtk_accel_parse(accel, &keyval, &mods))
		return g_strdup(accel);
	GString *out = g_string_new(NULL);
	if (mods & GDK_CONTROL_MASK)
		g_string_append(out, out->len ? "+Ctrl" : "Ctrl");
	if (mods & GDK_SHIFT_MASK)
		g_string_append(out, out->len ? "+Shift" : "Shift");
	if (mods & GDK_ALT_MASK)
		g_string_append(out, out->len ? "+Alt" : "Alt");
	if (mods & GDK_SUPER_MASK)
		g_string_append(out, out->len ? "+Super" : "Super");
	if (out->len)
		g_string_append_c(out, '+');
	if ((mods & GDK_CONTROL_MASK) && keyval == 'v') {
		/* keep normal formatting */
	}
	accel_append_key_name(out, keyval);
	return g_string_free(out, FALSE);
}

gboolean dtk_key_event_matches_accel(GdkEvent *event, guint keyval, GdkModifierType mods)
{
	if (!event || gdk_event_get_event_type(event) != GDK_KEY_PRESS)
		return FALSE;
	guint ev_kv = gdk_key_event_get_keyval(event);
	if (!ev_kv)
		return FALSE;
	if (!keyval_match(ev_kv, keyval))
		return FALSE;
	GdkModifierType state = gdk_event_get_modifier_state(event);
	GdkModifierType mask = GDK_SHIFT_MASK | GDK_CONTROL_MASK | GDK_ALT_MASK |
			       GDK_SUPER_MASK;
	if ((state & (mask & ~GDK_SHIFT_MASK)) != (mods & (mask & ~GDK_SHIFT_MASK)))
		return FALSE;
	gboolean letter = (keyval >= 'a' && keyval <= 'z');
	if (letter) {
		if (((state & GDK_SHIFT_MASK) != 0) != ((mods & GDK_SHIFT_MASK) != 0))
			return FALSE;
	} else if ((mods & GDK_SHIFT_MASK) && !(state & GDK_SHIFT_MASK)) {
		return FALSE;
	}
	return TRUE;
}

gboolean dtk_keyboard_handle_key(GtkWindow *window, GdkEvent *event)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), FALSE);
	if (!event)
		return FALSE;
	GdkEventType type = gdk_event_get_event_type(event);
	if (type != GDK_KEY_PRESS && type != GDK_KEY_RELEASE)
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	if (keyval == 0)
		return FALSE;
	gboolean press = type == GDK_KEY_PRESS;
	GdkModifierType modifiers = gdk_event_get_modifier_state(event);
	GtkWidget *focus = gtk_window_get_focus(window);

	if (press) {
		/* Application accelerators (gtk_application_set_accels_for_action), e.g.
		 * GNOME Console's win.new-tab/find/zoom shortcuts. */
		GtkApplication *app = gtk_window_get_application(window);
		const char *action = app ? dtk_application_lookup_accel(app, event) : NULL;
		if (action) {
			GtkWidget *target = focus ? focus : GTK_WIDGET(window);
			if (gtk_widget_activate_action_variant(target, action, NULL))
				return TRUE;
		}
		/* Class-level key bindings (GtkWidgetClass.bind...), e.g. Calculator. */
		for (GtkWidget *w = focus ? focus : GTK_WIDGET(window); w;
		     w = gtk_widget_get_parent(w)) {
			if (dtk_widget_class_activate_binding(w, keyval, modifiers))
				return TRUE;
			if (w == GTK_WIDGET(window))
				break;
		}
	}

	/* Let the focused widget handle the key, then bubble to ancestors. */
	for (GtkWidget *w = focus; w && w != GTK_WIDGET(window);
	     w = gtk_widget_get_parent(w)) {
		if (dtk_widget_handle_key(w, event))
			return TRUE;
	}

	if (press && is_tab_key(keyval)) {
		gboolean backward = keyval == GDK_KEY_ISO_Left_Tab ||
				    (modifiers & GDK_SHIFT_MASK) != 0;
		return handle_tab(window, backward);
	}

	if (focus && is_activate_key(keyval) && GTK_IS_BUTTON(focus) &&
	    gtk_widget_is_sensitive(focus)) {
		if (press) {
			g_signal_emit_by_name(focus, "activate");
			gtk_button_clicked(GTK_BUTTON(focus));
		}
		return TRUE;
	}
	return FALSE;
}
