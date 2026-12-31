/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GtkSpinButton — numeric spin entry implementing GtkEditable.
 *
 * Maintains an internal UTF-8 text field (with cursor/selection), formats the
 * adjustment value with the configured number of digits, parses typed text on
 * update/Enter/spin, and draws +/- button glyphs on the right side.
 */
#include "gtk-private.h"
#include "gtk-keyboard-private.h"
#include "gtk-widgets-private.h"

#include <gtk/gtkspinbutton.h>

#include <math.h>
#include <string.h>

struct _GtkSpinButton {
	GtkWidget parent_instance;
};

typedef struct {
	GtkAdjustment *adjustment;
	gulong changed_handler;
	gulong value_handler;
	double climb_rate;
	guint digits;
	GtkSpinButtonUpdatePolicy update_policy;
	gboolean numeric;
	gboolean wrap;
	gboolean snap_to_ticks;
	gboolean activates_default;
	gboolean editable;
	gboolean enable_undo;
	char *text;
	int width_chars;
	int max_width_chars;
	float xalign;
	GtkOrientation orientation;
	int cursor;
	int sel_start;
	int sel_end;
} GtkSpinButtonPrivate;

static void spin_editable_init(GtkEditableInterface *iface);

G_DEFINE_FINAL_TYPE_WITH_CODE(GtkSpinButton, gtk_spin_button, GTK_TYPE_WIDGET,
			      G_ADD_PRIVATE(GtkSpinButton)
			      G_IMPLEMENT_INTERFACE(GTK_TYPE_EDITABLE, spin_editable_init))

typedef enum {
	PROP_SPIN_0 = 900,
	PROP_SPIN_ADJUSTMENT,
	PROP_SPIN_CLIMB_RATE,
	PROP_SPIN_DIGITS,
	PROP_SPIN_SNAP_TO_TICKS,
	PROP_SPIN_NUMERIC,
	PROP_SPIN_WRAP,
	PROP_SPIN_UPDATE_POLICY,
	PROP_SPIN_VALUE,
	PROP_SPIN_ACTIVATES_DEFAULT,
	PROP_SPIN_TEXT,
	PROP_SPIN_EDITABLE,
	PROP_SPIN_WIDTH_CHARS,
	PROP_SPIN_XALIGN,
	PROP_SPIN_ORIENTATION,
	PROP_SPIN_MAX_WIDTH_CHARS,
	PROP_SPIN_ENABLE_UNDO,
	PROP_SPIN_INPUT_INTERCEPTOR,
	PROP_SPIN_CURSOR_POSITION,
	PROP_SPIN_SELECTION_BOUND,
	PROP_SPIN_COMPLETE_TEXT,
	N_SPIN_PROPS
} SpinProp;

enum {
	SIG_SPIN_CHANGED,
	SIG_SPIN_VALUE_CHANGED,
	SIG_SPIN_OUTPUT,
	SIG_SPIN_INPUT,
	SIG_SPIN_ACTIVATE,
	SIG_SPIN_WRAPPED,
	N_SPIN_SIGNALS
};

static GParamSpec *spin_props[N_SPIN_PROPS];
static guint spin_signals[N_SPIN_SIGNALS];

static GtkSpinButtonPrivate *spin_priv(GtkSpinButton *self)
{
	return g_type_instance_get_private((GTypeInstance *)self, GTK_TYPE_SPIN_BUTTON);
}

/* ------------------------------------------------------------------ */
/* UTF-8 helpers                                                       */
/* ------------------------------------------------------------------ */

static gboolean spin_utf8_cont(unsigned char c)
{
	return (c & 0xc0) == 0x80;
}

static int spin_utf8_prev(const char *s, int pos)
{
	if (!s || pos <= 0)
		return 0;
	pos--;
	while (pos > 0 && spin_utf8_cont((unsigned char)s[pos]))
		pos--;
	return pos;
}

static int spin_utf8_next(const char *s, int len, int pos)
{
	if (!s || pos >= len)
		return len;
	pos++;
	while (pos < len && spin_utf8_cont((unsigned char)s[pos]))
		pos++;
	return pos;
}

static int spin_clamp_boundary(const char *s, int len, int pos, gboolean down)
{
	if (pos <= 0)
		return 0;
	if (pos >= len)
		return len;
	if (!spin_utf8_cont((unsigned char)s[pos]))
		return pos;
	if (down) {
		while (pos > 0 && spin_utf8_cont((unsigned char)s[pos]))
			pos--;
	} else {
		while (pos < len && spin_utf8_cont((unsigned char)s[pos]))
			pos++;
	}
	return pos;
}

static int spin_encode(gunichar ch, char out[5])
{
	if (ch < 0x80) {
		out[0] = (char)ch;
		return 1;
	}
	if (ch < 0x800) {
		out[0] = (char)(0xc0 | (ch >> 6));
		out[1] = (char)(0x80 | (ch & 0x3f));
		return 2;
	}
	if (ch < 0x10000) {
		out[0] = (char)(0xe0 | (ch >> 12));
		out[1] = (char)(0x80 | ((ch >> 6) & 0x3f));
		out[2] = (char)(0x80 | (ch & 0x3f));
		return 3;
	}
	out[0] = (char)(0xf0 | (ch >> 18));
	out[1] = (char)(0x80 | ((ch >> 12) & 0x3f));
	out[2] = (char)(0x80 | ((ch >> 6) & 0x3f));
	out[3] = (char)(0x80 | (ch & 0x3f));
	return 4;
}

static gboolean spin_has_selection(GtkSpinButtonPrivate *priv)
{
	return priv->sel_start >= 0 && priv->sel_end > priv->sel_start;
}

static void spin_clear_selection(GtkSpinButtonPrivate *priv)
{
	priv->sel_start = -1;
	priv->sel_end = -1;
}

/* ------------------------------------------------------------------ */
/* Text model and formatting                                           */
/* ------------------------------------------------------------------ */

static void spin_notify_position(GtkSpinButton *self)
{
	g_object_notify_by_pspec(G_OBJECT(self), spin_props[PROP_SPIN_CURSOR_POSITION]);
	g_object_notify_by_pspec(G_OBJECT(self), spin_props[PROP_SPIN_SELECTION_BOUND]);
	g_object_notify_by_pspec(G_OBJECT(self), spin_props[PROP_SPIN_COMPLETE_TEXT]);
}

static void spin_notify_text_changed(GtkSpinButton *self)
{
	g_object_notify_by_pspec(G_OBJECT(self), spin_props[PROP_SPIN_TEXT]);
	g_signal_emit(self, spin_signals[SIG_SPIN_CHANGED], 0);
	spin_notify_position(self);
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static char *spin_format_value(GtkSpinButtonPrivate *priv, double value)
{
	guint digits = priv->digits > 20 ? 20 : priv->digits;
	if (fabs(value) < 0.5 * pow(10.0, -(double)digits))
		value = 0.0;
	return g_strdup_printf("%.*f", (int)digits, value);
}

/* Replace text bytes [start,end) and emit ::changed when content changed. */
static int spin_replace_range(GtkSpinButton *self, int start, int end, const char *repl,
			      int repl_len, gboolean *changed)
{
	GtkSpinButtonPrivate *priv = spin_priv(self);
	const char *old = priv->text ? priv->text : "";
	int old_len = (int)strlen(old);
	if (start < 0)
		start = 0;
	if (start > old_len)
		start = old_len;
	start = spin_clamp_boundary(old, old_len, start, TRUE);
	if (end < 0 || end > old_len)
		end = old_len;
	if (end < start)
		end = start;
	end = spin_clamp_boundary(old, old_len, end, TRUE);
	if (!repl)
		repl = "";
	if (repl_len < 0)
		repl_len = (int)strlen(repl);
	char *new_text = g_malloc((gsize)(start + repl_len + old_len - end) + 1);
	memcpy(new_text, old, (gsize)start);
	memcpy(new_text + start, repl, (gsize)repl_len);
	memcpy(new_text + start + repl_len, old + end, (gsize)(old_len - end));
	new_text[start + repl_len + old_len - end] = '\0';
	gboolean did_change = strcmp(old, new_text) != 0 ||
			      (priv->text == NULL && new_text[0] != '\0');
	g_free(priv->text);
	priv->text = new_text;
	priv->cursor = start + repl_len;
	spin_clear_selection(priv);
	if (changed)
		*changed = did_change;
	if (did_change)
		spin_notify_text_changed(self);
	return priv->cursor;
}

static void spin_set_text_internal(GtkSpinButton *self, const char *text, gboolean select_none)
{
	GtkSpinButtonPrivate *priv = spin_priv(self);
	if (!text)
		text = "";
	if (priv->text && strcmp(priv->text, text) == 0) {
		if (select_none) {
			int old_cursor = priv->cursor;
			priv->cursor = (int)strlen(priv->text);
			spin_clear_selection(priv);
			if (old_cursor != priv->cursor)
				spin_notify_position(self);
		}
		gtk_widget_queue_draw(GTK_WIDGET(self));
		return;
	}
	g_free(priv->text);
	priv->text = g_strdup(text);
	priv->cursor = (int)strlen(priv->text);
	if (select_none)
		spin_clear_selection(priv);
	spin_notify_text_changed(self);
}

static void spin_output_text(GtkSpinButton *self)
{
	GtkSpinButtonPrivate *priv = spin_priv(self);
	gboolean handled = FALSE;
	g_signal_emit(self, spin_signals[SIG_SPIN_OUTPUT], 0, &handled);
	if (!handled) {
		char *text = spin_format_value(priv, gtk_adjustment_get_value(priv->adjustment));
		spin_set_text_internal(self, text, TRUE);
		g_free(text);
	}
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void on_adjustment_value_changed(GtkAdjustment *adjustment, gpointer data)
{
	(void)adjustment;
	GtkSpinButton *self = data;
	spin_output_text(self);
	g_signal_emit(self, spin_signals[SIG_SPIN_VALUE_CHANGED], 0);
	g_object_notify_by_pspec(G_OBJECT(self), spin_props[PROP_SPIN_VALUE]);
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void on_adjustment_changed(GtkAdjustment *adjustment, gpointer data)
{
	(void)adjustment;
	GtkSpinButton *self = data;
	gtk_widget_queue_resize(GTK_WIDGET(self));
	gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void spin_set_adjustment_internal(GtkSpinButton *self, GtkAdjustment *adjustment)
{
	GtkSpinButtonPrivate *priv = spin_priv(self);
	gboolean created = FALSE;
	if (!adjustment) {
		adjustment = gtk_adjustment_new(0.0, 0.0, 100.0, 1.0, 10.0, 0.0);
		created = TRUE;
	}
	if (priv->adjustment == adjustment) {
		if (created)
			g_object_unref(adjustment);
		return;
	}
	if (priv->adjustment) {
		if (priv->changed_handler)
			g_signal_handler_disconnect(priv->adjustment, priv->changed_handler);
		if (priv->value_handler)
			g_signal_handler_disconnect(priv->adjustment, priv->value_handler);
		g_object_unref(priv->adjustment);
	}
	priv->adjustment = g_object_ref(adjustment);
	if (created)
		g_object_unref(adjustment);
	priv->changed_handler = g_signal_connect(priv->adjustment, "changed",
						 G_CALLBACK(on_adjustment_changed), self);
	priv->value_handler = g_signal_connect(priv->adjustment, "value-changed",
					       G_CALLBACK(on_adjustment_value_changed), self);
	g_object_notify_by_pspec(G_OBJECT(self), spin_props[PROP_SPIN_ADJUSTMENT]);
	spin_output_text(self);
	gtk_widget_queue_resize(GTK_WIDGET(self));
}

static gboolean spin_default_input(GtkSpinButton *self, double *out_value)
{
	GtkSpinButtonPrivate *priv = spin_priv(self);
	const char *text = priv->text ? priv->text : "";
	char *end = NULL;
	double val = g_ascii_strtod(text, &end);
	if (end && *end != '\0')
		return FALSE;
	*out_value = val;
	return TRUE;
}

static void spin_snap_value(GtkSpinButton *self, double value)
{
	GtkSpinButtonPrivate *priv = spin_priv(self);
	double step = gtk_adjustment_get_step_increment(priv->adjustment);
	double lower = gtk_adjustment_get_lower(priv->adjustment);
	if (step > 0.0) {
		double tmp = (value - lower) / step;
		if (tmp - floor(tmp) < ceil(tmp) - tmp)
			value = lower + floor(tmp) * step;
		else
			value = lower + ceil(tmp) * step;
	}
	gtk_spin_button_set_value(self, value);
}

/* ------------------------------------------------------------------ */
/* GtkEditable interface                                               */
/* ------------------------------------------------------------------ */

static const char *spin_editable_get_text(GtkEditable *editable)
{
	return spin_priv(GTK_SPIN_BUTTON(editable))->text;
}

static gboolean spin_numeric_char_allowed(const char *current, int pos, char ch)
{
	if (ch >= '0' && ch <= '9')
		return TRUE;
	if (ch == '-' || ch == '+')
		return pos == 0;
	if (ch == '.') {
		for (int i = 0; current && current[i]; i++)
			if (current[i] == '.')
				return FALSE;
		return TRUE;
	}
	return FALSE;
}

static void spin_editable_do_insert_text(GtkEditable *editable, const char *text, int length,
					 int *position)
{
	GtkSpinButton *self = GTK_SPIN_BUTTON(editable);
	GtkSpinButtonPrivate *priv = spin_priv(self);
	if (!text)
		return;
	const char *old = priv->text ? priv->text : "";
	int old_len = (int)strlen(old);
	int pos = position ? *position : priv->cursor;
	if (pos < 0 || pos > old_len)
		pos = old_len;
	pos = spin_clamp_boundary(old, old_len, pos, TRUE);
	int len = length < 0 ? (int)strlen(text) : length;
	if (len > (int)strlen(text))
		len = (int)strlen(text);
	char *accepted = NULL;
	if (priv->numeric) {
		accepted = g_malloc((gsize)len + 1);
		int out_len = 0;
		gboolean has_dot = FALSE;
		for (int i = 0; i < pos && old[i]; i++)
			if (old[i] == '.')
				has_dot = TRUE;
		for (int i = 0; i < len; i++) {
			char ch = text[i];
			if ((unsigned char)ch >= 0x80)
				continue;
			if (ch >= '0' && ch <= '9') {
				accepted[out_len++] = ch;
			} else if ((ch == '-' || ch == '+') && pos == 0 && out_len == 0) {
				accepted[out_len++] = ch;
			} else if (ch == '.' && !has_dot) {
				accepted[out_len++] = '.';
				has_dot = TRUE;
			}
		}
		accepted[out_len] = '\0';
		text = accepted;
		len = out_len;
	}
	gboolean changed = FALSE;
	int new_end = spin_replace_range(self, pos, pos, text, len, &changed);
	if (position)
		*position = new_end;
	g_free(accepted);
	if (!changed)
		gtk_widget_queue_draw(GTK_WIDGET(self));
}

static void spin_editable_do_delete_text(GtkEditable *editable, int start_pos, int end_pos)
{
	GtkSpinButton *self = GTK_SPIN_BUTTON(editable);
	GtkSpinButtonPrivate *priv = spin_priv(self);
	const char *old = priv->text ? priv->text : "";
	int old_len = (int)strlen(old);
	if (start_pos < 0)
		start_pos = 0;
	if (end_pos < 0 || end_pos > old_len)
		end_pos = old_len;
	if (end_pos < start_pos)
		end_pos = start_pos;
	start_pos = spin_clamp_boundary(old, old_len, start_pos, TRUE);
	end_pos = spin_clamp_boundary(old, old_len, end_pos, TRUE);
	if (end_pos <= start_pos)
		return;
	gboolean changed = FALSE;
	spin_replace_range(self, start_pos, end_pos, "", 0, &changed);
}

static gboolean spin_editable_get_selection_bounds(GtkEditable *editable, int *start_pos,
						   int *end_pos)
{
	GtkSpinButtonPrivate *priv = spin_priv(GTK_SPIN_BUTTON(editable));
	if (spin_has_selection(priv)) {
		if (start_pos)
			*start_pos = priv->sel_start;
		if (end_pos)
			*end_pos = priv->sel_end;
		return TRUE;
	}
	if (start_pos)
		*start_pos = priv->cursor;
	if (end_pos)
		*end_pos = priv->cursor;
	return FALSE;
}

static void spin_editable_set_selection_bounds(GtkEditable *editable, int start_pos, int end_pos)
{
	GtkSpinButtonPrivate *priv = spin_priv(GTK_SPIN_BUTTON(editable));
	int len = priv->text ? (int)strlen(priv->text) : 0;
	if (start_pos < 0)
		start_pos = 0;
	if (start_pos > len)
		start_pos = len;
	if (end_pos < 0 || end_pos > len)
		end_pos = len;
	start_pos = spin_clamp_boundary(priv->text ? priv->text : "", len, start_pos, TRUE);
	end_pos = spin_clamp_boundary(priv->text ? priv->text : "", len, end_pos, TRUE);
	if (start_pos == end_pos) {
		priv->cursor = start_pos;
		spin_clear_selection(priv);
	} else if (start_pos < end_pos) {
		priv->sel_start = start_pos;
		priv->sel_end = end_pos;
		priv->cursor = end_pos;
	} else {
		priv->sel_start = end_pos;
		priv->sel_end = start_pos;
		priv->cursor = start_pos;
	}
	spin_notify_position(GTK_SPIN_BUTTON(editable));
	gtk_widget_queue_draw(GTK_WIDGET(editable));
}

static GtkEditable *spin_editable_get_delegate(GtkEditable *editable)
{
	return editable;
}

static char *spin_editable_get_complete_text(GtkEditable *editable)
{
	return g_strdup(gtk_editable_get_text(editable));
}

static void spin_editable_init(GtkEditableInterface *iface)
{
	iface->get_text = spin_editable_get_text;
	iface->do_insert_text = spin_editable_do_insert_text;
	iface->do_delete_text = spin_editable_do_delete_text;
	iface->get_selection_bounds = spin_editable_get_selection_bounds;
	iface->set_selection_bounds = spin_editable_set_selection_bounds;
	iface->get_delegate = spin_editable_get_delegate;
	iface->get_complete_text = spin_editable_get_complete_text;
}

/* ------------------------------------------------------------------ */
/* Properties                                                          */
/* ------------------------------------------------------------------ */

static void gtk_spin_button_set_property(GObject *object, guint prop_id, const GValue *value,
					 GParamSpec *pspec)
{
	GtkSpinButton *self = GTK_SPIN_BUTTON(object);
	GtkSpinButtonPrivate *priv = spin_priv(self);
	(void)pspec;
	switch (prop_id) {
	case PROP_SPIN_ADJUSTMENT:
		spin_set_adjustment_internal(self, g_value_get_object(value));
		break;
	case PROP_SPIN_CLIMB_RATE:
		priv->climb_rate = g_value_get_double(value);
		break;
	case PROP_SPIN_DIGITS:
		gtk_spin_button_set_digits(self, g_value_get_uint(value));
		break;
	case PROP_SPIN_SNAP_TO_TICKS:
		gtk_spin_button_set_snap_to_ticks(self, g_value_get_boolean(value));
		break;
	case PROP_SPIN_NUMERIC:
		gtk_spin_button_set_numeric(self, g_value_get_boolean(value));
		break;
	case PROP_SPIN_WRAP:
		gtk_spin_button_set_wrap(self, g_value_get_boolean(value));
		break;
	case PROP_SPIN_UPDATE_POLICY:
		gtk_spin_button_set_update_policy(self, (GtkSpinButtonUpdatePolicy)g_value_get_int(value));
		break;
	case PROP_SPIN_VALUE:
		gtk_spin_button_set_value(self, g_value_get_double(value));
		break;
	case PROP_SPIN_ACTIVATES_DEFAULT:
		gtk_spin_button_set_activates_default(self, g_value_get_boolean(value));
		break;
	case PROP_SPIN_TEXT:
		spin_set_text_internal(self, g_value_get_string(value), TRUE);
		break;
	case PROP_SPIN_EDITABLE:
		priv->editable = g_value_get_boolean(value) != FALSE;
		gtk_widget_queue_draw(GTK_WIDGET(self));
		break;
	case PROP_SPIN_WIDTH_CHARS:
		priv->width_chars = g_value_get_int(value);
		gtk_widget_queue_resize(GTK_WIDGET(self));
		break;
	case PROP_SPIN_XALIGN:
		priv->xalign = g_value_get_float(value);
		gtk_widget_queue_draw(GTK_WIDGET(self));
		break;
	case PROP_SPIN_ORIENTATION:
		priv->orientation = (GtkOrientation)g_value_get_int(value);
		gtk_widget_queue_resize(GTK_WIDGET(self));
		break;
	case PROP_SPIN_MAX_WIDTH_CHARS:
		priv->max_width_chars = g_value_get_int(value);
		gtk_widget_queue_resize(GTK_WIDGET(self));
		break;
	case PROP_SPIN_ENABLE_UNDO:
		priv->enable_undo = g_value_get_boolean(value) != FALSE;
		break;
	case PROP_SPIN_INPUT_INTERCEPTOR:
		g_object_set_data(G_OBJECT(self), DTK_EDITABLE_INPUT_INTERCEPTOR_KEY,
				  g_value_get_object(value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

static void gtk_spin_button_get_property(GObject *object, guint prop_id, GValue *value,
					 GParamSpec *pspec)
{
	GtkSpinButton *self = GTK_SPIN_BUTTON(object);
	GtkSpinButtonPrivate *priv = spin_priv(self);
	(void)pspec;
	switch (prop_id) {
	case PROP_SPIN_ADJUSTMENT:
		g_value_set_object(value, priv->adjustment);
		break;
	case PROP_SPIN_CLIMB_RATE:
		g_value_set_double(value, priv->climb_rate);
		break;
	case PROP_SPIN_DIGITS:
		g_value_set_uint(value, priv->digits);
		break;
	case PROP_SPIN_SNAP_TO_TICKS:
		g_value_set_boolean(value, priv->snap_to_ticks);
		break;
	case PROP_SPIN_NUMERIC:
		g_value_set_boolean(value, priv->numeric);
		break;
	case PROP_SPIN_WRAP:
		g_value_set_boolean(value, priv->wrap);
		break;
	case PROP_SPIN_UPDATE_POLICY:
		g_value_set_int(value, (int)priv->update_policy);
		break;
	case PROP_SPIN_VALUE:
		g_value_set_double(value, gtk_adjustment_get_value(priv->adjustment));
		break;
	case PROP_SPIN_ACTIVATES_DEFAULT:
		g_value_set_boolean(value, priv->activates_default);
		break;
	case PROP_SPIN_TEXT:
		g_value_set_string(value, priv->text ? priv->text : "");
		break;
	case PROP_SPIN_EDITABLE:
		g_value_set_boolean(value, priv->editable);
		break;
	case PROP_SPIN_WIDTH_CHARS:
		g_value_set_int(value, priv->width_chars);
		break;
	case PROP_SPIN_XALIGN:
		g_value_set_float(value, priv->xalign);
		break;
	case PROP_SPIN_ORIENTATION:
		g_value_set_int(value, (int)priv->orientation);
		break;
	case PROP_SPIN_MAX_WIDTH_CHARS:
		g_value_set_int(value, priv->max_width_chars);
		break;
	case PROP_SPIN_ENABLE_UNDO:
		g_value_set_boolean(value, priv->enable_undo);
		break;
	case PROP_SPIN_INPUT_INTERCEPTOR:
		g_value_set_object(value,
				   g_object_get_data(G_OBJECT(self),
						     DTK_EDITABLE_INPUT_INTERCEPTOR_KEY));
		break;
	case PROP_SPIN_CURSOR_POSITION: {
		int start = 0, end = 0;
		gtk_editable_get_selection_bounds(GTK_EDITABLE(self), &start, &end);
		g_value_set_int(value, end);
		break;
	}
	case PROP_SPIN_SELECTION_BOUND: {
		int start = 0, end = 0;
		gtk_editable_get_selection_bounds(GTK_EDITABLE(self), &start, &end);
		g_value_set_int(value, start);
		break;
	}
	case PROP_SPIN_COMPLETE_TEXT: {
		char *text = gtk_editable_get_complete_text(GTK_EDITABLE(self));
		g_value_take_string(value, text);
		break;
	}
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
		break;
	}
}

/* ------------------------------------------------------------------ */
/* Layout and painting                                                 */
/* ------------------------------------------------------------------ */

static int spin_button_width(void)
{
	return 20;
}

static gboolean spin_is_flat(GtkWidget *widget)
{
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	return css && css->background == 0 && css->border_width == 0;
}

static void gtk_spin_button_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
				    int *minimum, int *natural, int *minimum_baseline,
				    int *natural_baseline)
{
	(void)for_size;
	GtkSpinButtonPrivate *priv = spin_priv(GTK_SPIN_BUTTON(widget));
	if (spin_is_flat(widget)) {
		int tw = 0, th = 0;
		if (priv->text && *priv->text)
			dtk_widget_measure_text(widget, priv->text, &tw, &th);
		if (orientation == GTK_ORIENTATION_HORIZONTAL) {
			int min = tw + 72;
			int nat = tw + 72 + 16;
			*minimum = min;
			*natural = nat;
		} else {
			int h = MAX(30, th);
			*minimum = h;
			*natural = h;
		}
		if (minimum_baseline)
			*minimum_baseline = -1;
		if (natural_baseline)
			*natural_baseline = -1;
		return;
	}
	int pl = 8, pr = 8, pt = 6, pb = 6;
	dtk_wx_padding(widget, 8, 8, 6, 6, &pl, &pr, &pt, &pb);
	int floor_w = 60, floor_h = 34;
	dtk_wx_min_size(widget, 60, 34, &floor_w, &floor_h);
	int tw = 0, th = 0;
	if (priv->text && *priv->text)
		dtk_widget_measure_text(widget, priv->text, &tw, &th);
	int wc_w = 0;
	if (priv->width_chars > 0) {
		int cw = 0, ch = 0;
		dtk_widget_measure_text(widget, "0", &cw, &ch);
		wc_w = priv->width_chars * cw;
	}
	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		int min = MAX(floor_w, wc_w + pl + pr + spin_button_width() + 4);
		int nat = MAX(wc_w, tw) + pl + pr + spin_button_width() + 4;
		if (nat < min)
			nat = min;
		*minimum = min;
		*natural = nat;
	} else {
		int h = th + pt + pb;
		if (h < floor_h)
			h = floor_h;
		*minimum = h;
		*natural = h;
	}
	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void spin_snapshot_flat(GtkWidget *widget, GtkSnapshot *snapshot,
			       GtkSpinButtonPrivate *priv, float w, float h)
{
	const DtkStyle *style = dtk_style_get();
	guint32 circle_bg = dtk_style_token_color("dtk_spin_button_bg",
						  style->button_bg);
	GdkRGBA fg;
	gtk_widget_get_color(widget, &fg);
	guint32 fg_argb = dtk_rgba_to_argb(&fg);
	const float btn = 30.0f;
	const float gap = 10.0f;
	const float right = 2.0f;
	float b1x = w - right - btn - gap - btn;
	float b2x = w - right - btn;
	float by = roundf((h - btn) * 0.5f);
	if (b1x < 0.0f)
		b1x = 0.0f;
	dtk_wx_draw_rounded(snapshot, b1x, by, btn, btn, btn * 0.5f, circle_bg);
	dtk_wx_draw_rounded(snapshot, b2x, by, btn, btn, btn * 0.5f, circle_bg);
	float c1x = b1x + btn * 0.5f;
	float c1y = by + btn * 0.5f;
	float c2x = b2x + btn * 0.5f;
	float c2y = by + btn * 0.5f;
	/* Minus and plus symbols. */
	dtk_wx_draw_rounded(snapshot, c1x - 5.0f, c1y - 1.0f, 10.0f, 2.0f, 1.0f, fg_argb);
	dtk_wx_draw_rounded(snapshot, c2x - 5.0f, c2y - 1.0f, 10.0f, 2.0f, 1.0f, fg_argb);
	dtk_wx_draw_rounded(snapshot, c2x - 1.0f, c2y - 5.0f, 2.0f, 10.0f, 1.0f, fg_argb);
	const char *text = priv->text ? priv->text : "";
	int tw = 0, th = 0;
	if (*text)
		dtk_widget_measure_text(widget, text, &tw, &th);
	float text_right = b1x - 16.0f;
	float text_x = text_right - (float)tw;
	if (text_x < 0.0f)
		text_x = 0.0f;
	float text_y = roundf((h - (float)th) * 0.5f);
	if (*text) {
		graphene_rect_t clip = GRAPHENE_RECT_INIT(0.0f, 0.0f,
							   text_right > 0.0f ? text_right : 0.0f, h);
		gtk_snapshot_push_clip(snapshot, &clip);
		dtk_widget_append_text(widget, snapshot, text, &fg, text_x, text_y);
		gtk_snapshot_pop(snapshot);
	}
}

static void gtk_spin_button_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	GtkSpinButton *self = GTK_SPIN_BUTTON(widget);
	GtkSpinButtonPrivate *priv = spin_priv(self);
	const DtkStyle *style = dtk_style_get();
	GtkStateFlags state = gtk_widget_get_state_flags(widget);
	gboolean insensitive = !gtk_widget_is_sensitive(widget) ||
			       (state & GTK_STATE_FLAG_INSENSITIVE) != 0;
	gboolean focused = (state & GTK_STATE_FLAG_FOCUSED) != 0;
	float w = (float)gtk_widget_get_width(widget);
	float h = (float)gtk_widget_get_height(widget);
	if (w <= 0.0f || h <= 0.0f)
		return;
	if (spin_is_flat(widget)) {
		spin_snapshot_flat(widget, snapshot, priv, w, h);
		return;
	}
	guint32 bg = insensitive ? style->button_disabled_bg : style->button_bg;
	guint32 border = insensitive ? style->button_disabled_border :
				      (focused ? style->accent : style->button_border);
	dtk_wx_paint_box(widget, snapshot, (float)style->radius, bg, border);
	int pl = 8, pr = 8, pt = 6, pb = 6;
	dtk_wx_padding(widget, 8, 8, 6, 6, &pl, &pr, &pt, &pb);
	int btn_w = spin_button_width();
	float inner_x = (float)pl;
	float inner_y = (float)pt;
	float inner_h = h - (float)(pt + pb);
	float text_w = w - (float)(pl + pr + btn_w + 4);
	if (text_w < 0.0f)
		text_w = 0.0f;
	if (inner_h <= 0.0f)
		return;

	const char *text = priv->text ? priv->text : "";
	int tw = 0, th = 0;
	if (*text)
		dtk_widget_measure_text(widget, text, &tw, &th);
	float text_x = inner_x;
	if (tw <= (int)text_w)
		text_x = inner_x + roundf(((float)text_w - (float)tw) * priv->xalign);
	if (tw > (int)text_w && priv->cursor > 0) {
		char *prefix = g_strndup(text, (gsize)priv->cursor);
		int px = 0, ph = 0;
		dtk_widget_measure_text(widget, prefix, &px, &ph);
		g_free(prefix);
		float off = (float)px - text_w + 2.0f;
		if (off < 0.0f)
			off = 0.0f;
		if (off > (float)(tw - (int)text_w))
			off = (float)(tw - (int)text_w);
		text_x -= off;
	}
	float text_y = inner_y + roundf((inner_h - (float)th) * 0.5f);
	if (text_y < inner_y)
		text_y = inner_y;

	GdkRGBA color;
	gtk_widget_get_color(widget, &color);
	if (insensitive)
		color.alpha *= 0.6f;
	float cursor_x = text_x;
	if (priv->cursor > 0) {
		char *prefix = g_strndup(text, (gsize)priv->cursor);
		int px = 0, ph = 0;
		dtk_widget_measure_text(widget, prefix, &px, &ph);
		g_free(prefix);
		cursor_x += (float)px;
	}
	graphene_rect_t text_clip = GRAPHENE_RECT_INIT(inner_x, inner_y, text_w, inner_h);
	gtk_snapshot_push_clip(snapshot, &text_clip);
	if (*text) {
		if (spin_has_selection(priv)) {
			char *pre = g_strndup(text, (gsize)priv->sel_start);
			char *sel = g_strndup(text + priv->sel_start,
					      (gsize)(priv->sel_end - priv->sel_start));
			int x0 = 0, x1 = 0, dummy = 0;
			dtk_widget_measure_text(widget, pre, &x0, &dummy);
			dtk_widget_measure_text(widget, sel, &x1, &dummy);
			g_free(pre);
			g_free(sel);
			GdkRGBA sc = dtk_wx_rgba(style->accent);
			sc.alpha = 0.40f;
			gtk_snapshot_append_color(snapshot, &sc,
						  &GRAPHENE_RECT_INIT(text_x + (float)x0, text_y,
								      (float)(x1 - x0), (float)th));
		}
		dtk_widget_append_text(widget, snapshot, text, &color, text_x, text_y);
	}
	if (focused && priv->editable) {
		float ch = inner_h - 4.0f;
		if (ch < 8.0f)
			ch = inner_h;
		gtk_snapshot_append_color(snapshot, &color,
					  &GRAPHENE_RECT_INIT(cursor_x, inner_y + 2.0f, 2.0f, ch));
	}
	gtk_snapshot_pop(snapshot);

	/* Up/down button glyphs on the right. */
	float bx = w - (float)(pl + pr ? pr : 0) - (float)btn_w;
	if (bx < 0.0f)
		bx = 0.0f;
	float half = inner_h * 0.5f;
	GdkRGBA glyph = color;
	glyph.alpha *= 0.8f;
	int gw = 0, gh = 0;
	dtk_widget_measure_text(widget, "^", &gw, &gh);
	float gx = bx + (float)(btn_w - gw) * 0.5f;
	dtk_widget_append_text(widget, snapshot, "^", &glyph, gx,
			       inner_y + half * 0.25f);
	dtk_widget_append_text(widget, snapshot, "v", &glyph, gx,
			       inner_y + half + half * 0.25f);
}

/* ------------------------------------------------------------------ */
/* Input                                                               */
/* ------------------------------------------------------------------ */

static gboolean spin_key_handler(GtkWidget *widget, GdkEvent *event, gpointer data)
{
	(void)data;
	GtkSpinButton *self = GTK_SPIN_BUTTON(widget);
	GtkSpinButtonPrivate *priv = spin_priv(self);
	if (gdk_event_get_event_type(event) != GDK_KEY_PRESS)
		return FALSE;
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	guint keyval = gdk_key_event_get_keyval(event);
	GdkModifierType modifiers = gdk_event_get_modifier_state(event);
	if (modifiers & GDK_ALT_MASK)
		return FALSE;
	if (keyval == GDK_KEY_Up || keyval == GDK_KEY_KP_Up) {
		gtk_spin_button_update(self);
		gtk_spin_button_spin(self, GTK_SPIN_STEP_FORWARD, 1.0);
		return TRUE;
	}
	if (keyval == GDK_KEY_Down || keyval == GDK_KEY_KP_Down) {
		gtk_spin_button_update(self);
		gtk_spin_button_spin(self, GTK_SPIN_STEP_BACKWARD, 1.0);
		return TRUE;
	}
	if (keyval == GDK_KEY_Page_Up) {
		gtk_spin_button_update(self);
		if (modifiers & GDK_CONTROL_MASK)
			gtk_spin_button_spin(self, GTK_SPIN_END, 1.0);
		else
			gtk_spin_button_spin(self, GTK_SPIN_PAGE_FORWARD, 1.0);
		return TRUE;
	}
	if (keyval == GDK_KEY_Page_Down) {
		gtk_spin_button_update(self);
		if (modifiers & GDK_CONTROL_MASK)
			gtk_spin_button_spin(self, GTK_SPIN_HOME, 1.0);
		else
			gtk_spin_button_spin(self, GTK_SPIN_PAGE_BACKWARD, 1.0);
		return TRUE;
	}
	if ((modifiers & GDK_CONTROL_MASK) && keyval == GDK_KEY_Home) {
		gtk_spin_button_spin(self, GTK_SPIN_HOME, 1.0);
		return TRUE;
	}
	if ((modifiers & GDK_CONTROL_MASK) && keyval == GDK_KEY_End) {
		gtk_spin_button_spin(self, GTK_SPIN_END, 1.0);
		return TRUE;
	}
	if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter) {
		gboolean was_edited = TRUE;
		(void)was_edited;
		gtk_spin_button_update(self);
		g_signal_emit(self, spin_signals[SIG_SPIN_ACTIVATE], 0);
		return TRUE;
	}
	if (keyval == GDK_KEY_Escape) {
		spin_output_text(self);
		return TRUE;
	}
	if (keyval == GDK_KEY_Tab || keyval == GDK_KEY_ISO_Left_Tab)
		return FALSE;
	const char *text = priv->text ? priv->text : "";
	int len = (int)strlen(text);
	if ((modifiers & GDK_CONTROL_MASK) && (keyval == 'a' || keyval == 'A')) {
		if (len > 0) {
			priv->sel_start = 0;
			priv->sel_end = len;
			priv->cursor = len;
		} else {
			priv->cursor = 0;
			spin_clear_selection(priv);
		}
		gtk_widget_queue_draw(widget);
		return TRUE;
	}
	switch (keyval) {
	case GDK_KEY_Left:
		if (spin_has_selection(priv) && priv->sel_start < priv->cursor)
			priv->cursor = priv->sel_start;
		else
			priv->cursor = spin_utf8_prev(text, priv->cursor);
		spin_clear_selection(priv);
		gtk_widget_queue_draw(widget);
		return TRUE;
	case GDK_KEY_Right:
		if (spin_has_selection(priv) && priv->sel_end > priv->cursor)
			priv->cursor = priv->sel_end;
		else
			priv->cursor = spin_utf8_next(text, len, priv->cursor);
		spin_clear_selection(priv);
		gtk_widget_queue_draw(widget);
		return TRUE;
	case GDK_KEY_Home:
		priv->cursor = 0;
		spin_clear_selection(priv);
		gtk_widget_queue_draw(widget);
		return TRUE;
	case GDK_KEY_End:
		priv->cursor = len;
		spin_clear_selection(priv);
		gtk_widget_queue_draw(widget);
		return TRUE;
	case GDK_KEY_BackSpace: {
		if (!priv->editable)
			return TRUE;
		if (spin_has_selection(priv)) {
			int start = priv->sel_start, end = priv->sel_end;
			gboolean changed = FALSE;
			spin_replace_range(self, start, end, "", 0, &changed);
		} else if (priv->cursor > 0) {
			int start = spin_utf8_prev(text, priv->cursor);
			int cursor = priv->cursor;
			gboolean changed = FALSE;
			spin_replace_range(self, start, cursor, "", 0, &changed);
			priv->cursor = start;
		}
		gtk_widget_queue_draw(widget);
		return TRUE;
	}
	case GDK_KEY_Delete: {
		if (!priv->editable)
			return TRUE;
		if (spin_has_selection(priv)) {
			int start = priv->sel_start, end = priv->sel_end;
			gboolean changed = FALSE;
			spin_replace_range(self, start, end, "", 0, &changed);
		} else if (priv->cursor < len) {
			int end = spin_utf8_next(text, len, priv->cursor);
			int cursor = priv->cursor;
			gboolean changed = FALSE;
			spin_replace_range(self, cursor, end, "", 0, &changed);
			priv->cursor = cursor;
		}
		gtk_widget_queue_draw(widget);
		return TRUE;
	}
	default:
		break;
	}
	if (keyval < 0x20 || keyval == 0x7f || keyval > 0x10ffff)
		return FALSE;
	if (modifiers & (GDK_CONTROL_MASK | GDK_ALT_MASK))
		return TRUE;
	if (!priv->editable)
		return TRUE;
	char encoded[5];
	int enc_len = spin_encode((gunichar)keyval, encoded);
	if (enc_len <= 0)
		return FALSE;
	if (priv->numeric && keyval < 0x80 &&
	    !spin_numeric_char_allowed(text, priv->cursor, (char)keyval))
		return TRUE;
	int start = spin_has_selection(priv) ? priv->sel_start : priv->cursor;
	int end = spin_has_selection(priv) ? priv->sel_end : priv->cursor;
	gboolean changed = FALSE;
	spin_replace_range(self, start, end, encoded, enc_len, &changed);
	gtk_widget_queue_draw(widget);
	return TRUE;
}

static gboolean gtk_spin_button_pointer_press(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	if (!gtk_widget_contains(widget, x, y))
		return FALSE;
	gtk_widget_grab_focus(widget);
	GtkSpinButton *self = GTK_SPIN_BUTTON(widget);
	int w = gtk_widget_get_width(widget);
	const DtkCssStyle *css = dtk_widget_get_css_style(widget);
	int pr = css->padding_right > 0 ? css->padding_right : 8;
	int btn_x = w - pr - spin_button_width();
	if (x >= (double)btn_x) {
		int h = gtk_widget_get_height(widget);
		if (y < (double)(h / 2))
			gtk_spin_button_spin(self, GTK_SPIN_STEP_FORWARD, 1.0);
		else
			gtk_spin_button_spin(self, GTK_SPIN_STEP_BACKWARD, 1.0);
	} else {
		GtkSpinButtonPrivate *priv = spin_priv(self);
		priv->cursor = priv->text ? (int)strlen(priv->text) : 0;
		spin_clear_selection(priv);
		gtk_widget_queue_draw(widget);
	}
	return TRUE;
}

static gboolean gtk_spin_button_pointer_release(GtkWidget *widget, double x, double y)
{
	if (!gtk_widget_is_sensitive(widget))
		return FALSE;
	return gtk_widget_contains(widget, x, y);
}

/* ------------------------------------------------------------------ */
/* GObject lifecycle                                                   */
/* ------------------------------------------------------------------ */

static void gtk_spin_button_dispose(GObject *object)
{
	GtkSpinButton *self = GTK_SPIN_BUTTON(object);
	GtkSpinButtonPrivate *priv = spin_priv(self);
	if (priv->adjustment) {
		if (priv->changed_handler)
			g_signal_handler_disconnect(priv->adjustment, priv->changed_handler);
		if (priv->value_handler)
			g_signal_handler_disconnect(priv->adjustment, priv->value_handler);
		priv->changed_handler = 0;
		priv->value_handler = 0;
		g_clear_object(&priv->adjustment);
	}
	G_OBJECT_CLASS(gtk_spin_button_parent_class)->dispose(object);
}

static void gtk_spin_button_finalize(GObject *object)
{
	GtkSpinButtonPrivate *priv = spin_priv(GTK_SPIN_BUTTON(object));
	g_free(priv->text);
	priv->text = NULL;
	G_OBJECT_CLASS(gtk_spin_button_parent_class)->finalize(object);
}

static void gtk_spin_button_class_init(GtkSpinButtonClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
	object_class->set_property = gtk_spin_button_set_property;
	object_class->get_property = gtk_spin_button_get_property;
	object_class->dispose = gtk_spin_button_dispose;
	object_class->finalize = gtk_spin_button_finalize;
	widget_class->measure = gtk_spin_button_measure;
	widget_class->snapshot = gtk_spin_button_snapshot;
	widget_class->pointer_press = gtk_spin_button_pointer_press;
	widget_class->pointer_release = gtk_spin_button_pointer_release;
	gtk_widget_class_set_css_name(widget_class, "spinbutton");

	spin_props[PROP_SPIN_ADJUSTMENT] =
		g_param_spec_object("adjustment", "Adjustment", "The adjustment", GTK_TYPE_ADJUSTMENT,
				    G_PARAM_READWRITE);
	spin_props[PROP_SPIN_CLIMB_RATE] =
		g_param_spec_double("climb-rate", "Climb rate", "Climb rate", 0.0, 1e9, 0.0,
				    G_PARAM_READWRITE);
	spin_props[PROP_SPIN_DIGITS] =
		g_param_spec_uint("digits", "Digits", "Decimal digits", 0, 20, 0, G_PARAM_READWRITE);
	spin_props[PROP_SPIN_SNAP_TO_TICKS] =
		g_param_spec_boolean("snap-to-ticks", "Snap to ticks", "Snap to ticks", FALSE,
				     G_PARAM_READWRITE);
	spin_props[PROP_SPIN_NUMERIC] =
		g_param_spec_boolean("numeric", "Numeric", "Numeric input only", FALSE,
				     G_PARAM_READWRITE);
	spin_props[PROP_SPIN_WRAP] =
		g_param_spec_boolean("wrap", "Wrap", "Wrap around", FALSE, G_PARAM_READWRITE);
	spin_props[PROP_SPIN_UPDATE_POLICY] =
		g_param_spec_int("update-policy", "Update policy", "Update policy", 0, 1,
				 GTK_UPDATE_ALWAYS, G_PARAM_READWRITE);
	spin_props[PROP_SPIN_VALUE] =
		g_param_spec_double("value", "Value", "Current value", -1e300, 1e300, 0.0,
				    G_PARAM_READWRITE);
	spin_props[PROP_SPIN_ACTIVATES_DEFAULT] =
		g_param_spec_boolean("activates-default", "Activates default",
				     "Activate default on Enter", FALSE, G_PARAM_READWRITE);
	spin_props[PROP_SPIN_TEXT] =
		g_param_spec_string("text", "Text", "Entry text", "", G_PARAM_READWRITE);
	spin_props[PROP_SPIN_EDITABLE] =
		g_param_spec_boolean("editable", "Editable", "Whether text is editable", TRUE,
				     G_PARAM_READWRITE);
	spin_props[PROP_SPIN_WIDTH_CHARS] =
		g_param_spec_int("width-chars", "Width chars", "Width in characters", -1, 10000, -1,
				 G_PARAM_READWRITE);
	spin_props[PROP_SPIN_XALIGN] =
		g_param_spec_float("xalign", "X align", "Horizontal alignment", 0.0f, 1.0f, 0.0f,
				   G_PARAM_READWRITE);
	spin_props[PROP_SPIN_ORIENTATION] =
		g_param_spec_int("orientation", "Orientation", "Orientation", 0, 1,
			 GTK_ORIENTATION_HORIZONTAL, G_PARAM_READWRITE);
	spin_props[PROP_SPIN_MAX_WIDTH_CHARS] =
		g_param_spec_int("max-width-chars", "Max width chars", "Maximum width in chars",
				 -1, 10000, -1, G_PARAM_READWRITE);
	spin_props[PROP_SPIN_ENABLE_UNDO] =
		g_param_spec_boolean("enable-undo", "Enable undo", "Enable undo", FALSE,
				     G_PARAM_READWRITE);
	spin_props[PROP_SPIN_INPUT_INTERCEPTOR] =
		g_param_spec_object("input-interceptor", "Input interceptor",
				    "Input interceptor", GTK_TYPE_WIDGET, G_PARAM_READWRITE);
	spin_props[PROP_SPIN_CURSOR_POSITION] =
		g_param_spec_int("cursor-position", "Cursor position", "Cursor position", 0,
				 G_MAXINT, 0, G_PARAM_READABLE);
	spin_props[PROP_SPIN_SELECTION_BOUND] =
		g_param_spec_int("selection-bound", "Selection bound", "Selection bound", 0,
				 G_MAXINT, 0, G_PARAM_READABLE);
	spin_props[PROP_SPIN_COMPLETE_TEXT] =
		g_param_spec_string("complete-text", "Complete text", "Complete text", "",
				    G_PARAM_READABLE);
	g_object_class_install_properties(object_class, N_SPIN_PROPS, spin_props);

	spin_signals[SIG_SPIN_CHANGED] =
		g_signal_new("changed", GTK_TYPE_SPIN_BUTTON, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
			     G_TYPE_NONE, 0);
	spin_signals[SIG_SPIN_VALUE_CHANGED] =
		g_signal_new("value-changed", GTK_TYPE_SPIN_BUTTON, G_SIGNAL_RUN_LAST, 0, NULL,
			     NULL, NULL, G_TYPE_NONE, 0);
	spin_signals[SIG_SPIN_OUTPUT] =
		g_signal_new("output", GTK_TYPE_SPIN_BUTTON, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
			     G_TYPE_BOOLEAN, 0);
	spin_signals[SIG_SPIN_INPUT] =
		g_signal_new("input", GTK_TYPE_SPIN_BUTTON, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
			     G_TYPE_INT, 1, G_TYPE_POINTER);
	spin_signals[SIG_SPIN_ACTIVATE] =
		g_signal_new("activate", GTK_TYPE_SPIN_BUTTON,
			     G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION, 0, NULL, NULL, NULL, G_TYPE_NONE,
			     0);
	spin_signals[SIG_SPIN_WRAPPED] =
		g_signal_new("wrapped", GTK_TYPE_SPIN_BUTTON, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
			     G_TYPE_NONE, 0);
}

static void gtk_spin_button_init(GtkSpinButton *self)
{
	GtkSpinButtonPrivate *priv = spin_priv(self);
	priv->climb_rate = 0.0;
	priv->digits = 0;
	priv->width_chars = -1;
	priv->max_width_chars = -1;
	priv->xalign = 0.0f;
	priv->orientation = GTK_ORIENTATION_HORIZONTAL;
	priv->update_policy = GTK_UPDATE_ALWAYS;
	priv->numeric = FALSE;
	priv->wrap = FALSE;
	priv->snap_to_ticks = FALSE;
	priv->activates_default = FALSE;
	priv->editable = TRUE;
	priv->enable_undo = FALSE;
	priv->text = g_strdup("");
	priv->cursor = 0;
	priv->sel_start = -1;
	priv->sel_end = -1;
	gtk_widget_set_can_focus(GTK_WIDGET(self), TRUE);
	dtk_widget_set_key_handler(GTK_WIDGET(self), spin_key_handler, NULL);
	spin_set_adjustment_internal(self, NULL);
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

void gtk_spin_button_configure(GtkSpinButton *spin_button, GtkAdjustment *adjustment,
			       double climb_rate, guint digits)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkSpinButtonPrivate *priv = spin_priv(spin_button);
	if (adjustment)
		spin_set_adjustment_internal(spin_button, adjustment);
	if (priv->climb_rate != climb_rate) {
		priv->climb_rate = climb_rate;
		g_object_notify_by_pspec(G_OBJECT(spin_button), spin_props[PROP_SPIN_CLIMB_RATE]);
	}
	if (priv->digits != digits) {
		priv->digits = digits > 20 ? 20 : digits;
		g_object_notify_by_pspec(G_OBJECT(spin_button), spin_props[PROP_SPIN_DIGITS]);
	}
	spin_output_text(spin_button);
	gtk_widget_queue_resize(GTK_WIDGET(spin_button));
}

GtkWidget *gtk_spin_button_new(GtkAdjustment *adjustment, double climb_rate, guint digits)
{
	GtkSpinButton *spin = g_object_new(GTK_TYPE_SPIN_BUTTON, NULL);
	gtk_spin_button_configure(spin, adjustment, climb_rate, digits);
	return GTK_WIDGET(spin);
}

GtkWidget *gtk_spin_button_new_with_range(double min, double max, double step)
{
	g_return_val_if_fail(min <= max, NULL);
	g_return_val_if_fail(step != 0.0, NULL);
	GtkSpinButton *spin = g_object_new(GTK_TYPE_SPIN_BUTTON, NULL);
	GtkAdjustment *adjustment = gtk_adjustment_new(min, min, max, step, 10.0 * step, 0.0);
	int digits;
	if (fabs(step) >= 1.0)
		digits = 0;
	else
		digits = (int)fabs(floor(log10(fabs(step))));
	if (digits > 20)
		digits = 20;
	gtk_spin_button_configure(spin, adjustment, step, (guint)digits);
	g_object_unref(adjustment);
	gtk_spin_button_set_numeric(spin, TRUE);
	return GTK_WIDGET(spin);
}

void gtk_spin_button_set_activates_default(GtkSpinButton *spin_button, gboolean activates_default)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkSpinButtonPrivate *priv = spin_priv(spin_button);
	if (priv->activates_default == (activates_default != FALSE))
		return;
	priv->activates_default = activates_default != FALSE;
	g_object_notify_by_pspec(G_OBJECT(spin_button), spin_props[PROP_SPIN_ACTIVATES_DEFAULT]);
}

gboolean gtk_spin_button_get_activates_default(GtkSpinButton *spin_button)
{
	g_return_val_if_fail(GTK_IS_SPIN_BUTTON(spin_button), FALSE);
	return spin_priv(spin_button)->activates_default;
}

void gtk_spin_button_set_adjustment(GtkSpinButton *spin_button, GtkAdjustment *adjustment)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	g_return_if_fail(adjustment == NULL || GTK_IS_ADJUSTMENT(adjustment));
	spin_set_adjustment_internal(spin_button, adjustment);
}

GtkAdjustment *gtk_spin_button_get_adjustment(GtkSpinButton *spin_button)
{
	g_return_val_if_fail(GTK_IS_SPIN_BUTTON(spin_button), NULL);
	return spin_priv(spin_button)->adjustment;
}

void gtk_spin_button_set_digits(GtkSpinButton *spin_button, guint digits)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	if (digits > 20)
		digits = 20;
	GtkSpinButtonPrivate *priv = spin_priv(spin_button);
	if (priv->digits == digits)
		return;
	priv->digits = digits;
	g_object_notify_by_pspec(G_OBJECT(spin_button), spin_props[PROP_SPIN_DIGITS]);
	spin_output_text(spin_button);
	gtk_widget_queue_resize(GTK_WIDGET(spin_button));
}

guint gtk_spin_button_get_digits(GtkSpinButton *spin_button)
{
	g_return_val_if_fail(GTK_IS_SPIN_BUTTON(spin_button), 0);
	return spin_priv(spin_button)->digits;
}

void gtk_spin_button_set_increments(GtkSpinButton *spin_button, double step, double page)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkAdjustment *adj = spin_priv(spin_button)->adjustment;
	gtk_adjustment_configure(adj, gtk_adjustment_get_value(adj),
				 gtk_adjustment_get_lower(adj), gtk_adjustment_get_upper(adj), step,
				 page, gtk_adjustment_get_page_size(adj));
}

void gtk_spin_button_get_increments(GtkSpinButton *spin_button, double *step, double *page)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkAdjustment *adj = spin_priv(spin_button)->adjustment;
	if (step)
		*step = gtk_adjustment_get_step_increment(adj);
	if (page)
		*page = gtk_adjustment_get_page_increment(adj);
}

void gtk_spin_button_set_range(GtkSpinButton *spin_button, double min, double max)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkSpinButtonPrivate *priv = spin_priv(spin_button);
	GtkAdjustment *adj = priv->adjustment;
	double value = gtk_adjustment_get_value(adj);
	if (max < min)
		max = min;
	if (value < min)
		value = min;
	if (value > max)
		value = max;
	gtk_adjustment_configure(adj, value, min, max, gtk_adjustment_get_step_increment(adj),
				 gtk_adjustment_get_page_increment(adj),
				 gtk_adjustment_get_page_size(adj));
	spin_output_text(spin_button);
}

void gtk_spin_button_get_range(GtkSpinButton *spin_button, double *min, double *max)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkAdjustment *adj = spin_priv(spin_button)->adjustment;
	if (min)
		*min = gtk_adjustment_get_lower(adj);
	if (max)
		*max = gtk_adjustment_get_upper(adj);
}

double gtk_spin_button_get_value(GtkSpinButton *spin_button)
{
	g_return_val_if_fail(GTK_IS_SPIN_BUTTON(spin_button), 0.0);
	return gtk_adjustment_get_value(spin_priv(spin_button)->adjustment);
}

int gtk_spin_button_get_value_as_int(GtkSpinButton *spin_button)
{
	g_return_val_if_fail(GTK_IS_SPIN_BUTTON(spin_button), 0);
	double val = gtk_spin_button_get_value(spin_button);
	return (int)(val < 0 ? val - 0.5 : val + 0.5);
}

void gtk_spin_button_set_value(GtkSpinButton *spin_button, double value)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkSpinButtonPrivate *priv = spin_priv(spin_button);
	double old = gtk_adjustment_get_value(priv->adjustment);
	if (fabs(value - old) > 1e-9)
		gtk_adjustment_set_value(priv->adjustment, value);
	else
		spin_output_text(spin_button);
}

void gtk_spin_button_set_update_policy(GtkSpinButton *spin_button,
				       GtkSpinButtonUpdatePolicy policy)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkSpinButtonPrivate *priv = spin_priv(spin_button);
	if (priv->update_policy == policy)
		return;
	priv->update_policy = policy;
	g_object_notify_by_pspec(G_OBJECT(spin_button), spin_props[PROP_SPIN_UPDATE_POLICY]);
}

GtkSpinButtonUpdatePolicy gtk_spin_button_get_update_policy(GtkSpinButton *spin_button)
{
	g_return_val_if_fail(GTK_IS_SPIN_BUTTON(spin_button), GTK_UPDATE_ALWAYS);
	return spin_priv(spin_button)->update_policy;
}

void gtk_spin_button_set_numeric(GtkSpinButton *spin_button, gboolean numeric)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkSpinButtonPrivate *priv = spin_priv(spin_button);
	if (priv->numeric == (numeric != FALSE))
		return;
	priv->numeric = numeric != FALSE;
	g_object_notify_by_pspec(G_OBJECT(spin_button), spin_props[PROP_SPIN_NUMERIC]);
}

gboolean gtk_spin_button_get_numeric(GtkSpinButton *spin_button)
{
	g_return_val_if_fail(GTK_IS_SPIN_BUTTON(spin_button), FALSE);
	return spin_priv(spin_button)->numeric;
}

void gtk_spin_button_spin(GtkSpinButton *spin_button, GtkSpinType direction, double increment)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkSpinButtonPrivate *priv = spin_priv(spin_button);
	GtkAdjustment *adj = priv->adjustment;
	double lower = gtk_adjustment_get_lower(adj);
	double upper = gtk_adjustment_get_upper(adj);
	double value = gtk_adjustment_get_value(adj);
	double diff = 0.0;
	gboolean wrapped = FALSE;
	switch (direction) {
	case GTK_SPIN_STEP_FORWARD:
		diff = gtk_adjustment_get_step_increment(adj);
		break;
	case GTK_SPIN_STEP_BACKWARD:
		diff = -gtk_adjustment_get_step_increment(adj);
		break;
	case GTK_SPIN_PAGE_FORWARD:
		diff = gtk_adjustment_get_page_increment(adj);
		break;
	case GTK_SPIN_PAGE_BACKWARD:
		diff = -gtk_adjustment_get_page_increment(adj);
		break;
	case GTK_SPIN_HOME:
		diff = lower - value;
		break;
	case GTK_SPIN_END:
		diff = upper - value;
		break;
	case GTK_SPIN_USER_DEFINED:
		diff = increment;
		break;
	default:
		return;
	}
	if (direction == GTK_SPIN_HOME) {
		gtk_spin_button_set_value(spin_button, lower);
		return;
	}
	if (direction == GTK_SPIN_END) {
		gtk_spin_button_set_value(spin_button, upper);
		return;
	}
	double new_value = value + diff;
	if (priv->wrap) {
		if (diff > 0 && new_value > upper + 1e-9) {
			new_value = lower;
			wrapped = TRUE;
		} else if (diff < 0 && new_value < lower - 1e-9) {
			new_value = upper;
			wrapped = TRUE;
		}
	} else if (new_value > upper) {
		new_value = upper;
	} else if (new_value < lower) {
		new_value = lower;
	}
	if (fabs(new_value - value) > 1e-9)
		gtk_adjustment_set_value(adj, new_value);
	else
		spin_output_text(spin_button);
	if (wrapped)
		g_signal_emit(spin_button, spin_signals[SIG_SPIN_WRAPPED], 0);
}

void gtk_spin_button_set_wrap(GtkSpinButton *spin_button, gboolean wrap)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkSpinButtonPrivate *priv = spin_priv(spin_button);
	if (priv->wrap == (wrap != FALSE))
		return;
	priv->wrap = wrap != FALSE;
	g_object_notify_by_pspec(G_OBJECT(spin_button), spin_props[PROP_SPIN_WRAP]);
}

gboolean gtk_spin_button_get_wrap(GtkSpinButton *spin_button)
{
	g_return_val_if_fail(GTK_IS_SPIN_BUTTON(spin_button), FALSE);
	return spin_priv(spin_button)->wrap;
}

void gtk_spin_button_set_snap_to_ticks(GtkSpinButton *spin_button, gboolean snap_to_ticks)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkSpinButtonPrivate *priv = spin_priv(spin_button);
	if (priv->snap_to_ticks == (snap_to_ticks != FALSE))
		return;
	priv->snap_to_ticks = snap_to_ticks != FALSE;
	g_object_notify_by_pspec(G_OBJECT(spin_button), spin_props[PROP_SPIN_SNAP_TO_TICKS]);
}

gboolean gtk_spin_button_get_snap_to_ticks(GtkSpinButton *spin_button)
{
	g_return_val_if_fail(GTK_IS_SPIN_BUTTON(spin_button), FALSE);
	return spin_priv(spin_button)->snap_to_ticks;
}

void gtk_spin_button_set_climb_rate(GtkSpinButton *spin_button, double climb_rate)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkSpinButtonPrivate *priv = spin_priv(spin_button);
	if (priv->climb_rate == climb_rate)
		return;
	priv->climb_rate = climb_rate;
	g_object_notify_by_pspec(G_OBJECT(spin_button), spin_props[PROP_SPIN_CLIMB_RATE]);
}

double gtk_spin_button_get_climb_rate(GtkSpinButton *spin_button)
{
	g_return_val_if_fail(GTK_IS_SPIN_BUTTON(spin_button), 0.0);
	return spin_priv(spin_button)->climb_rate;
}

void gtk_spin_button_update(GtkSpinButton *spin_button)
{
	g_return_if_fail(GTK_IS_SPIN_BUTTON(spin_button));
	GtkSpinButtonPrivate *priv = spin_priv(spin_button);
	double val = gtk_adjustment_get_value(priv->adjustment);
	gint ret = FALSE;
	g_signal_emit(spin_button, spin_signals[SIG_SPIN_INPUT], 0, &val, &ret);
	gboolean error = FALSE;
	if (ret == FALSE) {
		if (!spin_default_input(spin_button, &val))
			error = TRUE;
	} else if (ret == GTK_INPUT_ERROR) {
		error = TRUE;
	}
	double lower = gtk_adjustment_get_lower(priv->adjustment);
	double upper = gtk_adjustment_get_upper(priv->adjustment);
	if (priv->update_policy == GTK_UPDATE_ALWAYS) {
		if (isnan(val))
			val = lower;
		if (val < lower)
			val = lower;
		else if (val > upper)
			val = upper;
	} else if (priv->update_policy == GTK_UPDATE_IF_VALID) {
		if (error || val < lower || val > upper) {
			/* Restore the current value's text. */
			spin_output_text(spin_button);
			return;
		}
	}
	if (priv->snap_to_ticks)
		spin_snap_value(spin_button, val);
	else
		gtk_spin_button_set_value(spin_button, val);
	/* Ensure the text reflects the committed value even if unchanged. */
	spin_output_text(spin_button);
}
