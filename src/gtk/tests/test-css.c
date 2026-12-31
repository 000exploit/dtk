/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * CSS/theme engine tests for DTK.
 *
 * The top-level canonical snippet intentionally uses only upstream GTK 4.24
 * public API so this same file can also be compiled/linked against system
 * GTK (meson target compat-gtk-css-system-gtk4 with -DDTK_CSS_COMPAT_PROBE).
 * The full test body depends on DTK internals (computed style inspection and
 * headless pixel hooks) and is only built in DTK mode.
 */
#include <gtk/gtk.h>

#include <stdio.h>
#include <string.h>

/* Canonical GTK4 styling flow: provider -> display -> widgets. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
void dtk_css_compat_probe(GdkDisplay *display, GtkWidget *widget)
{
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_data(provider,
					"button { background-color: #3584e4; }\n"
					"button.accent { color: #ffffff; }\n",
					-1);
	gtk_css_provider_load_from_string(provider,
					  "button { background-color: #1c6dd0; }\n"
					  "window { background-color: #242424; }\n");
	gtk_style_context_add_provider_for_display(display, GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	if (widget) {
		gtk_widget_add_css_class(widget, "accent");
		gtk_widget_set_name(widget, "dtk_css_probe");
		(void)gtk_widget_get_name(widget);
		gtk_widget_remove_css_class(widget, "accent");
	}
	gtk_style_context_remove_provider_for_display(display, GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
}
#pragma GCC diagnostic pop

#ifdef DTK_CSS_COMPAT_PROBE
int main(int argc, char **argv)
{
	(void)argv;
	/* Reference the probe so the linker validates every GTK4 symbol. */
	if (argc == 12345)
		dtk_css_compat_probe(NULL, NULL);
	return 0;
}
#else

#include <gdk/gdkheadless.h>
#include "gdk-private.h"
#include <math.h>

#include "gtkcss-private.h"
#include "gtk-private.h"

/* Legacy layout/CSS expectations use the un-compacted default density even
 * for tiny test surfaces; opt these windows out of automatic compact mode. */
static GtkWidget *dtk_test_window_new(void)
{
	GtkWidget *window = gtk_window_new();
	dtk_window_set_auto_compact_enabled(GTK_WINDOW(window), FALSE);
	return window;
}
#define gtk_window_new() dtk_test_window_new()

static int failures;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

#define CHECK_U32(actual, expected) \
	do { \
		guint32 _a = (actual), _e = (expected); \
		if (_a != _e) { \
			fprintf(stderr, "FAIL %s:%d: got 0x%08x expected 0x%08x (%s)\n", \
				__FILE__, __LINE__, _a, _e, #actual); \
			failures++; \
		} \
	} while (0)

static guint32 pixel_at(GdkSurface *surface, int x, int y)
{
	const guint8 *pixels = NULL;
	int w = 0, h = 0, stride = 0;
	if (!gdk_headless_surface_get_pixels(surface, &pixels, &w, &h, &stride))
		return 0;
	if (x < 0 || y < 0 || x >= w || y >= h)
		return 0;
	return *(const guint32 *)(const void *)(pixels + (gsize)y * stride + (gsize)x * 4);
}

static gboolean pixel_is(GdkSurface *surface, int x, int y, guint32 expected)
{
	guint32 got = pixel_at(surface, x, y);
	if (got != expected) {
		fprintf(stderr, "FAIL pixel (%d,%d): got 0x%08x expected 0x%08x\n", x, y, got,
			expected);
		failures++;
		return FALSE;
	}
	return TRUE;
}

static GtkCssProvider *load_provider(const char *css)
{
	GtkCssProvider *provider = gtk_css_provider_new();
	GError *error = NULL;
	if (!gtk_css_provider_load_from_string_full(provider, css, &error)) {
		fprintf(stderr, "FAIL provider load: %s\n",
			error ? error->message : "unknown error");
		failures++;
		g_clear_error(&error);
	}
	return provider;
}

static void add_provider(GtkCssProvider *provider, guint priority)
{
	gtk_style_context_add_provider_for_display(gdk_display_get_default(),
						   GTK_STYLE_PROVIDER(provider), priority);
}

static void remove_provider(GtkCssProvider *provider)
{
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
}

static GtkWidget *make_window_tree(GtkWidget **out_box, GtkWidget **out_label,
				   GtkWidget **out_button)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 300, 200);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	GtkWidget *label = gtk_label_new("Hello");
	GtkWidget *button = gtk_button_new_with_label("OK");
	gtk_box_append(GTK_BOX(box), label);
	gtk_box_append(GTK_BOX(box), button);
	gtk_window_set_child(GTK_WINDOW(window), box);
	if (out_box)
		*out_box = box;
	if (out_label)
		*out_label = label;
	if (out_button)
		*out_button = button;
	return window;
}

/* ------------------------------------------------------------------ */
/* 1. Parser, cascade, priority, specificity, source order, !important */
/* ------------------------------------------------------------------ */

/* Provider registration must work before any GDK display exists. */
static void test_pre_display_provider(void)
{
	GtkCssProvider *provider = gtk_css_provider_new();
	GError *error = NULL;
	CHECK(gtk_css_provider_load_from_string_full(provider,
						      "label { color: #123456; }\n"
						      "window { --pad: 7px; }\n"
						      "label.varpad { padding: var(--pad); }\n",
						      &error));
	CHECK(error == NULL);
	gtk_style_context_add_provider_for_display(NULL, GTK_STYLE_PROVIDER(provider),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	GtkWidget *label = gtk_label_new("pre");
	g_object_ref_sink(label);
	CHECK_U32(dtk_widget_get_css_style(label)->color, 0xff123456u);
	gtk_widget_add_css_class(label, "varpad");
	/* No display/window yet, so window custom property isn't inherited. */
	CHECK(dtk_widget_get_css_style(label)->padding_top == 0);
	g_object_unref(label);
	gtk_style_context_remove_provider_for_display(NULL, GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
}

static void test_parser_and_cascade(void)
{
	GtkWidget *box = NULL, *button = NULL;
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 200, 100);
	box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	button = gtk_button_new_with_label("B");
	gtk_box_append(GTK_BOX(box), button);
	gtk_window_set_child(GTK_WINDOW(window), box);

	/* Property coverage + shorthands + important + provider priority. */
	GtkCssProvider *low = load_provider(
		"button {\n"
		"  background-color: #222222;\n"
		"  border-color: #00ff00 !important;\n"
		"  padding: 4px 5px 6px 7px;\n"
		"  min-width: 10px;\n"
		"  min-height: 11px;\n"
		"  border-radius: 3px;\n"
		"  opacity: 0.5;\n"
		"}\n");
	GtkCssProvider *high = load_provider(
		"button {\n"
		"  background-color: #111111;\n"
		"  border-color: #0000ff;\n"
		"  border-width: 2px;\n"
		"}\n"
		"button.special { background-color: #030303; }\n"
		".special { background-color: #020202; }\n"
		"button { background-color: #010101; }\n"
		"#named { background-color: #040404; }\n"
		"button.special.later { background-color: #050505; }\n");
	add_provider(low, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION - 100);
	add_provider(high, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

	const DtkCssStyle *style = dtk_widget_get_css_style(button);
	CHECK_U32(style->background, 0xff010101u); /* later high-priority same spec */
	CHECK_U32(style->border_color, 0xff00ff00u); /* important beats priority */
	CHECK(style->border_width == 2);
	CHECK(style->padding_top == 4 && style->padding_right == 5 &&
	      style->padding_bottom == 6 && style->padding_left == 7);
	CHECK(style->min_width == 10 && style->min_height == 11);
	CHECK(fabsf(style->radius - 3.0f) < 0.01f);
	CHECK(fabsf(style->opacity - 0.5f) < 0.01f);

	gtk_widget_add_css_class(button, "special");
	style = dtk_widget_get_css_style(button);
	CHECK_U32(style->background, 0xff030303u); /* button.special > .special/button */

	/* Higher specificity but earlier in the provider still wins. */
	gtk_widget_add_css_class(button, "later");
	style = dtk_widget_get_css_style(button);
	CHECK_U32(style->background, 0xff050505u);
	gtk_widget_remove_css_class(button, "later");

	/* #id beats classes. */
	gtk_widget_set_name(button, "named");
	style = dtk_widget_get_css_style(button);
	CHECK_U32(style->background, 0xff040404u);
	gtk_widget_set_name(button, NULL);
	gtk_widget_remove_css_class(button, "special");
	style = dtk_widget_get_css_style(button);
	CHECK_U32(style->background, 0xff010101u);

	/* Same priority: later added provider wins; removal falls back. */
	GtkCssProvider *pa = load_provider("button { background-color: #0a0a0a; }");
	GtkCssProvider *pb = load_provider("button { background-color: #0b0b0b; }");
	add_provider(pa, GTK_STYLE_PROVIDER_PRIORITY_USER);
	add_provider(pb, GTK_STYLE_PROVIDER_PRIORITY_USER);
	style = dtk_widget_get_css_style(button);
	CHECK_U32(style->background, 0xff0b0b0bu);
	remove_provider(pb);
	style = dtk_widget_get_css_style(button);
	CHECK_U32(style->background, 0xff0a0a0au);
	remove_provider(pa);

	/* Removing high priority provider falls back to lower priority one. */
	remove_provider(high);
	style = dtk_widget_get_css_style(button);
	CHECK_U32(style->background, 0xff222222u); /* low normal background */
	CHECK_U32(style->border_color, 0xff00ff00u); /* low important border */
	remove_provider(low);

	/* Defaults restored. */
	style = dtk_widget_get_css_style(button);
	CHECK_U32(style->background, 0xff393939u);
	CHECK_U32(style->border_color, 0xff1b1b1bu);
	CHECK(style->padding_top == 4 && style->padding_right == 17);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* 2. Selectors: type, class, id, state, combinators, lists             */
/* ------------------------------------------------------------------ */

static void test_selectors(void)
{
	GtkWidget *box = NULL, *button = NULL;
	GtkWidget *window = make_window_tree(NULL, NULL, &button);
	box = gtk_window_get_child(GTK_WINDOW(window));
	GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *button2 = gtk_button_new_with_label("B2");
	GtkWidget *label = gtk_label_new("L");
	GtkWidget *nested_label = gtk_label_new("NL");
	gtk_box_append(GTK_BOX(inner), button2);
	gtk_box_append(GTK_BOX(inner), nested_label);
	gtk_box_append(GTK_BOX(box), inner);
	gtk_box_append(GTK_BOX(box), label);

	GtkCssProvider *provider = load_provider(
		"window > box > button { background-color: #112233; border-radius: 5px; }\n"
		"window box button { border-color: #010203; }\n"
		"window > box > box > button { border-color: #040506; }\n"
		"window > box > label { color: #abcdef; }\n"
		"button.a.b { background-color: #334455; }\n"
		"button.a:hover { background-color: #445566; }\n"
		"button.b:active { background-color: #556677; }\n"
		"button:disabled { background-color: #778899; }\n"
		"button:focus { border-color: #aabbcc; }\n"
		"button:checked, button:selected { border-color: #bbccdd; }\n"
		"button:backdrop { border-color: #ddeeff; }\n"
		"button:dir(rtl) { border-color: #123123; }\n"
		"#myid { border-color: #456456; }\n"
		"window:root { border-radius: 3px; }\n"
		"box > button:not(:disabled) { padding-left: 9px; }\n"
		"label:first-child { min-height: 11px; }\n"
		"label:last-child { min-width: 13px; }\n"
		"box > label:only-child { min-width: 17px; }\n");
	add_provider(provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

	const DtkCssStyle *b1 = dtk_widget_get_css_style(button);
	CHECK_U32(b1->background, 0xff112233u); /* child combinator direct */
	CHECK(fabsf(b1->radius - 5.0f) < 0.01f);
	CHECK_U32(b1->border_color, 0xff010203u); /* descendant */

	const DtkCssStyle *b2 = dtk_widget_get_css_style(button2);
	CHECK_U32(b2->background, 0xff393939u); /* not direct child of outer box */
	CHECK_U32(b2->border_color, 0xff040506u); /* window box > box > button */

	const DtkCssStyle *lab = dtk_widget_get_css_style(label);
	CHECK_U32(lab->color, 0xffabcdefu); /* window box > label */
	const DtkCssStyle *nested = dtk_widget_get_css_style(nested_label);
	CHECK_U32(nested->color, 0xffeeeeecu); /* inherits window fg; not direct child */

	/* Multiple classes and compound selectors. */
	gtk_widget_add_css_class(button, "a");
	gtk_widget_add_css_class(button, "b");
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff334455u);
	/* :hover via state flags, specificity (0,2,1) later wins */
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_PRELIGHT, FALSE);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff445566u);
	gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_PRELIGHT);
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_ACTIVE, FALSE);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff556677u);
	gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_ACTIVE);
	gtk_widget_remove_css_class(button, "a");
	gtk_widget_remove_css_class(button, "b");

	/* id selector */
	gtk_widget_set_name(button, "myid");
	CHECK_U32(dtk_widget_get_css_style(button)->border_color, 0xff456456u);
	gtk_widget_set_name(button, NULL);
	CHECK_U32(dtk_widget_get_css_style(button)->border_color, 0xff010203u);

	/* State pseudo-classes on plain button */
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_FOCUSED, FALSE);
	CHECK_U32(dtk_widget_get_css_style(button)->border_color, 0xffaabbccu);
	gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_FOCUSED);
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_CHECKED, FALSE);
	CHECK_U32(dtk_widget_get_css_style(button)->border_color, 0xffbbccddu);
	gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_CHECKED);
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_SELECTED, FALSE);
	CHECK_U32(dtk_widget_get_css_style(button)->border_color, 0xffbbccddu);
	gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_SELECTED);
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_BACKDROP, FALSE);
	CHECK_U32(dtk_widget_get_css_style(button)->border_color, 0xffddeeffu);
	gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_BACKDROP);
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_DIR_RTL, FALSE);
	gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_DIR_LTR);
	CHECK_U32(dtk_widget_get_css_style(button)->border_color, 0xff123123u);
	gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_DIR_RTL);
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_DIR_LTR, FALSE);
	gtk_widget_set_sensitive(button, FALSE);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff778899u);
	gtk_widget_set_sensitive(button, TRUE);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff112233u);

	remove_provider(provider);
	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* 3. Inheritance, custom properties, var(), @define-color, calc()      */
/* ------------------------------------------------------------------ */

static void test_inheritance_variables_calc(void)
{
	GtkWidget *box = NULL, *button = NULL, *label = NULL;
	GtkWidget *window = make_window_tree(&box, &label, &button);

	GtkWidget *label_inherit = gtk_label_new("I");
	gtk_widget_add_css_class(label_inherit, "inherit-color");
	gtk_widget_set_parent(label_inherit, window);
	GtkWidget *label_initial = gtk_label_new("N");
	gtk_widget_add_css_class(label_initial, "initial-color");
	gtk_widget_set_parent(label_initial, window);
	GtkWidget *label_initial_bg = gtk_label_new("B");
	gtk_widget_add_css_class(label_initial_bg, "initial-bg");
	gtk_widget_set_parent(label_initial_bg, window);
	GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *inner_label = gtk_label_new("IN");
	gtk_box_append(GTK_BOX(inner), inner_label);
	gtk_box_append(GTK_BOX(box), inner);

	GtkCssProvider *provider = load_provider(
		"@define-color brand #123456;\n"
		"@define-color derived @brand;\n"
		"window {\n"
		"  color: #abcdef;\n"
		"  --pad: calc(4px + 2px * 2);\n"
		"  --fg: @brand;\n"
		"}\n"
		"label {\n"
		"  color: var(--fg);\n"
		"  background-color: @derived;\n"
		"  padding: var(--pad, 1px);\n"
		"  min-width: calc((10px + 5px) * 2);\n"
		"}\n"
		"box {\n"
		"  color: var(--fg, #ff0000);\n"
		"  padding: calc(var(--pad) + 1px);\n"
		"}\n"
		"box inner-box { --pad: 2px; }\n"
		"button {\n"
		"  background-color: var(--missing, #00ff00);\n"
		"  color: var(--fg, #ff00ff);\n"
		"  border-radius: calc(2px * 3);\n"
		"  opacity: calc(0.25 * 2);\n"
		"}\n"
		"label.inherit-color { color: inherit; background-color: initial; }\n"
		"label.initial-color { color: initial; }\n"
		"label.initial-bg { background-color: #ff0000; }\n"
		"label.initial-bg { background-color: initial; }\n");
	add_provider(provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

	const DtkCssStyle *ws = dtk_widget_get_css_style(window);
	CHECK_U32(ws->color, 0xffabcdefu);

	const DtkCssStyle *bs = dtk_widget_get_css_style(button);
	CHECK_U32(bs->background, 0xff00ff00u);
	CHECK_U32(bs->color, 0xff123456u);
	CHECK(fabsf(bs->radius - 6.0f) < 0.01f);
	CHECK(fabsf(bs->opacity - 0.5f) < 0.01f);

	const DtkCssStyle *ls = dtk_widget_get_css_style(label);
	CHECK_U32(ls->color, 0xff123456u);
	CHECK_U32(ls->background, 0xff123456u);
	CHECK(ls->padding_top == 8 && ls->padding_right == 8 &&
	      ls->padding_bottom == 8 && ls->padding_left == 8);
	CHECK(ls->min_width == 30);

	const DtkCssStyle *boxs = dtk_widget_get_css_style(box);
	CHECK_U32(boxs->color, 0xff123456u);
	CHECK(boxs->padding_top == 9 && boxs->padding_left == 9);

	/* Custom property override on inner box. */
	gtk_widget_set_css_name(inner, "inner-box");
	const DtkCssStyle *inner_label_style = dtk_widget_get_css_style(inner_label);
	/* inner-box sets --pad: 2px, so its child label inherits 2px. */
	CHECK(inner_label_style->padding_top == 2);

	const DtkCssStyle *inherit_s = dtk_widget_get_css_style(label_inherit);
	CHECK_U32(inherit_s->color, 0xffabcdefu);
	CHECK_U32(inherit_s->background, 0x00000000u);

	const DtkCssStyle *initial_s = dtk_widget_get_css_style(label_initial);
	CHECK_U32(initial_s->color, 0xffffffffu);

	const DtkCssStyle *initial_bg_s = dtk_widget_get_css_style(label_initial_bg);
	CHECK_U32(initial_bg_s->background, 0x00000000u);

	/* Resolve named colors through providers. */
	guint32 argb = 0;
	CHECK(dtk_css_lookup_named_color("brand", &argb));
	CHECK_U32(argb, 0xff123456u);
	CHECK(dtk_css_lookup_named_color("derived", &argb));
	CHECK_U32(argb, 0xff123456u);

	remove_provider(provider);
	gtk_window_destroy(GTK_WINDOW(window));

	/* A child with no declaration of its own inherits its parent color. */
	GtkWidget *w2 = gtk_window_new();
	GtkWidget *b2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *l2 = gtk_label_new("inherit");
	gtk_box_append(GTK_BOX(b2), l2);
	gtk_window_set_child(GTK_WINDOW(w2), b2);
	GtkCssProvider *inh = load_provider(
		"window { color: #224466; }\n"
		"box { color: #336699; }\n");
	add_provider(inh, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	CHECK_U32(dtk_widget_get_css_style(l2)->color, 0xff336699u);
	remove_provider(inh);
	CHECK_U32(dtk_widget_get_css_style(l2)->color, 0xffeeeeecu);
	gtk_window_destroy(GTK_WINDOW(w2));
}

/* ------------------------------------------------------------------ */
/* 4. Color syntax coverage                                            */
/* ------------------------------------------------------------------ */

static void check_color_css(const char *value, guint32 expected)
{
	GtkWidget *button = gtk_button_new_with_label("C");
	g_object_ref_sink(button);
	gtk_widget_set_name(button, "c");

	char *css = g_strdup_printf(
		"#c { background-color: %s; border-color: %s; color: %s; }\n",
		value, value, value);
	GtkCssProvider *provider = load_provider(css);
	g_free(css);
	add_provider(provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

	const DtkCssStyle *style = dtk_widget_get_css_style(button);
	if (style->background != expected || style->border_color != expected ||
	    style->color != expected) {
		fprintf(stderr,
			"FAIL color %s: bg=0x%08x border=0x%08x color=0x%08x expected 0x%08x\n",
			value, style->background, style->border_color, style->color,
			expected);
		failures++;
	}

	remove_provider(provider);
	g_object_unref(button);
}

static void test_colors(void)
{
	check_color_css("#f00", 0xffff0000u);
	check_color_css("#0f08", 0x8800ff00u);
	check_color_css("#112233", 0xff112233u);
	check_color_css("#11223344", 0x44112233u);
	check_color_css("rgb(255, 0, 0)", 0xffff0000u);
	check_color_css("rgba(255, 0, 0, 0.25)", 0x40ff0000u);
	check_color_css("rgb(100%, 0%, 50%)", 0xffff0080u);
	check_color_css("rgb(255 0 0 / 25%)", 0x40ff0000u);
	check_color_css("orange", 0xffffa500u);
	check_color_css("darkgray", 0xffa9a9a9u);
	check_color_css("grey", 0xff808080u);
	check_color_css("transparent", 0x00000000u);
	check_color_css("alpha(#ff0000, 0.25)", 0x40ff0000u);
	check_color_css("alpha(rgba(0, 255, 0, 1), 50%)", 0x8000ff00u);
	check_color_css("shade(#ff0000, 0.5)", 0xff602020u);
	check_color_css("darker(#ffffff)", 0xffb2b2b2u);
	check_color_css("lighter(#000000)", 0xff000000u);
	check_color_css("mix(#ff0000, #0000ff, 0.5)", 0xff800080u);
	check_color_css("shade(alpha(#ff0000, 0.5), 0.5)", 0x80602020u);
}

/* ------------------------------------------------------------------ */
/* 5. Error handling and file loads                                    */
/* ------------------------------------------------------------------ */

static void test_errors(void)
{
	GtkCssProvider *provider = gtk_css_provider_new();
	GError *error = NULL;

	/* Unterminated declaration block. */
	CHECK(!gtk_css_provider_load_from_string_full(provider, "button { color: red;", &error));
	CHECK(error != NULL);
	CHECK(g_error_matches(error, GTK_CSS_PROVIDER_ERROR, GTK_CSS_PROVIDER_ERROR_SYNTAX));
	CHECK(error && strstr(error->message, "line") != NULL);
	CHECK(error && strstr(error->message, "column") != NULL);
	g_clear_error(&error);

	/* Missing '{' after selector. */
	CHECK(!gtk_css_provider_load_from_string_full(provider,
						      "button color: red; }", &error));
	CHECK(error != NULL);
	g_clear_error(&error);

	/* Unexpected lone '}'. */
	CHECK(!gtk_css_provider_load_from_string_full(provider, "}", &error));
	CHECK(error != NULL);
	g_clear_error(&error);

	/* Unterminated comment. */
	CHECK(!gtk_css_provider_load_from_string_full(provider, "/* never ends", &error));
	CHECK(error != NULL);
	CHECK(error && strstr(error->message, "line") != NULL);
	g_clear_error(&error);

	/* Invalid single declaration is skipped; the rest still applies. */
	CHECK(gtk_css_provider_load_from_string_full(
		provider,
		"button { color red; background-color: #112233; padding: 5px; }",
		&error));
	CHECK(error == NULL);
	GtkWidget *button = gtk_button_new_with_label("E");
	g_object_ref_sink(button);
	add_provider(provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	const DtkCssStyle *style = dtk_widget_get_css_style(button);
	CHECK_U32(style->background, 0xff112233u);
	CHECK(style->padding_top == 5 && style->padding_left == 5);
	CHECK_U32(style->color, 0xffeeeeecu); /* invalid declaration skipped */
	remove_provider(provider);
	provider = NULL;

	/* Invalid value keeps the previous value and does not fail the load. */
	GtkCssProvider *p2 = gtk_css_provider_new();
	CHECK(gtk_css_provider_load_from_data_full(
		p2, "button { background-color: notacolor; border-radius: 4px; }", -1,
		&error));
	CHECK(error == NULL);
	add_provider(p2, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	style = dtk_widget_get_css_style(button);
	CHECK_U32(style->background, 0xff393939u);
	CHECK(fabsf(style->radius - 4.0f) < 0.01f);
	remove_provider(p2);

	/* File loads: valid temp file then missing file. */
	const char *path = "/tmp/opencode/dtk-css-test.css";
	FILE *f = fopen(path, "wb");
	CHECK(f != NULL);
	if (f) {
		fputs("button { background-color: #654321; }\n", f);
		fclose(f);
	}
	GtkCssProvider *p3 = gtk_css_provider_new();
	CHECK(gtk_css_provider_load_from_path_full(p3, path, &error));
	CHECK(error == NULL);
	add_provider(p3, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff654321u);
	remove_provider(p3);
	p3 = NULL;

	GtkCssProvider *p4 = gtk_css_provider_new();
	CHECK(!gtk_css_provider_load_from_path_full(p4, "/tmp/opencode/does-not-exist.css",
						    &error));
	CHECK(error != NULL);
	g_clear_error(&error);
	/* Failed file load clears previous content. */
	GFile *file = g_file_new_for_path(path);
	CHECK(gtk_css_provider_load_from_file_full(p4, file, &error));
	CHECK(error == NULL);
	char *text = gtk_css_provider_to_string(p4);
	CHECK(text && strstr(text, "#654321") != NULL);
	g_free(text);
	g_object_unref(file);
	remove(path);

	/* void upstream APIs accept data and keep to_string source. */
	gtk_css_provider_load_from_data(p4, "label { color: #010203; }", -1);
	text = gtk_css_provider_to_string(p4);
	CHECK(text && strstr(text, "#010203") != NULL);
	g_free(text);
	g_object_unref(p4);
	g_object_unref(button);
}

/* ------------------------------------------------------------------ */
/* 6. Default theme + rendering + reload + class/state redraw          */
/* ------------------------------------------------------------------ */

static void test_rendering_and_reload(void)
{
	GtkWidget *box = NULL, *label = NULL, *button = NULL;
	GtkWidget *window = make_window_tree(&box, &label, &button);
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 240);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
	GdkDisplay *display = gdk_surface_get_display(surface);
	gdk_display_sync(display);

	/* Default theme computed values + pixels. */
	const DtkCssStyle *ws = dtk_widget_get_css_style(window);
	CHECK_U32(ws->background, 0xff353535u);
	CHECK_U32(ws->color, 0xffeeeeecu);
	const DtkCssStyle *bs = dtk_widget_get_css_style(button);
	CHECK_U32(bs->background, 0xff393939u);
	CHECK_U32(bs->border_color, 0xff1b1b1bu);
	CHECK(bs->border_width == 1);
	CHECK(fabsf(bs->radius - 5.0f) < 0.01f);
	CHECK(bs->padding_top == 4 && bs->padding_left == 17);
	CHECK(bs->min_width == 16 && bs->min_height == 26);
	const DtkCssStyle *ls = dtk_widget_get_css_style(label);
	CHECK_U32(ls->color, 0xffeeeeecu);
	CHECK_U32(ls->background, 0x00000000u);
	const DtkCssStyle *boxs = dtk_widget_get_css_style(box);
	CHECK_U32(boxs->background, 0x00000000u);

	pixel_is(surface, 310, 230, 0xff353535u);
	graphene_rect_t b;
	CHECK(gtk_widget_compute_bounds(button, window, &b));
	int bx = (int)b.origin.x, by = (int)b.origin.y;
	int bw = (int)b.size.width, bh = (int)b.size.height;
	CHECK(bw >= 16 && bh >= 34);
	/* Rounded corner shows window background, interior shows gradient bg. */
	pixel_is(surface, bx, by, 0xff353535u);
	pixel_is(surface, bx + 6, by + 6, 0xff393939u);
	pixel_is(surface, bx + bw / 2, by, 0xff1b1b1bu);

	/* Button default state colors. */
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_PRELIGHT, FALSE);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff313131u);
	CHECK_U32(dtk_widget_get_css_style(button)->border_color, 0xff1b1b1bu);
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_ACTIVE, FALSE);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff232323u);
	CHECK_U32(dtk_widget_get_css_style(button)->border_color, 0xff1b1b1bu);
	gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_ACTIVE);
	gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_PRELIGHT);
	gtk_widget_set_sensitive(button, FALSE);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff323232u);
	CHECK_U32(dtk_widget_get_css_style(button)->border_color, 0xff202020u);
	CHECK_U32(dtk_widget_get_css_style(button)->color, 0xff919190u);
	gtk_widget_set_sensitive(button, TRUE);
	gtk_widget_add_css_class(button, "suggested-action");
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff15539eu);
	gtk_widget_remove_css_class(button, "suggested-action");
	gtk_widget_add_css_class(button, "destructive-action");
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xffb2161du);
	gtk_widget_remove_css_class(button, "destructive-action");
	gtk_widget_add_css_class(button, "flat");
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0x00000000u);
	CHECK(dtk_widget_get_css_style(button)->border_width == 0);
	gtk_widget_remove_css_class(button, "flat");
	gdk_display_sync(display);

	/* Custom CSS: window, label color+bg, button bg/border/radius/padding. */
	GtkCssProvider *provider = load_provider(
		"window { background-color: #102030; }\n"
		"label { color: #ff0000; background-color: #00ff00; }\n"
		"button { background-color: #112233; background-image: none; "
		"border: 2px solid #445566; border-radius: 0; padding: 4px; }\n");
	add_provider(provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	gdk_display_sync(display);

	pixel_is(surface, 310, 230, 0xff102030u);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff112233u);
	CHECK_U32(dtk_widget_get_css_style(button)->border_color, 0xff445566u);
	CHECK(dtk_widget_get_css_style(button)->border_width == 2);
	CHECK(fabsf(dtk_widget_get_css_style(button)->radius) < 0.01f);
	CHECK(dtk_widget_get_css_style(button)->padding_top == 4);
	CHECK_U32(dtk_widget_get_css_style(label)->color, 0xffff0000u);
	CHECK_U32(dtk_widget_get_css_style(label)->background, 0xff00ff00u);

	CHECK(gtk_widget_compute_bounds(button, window, &b));
	bx = (int)b.origin.x;
	by = (int)b.origin.y;
	/* Square border at corner, button background inside. */
	pixel_is(surface, bx, by, 0xff445566u);
	pixel_is(surface, bx + 3, by + 3, 0xff112233u);
	/* Label background green (label spans full width) and red text pixels. */
	graphene_rect_t lb;
	CHECK(gtk_widget_compute_bounds(label, window, &lb));
	int lx = (int)lb.origin.x, ly = (int)lb.origin.y;
	pixel_is(surface, lx + 300, ly + 2, 0xff00ff00u);
	int red_pixels = 0;
	for (int y = ly; y < ly + (int)lb.size.height; y++) {
		for (int x = lx + 120; x < lx + 200; x++) {
			guint32 p = pixel_at(surface, x, y);
			guint32 r = (p >> 16) & 0xff, g = (p >> 8) & 0xff, bl = p & 0xff;
			if (r > 200 && g < 50 && bl < 50)
				red_pixels++;
		}
	}
	CHECK(red_pixels > 0);

	/* Reload provider in place (invalidates cache, repaints, relayouts). */
	CHECK(gtk_css_provider_load_from_string_full(
		provider,
		"button { background-color: #0000ff; background-image: none; "
		"border: 1px solid #00ff00; border-radius: 8px; padding: 10px 18px; }\n"
		"window { background-color: #242424; }\n"
		"label { color: #ffffff; background-color: transparent; }\n",
		NULL));
	gdk_display_sync(display);
	pixel_is(surface, 310, 230, 0xff242424u);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff0000ffu);
	CHECK_U32(dtk_widget_get_css_style(button)->border_color, 0xff00ff00u);
	CHECK(gtk_widget_compute_bounds(button, window, &b));
	bx = (int)b.origin.x;
	by = (int)b.origin.y;
	pixel_is(surface, bx + 6, by + 6, 0xff0000ffu);
	pixel_is(surface, bx, by, 0xff242424u); /* rounded corner restored */

	/* Per-corner radii render independently: only the top-right corner is
	 * rounded, the other three stay square. */
	CHECK(gtk_css_provider_load_from_string_full(
		provider,
		"button { background-color: #0000ff; background-image: none; "
		"border: none; border-radius: 0 16px 0 0; padding: 10px 18px; }\n"
		"window { background-color: #242424; }\n"
		"label { color: #ffffff; background-color: transparent; }\n",
		NULL));
	gdk_display_sync(display);
	CHECK(gtk_widget_compute_bounds(button, window, &b));
	bx = (int)b.origin.x;
	by = (int)b.origin.y;
	int bw2 = (int)b.size.width, bh2 = (int)b.size.height;
	CHECK(bw2 > 32 && bh2 > 32);
	pixel_is(surface, bx, by, 0xff0000ffu); /* top-left square */
	pixel_is(surface, bx + bw2 - 1, by, 0xff242424u); /* top-right rounded */
	pixel_is(surface, bx, by + bh2 - 1, 0xff0000ffu); /* bottom-left square */
	pixel_is(surface, bx + bw2 - 1, by + bh2 - 1, 0xff0000ffu); /* bottom-right square */
	CHECK(gtk_css_provider_load_from_string_full(
		provider,
		"button { background-color: #0000ff; background-image: none; "
		"border: 1px solid #00ff00; border-radius: 8px; padding: 10px 18px; }\n"
		"window { background-color: #242424; }\n"
		"label { color: #ffffff; background-color: transparent; }\n",
		NULL));
	gdk_display_sync(display);

	/* Remove provider: default looks return. */
	remove_provider(provider);
	gdk_display_sync(display);
	pixel_is(surface, 310, 230, 0xff353535u);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff393939u);
	CHECK(gtk_widget_compute_bounds(button, window, &b));
	bx = (int)b.origin.x;
	by = (int)b.origin.y;
	pixel_is(surface, bx + 6, by + 6, 0xff393939u);

	/* Class and state changes trigger redraw with new colors. */
	provider = load_provider(
		".hot { background-color: #ff00ff; background-image: none; }\n"
		"button:active { background-color: #00ff00; background-image: none; }\n");
	add_provider(provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	gtk_widget_add_css_class(button, "hot");
	gdk_display_sync(display);
	CHECK(gtk_widget_compute_bounds(button, window, &b));
	bx = (int)b.origin.x;
	by = (int)b.origin.y;
	pixel_is(surface, bx + 6, by + 6, 0xffff00ffu);
	gtk_widget_remove_css_class(button, "hot");
	gdk_display_sync(display);
	pixel_is(surface, bx + 6, by + 6, 0xff393939u);
	gtk_widget_set_state_flags(button, GTK_STATE_FLAG_ACTIVE, FALSE);
	gdk_display_sync(display);
	pixel_is(surface, bx + 6, by + 6, 0xff00ff00u);
	gtk_widget_unset_state_flags(button, GTK_STATE_FLAG_ACTIVE);
	gdk_display_sync(display);
	pixel_is(surface, bx + 6, by + 6, 0xff393939u);
	remove_provider(provider);

	/* CSS opacity measured via computed style and rendered blend. */
	provider = load_provider("button { opacity: 0.5; }\n");
	add_provider(provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	CHECK(fabsf(dtk_widget_get_css_style(button)->opacity - 0.5f) < 0.01f);
	gdk_display_sync(display);
	guint32 blended = pixel_at(surface, bx + 6, by + 6);
	CHECK(blended != 0xff393939u);
	remove_provider(provider);
	gdk_display_sync(display);

	/* Default rules for the new widget CSS names exist and react to states. */
	GtkWidget *probe = g_object_new(GTK_TYPE_WIDGET, NULL);
	g_object_ref_sink(probe);
	gtk_widget_set_css_name(probe, "entry");
	const DtkCssStyle *es = dtk_widget_get_css_style(probe);
	CHECK_U32(es->background, 0xff2d2d2du);
	CHECK_U32(es->border_color, 0xff1b1b1bu);
	CHECK(es->border_width == 1);
	CHECK(fabsf(es->radius - 5.0f) < 0.01f);
	CHECK(es->padding_top == 0 && es->padding_left == 9);
	gtk_widget_set_state_flags(probe, GTK_STATE_FLAG_FOCUSED, FALSE);
	CHECK_U32(dtk_widget_get_css_style(probe)->border_color, 0xff15539eu);
	gtk_widget_unset_state_flags(probe, GTK_STATE_FLAG_FOCUSED);
	gtk_widget_set_css_name(probe, "listboxrow");
	gtk_widget_set_state_flags(probe, GTK_STATE_FLAG_SELECTED, FALSE);
	CHECK_U32(dtk_widget_get_css_style(probe)->background, 0xff15539eu);
	gtk_widget_set_css_name(probe, "switch");
	CHECK_U32(dtk_widget_get_css_style(probe)->background, 0xff282828u);
	gtk_widget_set_state_flags(probe, GTK_STATE_FLAG_CHECKED, FALSE);
	CHECK_U32(dtk_widget_get_css_style(probe)->background, 0xff15539eu);
	gtk_widget_set_css_name(probe, "progressbar");
	gtk_widget_unset_state_flags(probe, GTK_STATE_FLAG_SELECTED);
	CHECK_U32(dtk_widget_get_css_style(probe)->background, 0xff282828u);
	g_object_unref(probe);

	gtk_window_destroy(GTK_WINDOW(window));
}

/* ------------------------------------------------------------------ */
/* 7. GtkStyleContext compatibility + canonical API                    */
/* ------------------------------------------------------------------ */

static void test_style_context_and_canonical(void)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 200, 100);
	GtkWidget *button = gtk_button_new_with_label("S");
	gtk_window_set_child(GTK_WINDOW(window), button);

	GdkDisplay *display = gdk_display_get_default();
	dtk_css_compat_probe(display, button);
	CHECK(!gtk_widget_has_css_class(button, "accent"));

	GtkStyleContext *ctx = gtk_widget_get_style_context(button);
	CHECK(ctx != NULL);
	CHECK(GTK_IS_STYLE_CONTEXT(ctx));
	GtkBorder padding;
	gtk_style_context_get_padding(ctx, &padding);
	CHECK(padding.top == 4 && padding.right == 17 && padding.bottom == 4 &&
	      padding.left == 17);
	GdkRGBA color;
	gtk_style_context_get_color(ctx, &color);
	CHECK_U32(dtk_rgba_to_argb(&color), 0xffeeeeecu);
	GdkRGBA accent;
	CHECK(gtk_style_context_lookup_color(ctx, "accent_color", &accent));
	CHECK_U32(dtk_rgba_to_argb(&accent), 0xff81d1ffu); /* dark standalone accent */
	gtk_style_context_add_class(ctx, "via-context");
	CHECK(gtk_widget_has_css_class(button, "via-context"));
	gtk_style_context_remove_class(ctx, "via-context");
	CHECK(!gtk_widget_has_css_class(button, "via-context"));
	gtk_style_context_save(ctx);
	gtk_style_context_add_class(ctx, "temp-class");
	gtk_widget_add_css_class(button, "added-inside-save");
	gtk_style_context_set_state(ctx, GTK_STATE_FLAG_ACTIVE);
	CHECK(gtk_style_context_get_state(ctx) == GTK_STATE_FLAG_ACTIVE);
	gtk_style_context_restore(ctx);
	CHECK(gtk_style_context_get_state(ctx) != GTK_STATE_FLAG_ACTIVE);
	CHECK(!gtk_widget_has_css_class(button, "temp-class"));
	CHECK(!gtk_widget_has_css_class(button, "added-inside-save"));
	char *str = gtk_style_context_to_string(ctx, GTK_STYLE_CONTEXT_PRINT_NONE);
	CHECK(str != NULL && strstr(str, "button") != NULL);
	g_free(str);

	/* Provider type checks and context provider convenience. */
	GtkCssProvider *provider = load_provider("button { background-color: #111111; }");
	CHECK(GTK_IS_STYLE_PROVIDER(provider));
	gtk_style_context_add_provider(ctx, GTK_STYLE_PROVIDER(provider),
				       GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff111111u);
	gtk_style_context_remove_provider(ctx, GTK_STYLE_PROVIDER(provider));
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff393939u);
	g_object_unref(provider);

	/* Provider registration works with a NULL display (single display). */
	GtkCssProvider *early = load_provider("button { background-color: #222222; }");
	gtk_style_context_add_provider_for_display(NULL, GTK_STYLE_PROVIDER(early),
						   GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff222222u);
	remove_provider(early);
	CHECK_U32(dtk_widget_get_css_style(button)->background, 0xff393939u);

	gtk_window_destroy(GTK_WINDOW(window));
}


/* ------------------------------------------------------------------ */
/* 8. CSS @keyframes and animation property parsing                    */
/* ------------------------------------------------------------------ */

static void test_animation_parsing(void)
{
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);

	GtkCssProvider *provider = load_provider(
		"@keyframes slide {\n"
		"  from { opacity: 0; }\n"
		"  50%, 75% { opacity: 0.5; background-color: #ff0000; }\n"
		"  to { opacity: 1; }\n"
		"}\n"
		"@keyframes other { 0% { color: #111111; } 100% { color: #eeeeee; } }\n"
		"box {\n"
		"  animation: slide 250ms ease-in 40ms 3 alternate-reverse both running;\n"
		"}\n");
	add_provider(provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	const DtkCssStyle *st = dtk_widget_get_css_style(box);
	CHECK(st->n_animations == 1);
	if (st->n_animations == 1) {
		const DtkCssAnimationSpec *a = &st->animations[0];
		CHECK(strcmp(a->name, "slide") == 0);
		CHECK(a->duration_ms == 250);
		CHECK(a->delay_ms == 40);
		CHECK(fabsf(a->x1 - 0.42f) < 0.001f && fabsf(a->y1) < 0.001f);
		CHECK(fabsf(a->x2 - 1.0f) < 0.001f && fabsf(a->y2 - 1.0f) < 0.001f);
		CHECK(fabs(a->iteration_count - 3.0) < 1e-6);
		CHECK(!a->infinite);
		CHECK(a->direction == DTK_CSS_ANIM_DIRECTION_ALTERNATE_REVERSE);
		CHECK(a->fill_mode == DTK_CSS_ANIM_FILL_BOTH);
		CHECK(a->play_state == DTK_CSS_ANIM_PLAY_RUNNING);
	}
	remove_provider(provider);

	/* Longhand list cycling, defaults, none/infinite/initial resets. */
	provider = load_provider(
		"box {\n"
		"  animation-name: slide, other;\n"
		"  animation-duration: 100ms, 200ms;\n"
		"  animation-timing-function: linear, ease-out, steps(4, end);\n"
		"  animation-delay: 0s, 0.05s;\n"
		"  animation-iteration-count: infinite, 2.5;\n"
		"  animation-direction: normal, alternate;\n"
		"  animation-fill-mode: forwards, none;\n"
		"  animation-play-state: paused, running;\n"
		"}\n");
	add_provider(provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	st = dtk_widget_get_css_style(box);
	CHECK(st->n_animations == 2);
	if (st->n_animations == 2) {
		const DtkCssAnimationSpec *a = &st->animations[0];
		const DtkCssAnimationSpec *b = &st->animations[1];
		CHECK(strcmp(a->name, "slide") == 0);
		CHECK(strcmp(b->name, "other") == 0);
		CHECK(a->duration_ms == 100 && b->duration_ms == 200);
		CHECK(a->delay_ms == 0 && b->delay_ms == 50);
		CHECK(a->x1 == 0.0f && a->y1 == 0.0f && a->x2 == 1.0f && a->y2 == 1.0f);
		CHECK(fabsf(b->x1 - 0.0f) < 0.001f && fabsf(b->y2 - 1.0f) < 0.001f);
		CHECK(a->infinite && !b->infinite);
		CHECK(fabs(b->iteration_count - 2.5) < 1e-6);
		CHECK(a->direction == DTK_CSS_ANIM_DIRECTION_NORMAL);
		CHECK(b->direction == DTK_CSS_ANIM_DIRECTION_ALTERNATE);
		CHECK(a->fill_mode == DTK_CSS_ANIM_FILL_FORWARDS);
		CHECK(b->fill_mode == DTK_CSS_ANIM_FILL_NONE);
		CHECK(a->play_state == DTK_CSS_ANIM_PLAY_PAUSED);
		CHECK(b->play_state == DTK_CSS_ANIM_PLAY_RUNNING);
	}
	/* Shorthand resets previous longhands; animation-name: none clears. */
	GtkCssProvider *reset = load_provider(
		"box { animation: none; }\n");
	add_provider(reset, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
	st = dtk_widget_get_css_style(box);
	CHECK(st->n_animations == 0);
	remove_provider(reset);
	remove_provider(provider);

	/* Keyframe name lookup / malformed keyframes are reported. */
	GtkCssProvider *bad = gtk_css_provider_new();
	GError *error = NULL;
	CHECK(!gtk_css_provider_load_from_string_full(bad,
		"@keyframes broken { 0% { opacity: 1; }\n", &error));
	CHECK(error != NULL);
	g_clear_error(&error);
	g_object_unref(bad);

	gtk_window_destroy(GTK_WINDOW(window));
}


/* ------------------------------------------------------------------ */
/* 9. Sibling combinators, :drop(), color-mix()                        */
/* ------------------------------------------------------------------ */

static void test_css_compat_features(void)
{
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);
	GtkWidget *a = gtk_button_new_with_label("A");
	GtkWidget *b = gtk_button_new_with_label("B");
	GtkWidget *c = gtk_button_new_with_label("C");
	GtkWidget *d = gtk_button_new_with_label("D");
	gtk_box_append(GTK_BOX(box), a);
	gtk_box_append(GTK_BOX(box), b);
	gtk_box_append(GTK_BOX(box), c);
	gtk_box_append(GTK_BOX(box), d);
	gtk_widget_add_css_class(b, "target");
	gtk_widget_add_css_class(c, "target");
	gtk_widget_add_css_class(d, "target");

	GtkCssProvider *provider = load_provider(
		"button + button { border-color: #111111; }\n"
		"button.target + button.target { border-color: #222222; }\n"
		"button ~ button { min-width: 21px; }\n"
		"button + button + button { min-width: 23px; }\n"
		"button:drop(active) { background-color: #334455; }\n"
		"button:drop(invalid) { background-color: #ff00ff; }\n"
		"button.mix1 { background-color: color-mix(in srgb, #ff0000 25%, #0000ff); }\n"
		"button.mix2 { background-color: color-mix(in srgb, #ff0000 50%, #0000ff 50%); }\n"
		"button.mix3 { background-color: color-mix(in srgb, #112233, transparent); }\n"
		"button.mix4 { background-color: color-mix(in srgb, var(--mx) 25%, #ffffff 75%); --mx: #000000; }\n"
		"button.mixinval { background-color: color-mix(in oklab, #ff0000, #0000ff); }\n");
	add_provider(provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

	/* Adjacent sibling: a has none, b sees a, c sees b (c is target -> #222222). */
	CHECK(dtk_widget_get_css_style(a)->border_color != 0xff111111u);
	CHECK(dtk_widget_get_css_style(b)->border_color == 0xff111111u);
	CHECK(dtk_widget_get_css_style(c)->border_color == 0xff222222u);
	CHECK(dtk_widget_get_css_style(d)->border_color == 0xff222222u);
	/* General sibling combinator. */
	CHECK(dtk_widget_get_css_style(a)->min_width != 21);
	CHECK(dtk_widget_get_css_style(b)->min_width == 21);
	CHECK(dtk_widget_get_css_style(c)->min_width == 23);
	CHECK(dtk_widget_get_css_style(d)->min_width == 23);

	/* :drop(active) functional pseudo-class. */
	CHECK(dtk_widget_get_css_style(b)->background != 0xff334455u);
	gtk_widget_set_state_flags(b, GTK_STATE_FLAG_DROP_ACTIVE, FALSE);
	CHECK(dtk_widget_get_css_style(b)->background == 0xff334455u);
	gtk_widget_unset_state_flags(b, GTK_STATE_FLAG_DROP_ACTIVE);

	/* color-mix(in srgb, ...) interpolation + weights. */
	GtkWidget *mix1 = gtk_button_new_with_label("m1");
	gtk_widget_add_css_class(mix1, "mix1");
	GtkWidget *mix2 = gtk_button_new_with_label("m2");
	gtk_widget_add_css_class(mix2, "mix2");
	GtkWidget *mix3 = gtk_button_new_with_label("m3");
	gtk_widget_add_css_class(mix3, "mix3");
	GtkWidget *mix4 = gtk_button_new_with_label("m4");
	gtk_widget_add_css_class(mix4, "mix4");
	GtkWidget *mixi = gtk_button_new_with_label("mi");
	gtk_widget_add_css_class(mixi, "mixinval");
	guint32 c1 = dtk_widget_get_css_style(mix1)->background;
	CHECK_U32(c1, 0xff4000bfu); /* #ff0000 25% + #0000ff 75% */
	CHECK_U32(dtk_widget_get_css_style(mix2)->background, 0xff800080u);
	guint32 c3 = dtk_widget_get_css_style(mix3)->background;
	CHECK((c3 >> 24) == 0x80);
	CHECK_U32(dtk_widget_get_css_style(mix4)->background, 0xffbfbfbfu);
	/* Unsupported interpolation color space: declaration ignored. */
	CHECK(dtk_widget_get_css_style(mixi)->background != 0xffff0080u &&
	      dtk_widget_get_css_style(mixi)->background != 0xff8000ffu);
	g_object_ref_sink(mix1);
	g_object_ref_sink(mix2);
	g_object_ref_sink(mix3);
	g_object_ref_sink(mix4);
	g_object_ref_sink(mixi);
	g_object_unref(mix1);
	g_object_unref(mix2);
	g_object_unref(mix3);
	g_object_unref(mix4);
	g_object_unref(mixi);

	remove_provider(provider);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_app_style_features(void)
{
	GtkWidget *window = gtk_window_new();
	gtk_window_set_default_size(GTK_WINDOW(window), 240, 180);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	GtkWidget *a = gtk_button_new_with_label("A");
	GtkWidget *b = gtk_button_new_with_label("B");
	gtk_box_append(GTK_BOX(box), a);
	gtk_box_append(GTK_BOX(box), b);
	gtk_window_set_child(GTK_WINDOW(window), box);

	/* CSS margins contribute to measure/layout like upstream GTK. */
	int min0 = 0, nat0 = 0;
	gtk_widget_measure(a, GTK_ORIENTATION_HORIZONTAL, -1, &min0, &nat0, NULL, NULL);
	int hmin0 = 0, hnat0 = 0;
	gtk_widget_measure(a, GTK_ORIENTATION_VERTICAL, -1, &hmin0, &hnat0, NULL, NULL);
	GtkCssProvider *provider = load_provider(
		".cssmargin { margin: 4px 6px 8px 10px; }\n"
		".cc { color: #336699; border-color: currentColor; }\n"
		".em { font-size: 1.5em; }\n"
		".pct { font-size: 50%; }\n"
		".rem { font-size: 2rem; }\n");
	add_provider(provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	gtk_widget_add_css_class(a, "cssmargin");
	const DtkCssStyle *ms = dtk_widget_get_css_style(a);
	CHECK(ms->margin_top == 4 && ms->margin_right == 6 && ms->margin_bottom == 8 &&
	      ms->margin_left == 10);
	int min1 = 0, nat1 = 0;
	gtk_widget_measure(a, GTK_ORIENTATION_HORIZONTAL, -1, &min1, &nat1, NULL, NULL);
	int hmin1 = 0, hnat1 = 0;
	gtk_widget_measure(a, GTK_ORIENTATION_VERTICAL, -1, &hmin1, &hnat1, NULL, NULL);
	CHECK(min1 == min0 + 16 && nat1 == nat0 + 16);
	CHECK(hmin1 == hmin0 + 12 && hnat1 == hnat0 + 12);

	/* border-spacing adds spacing to GtkBox layout. */
	int box0 = 0, dummy = 0;
	gtk_widget_measure(box, GTK_ORIENTATION_HORIZONTAL, -1, &box0, &dummy, NULL, NULL);
	gtk_widget_add_css_class(box, "spacingtest");
	GtkCssProvider *spacing_provider = load_provider(
		".spacingtest { border-spacing: 11px 3px; }\n");
	add_provider(spacing_provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	CHECK(dtk_widget_get_css_style(box)->border_spacing_x == 11);
	CHECK(dtk_widget_get_css_style(box)->border_spacing_y == 3);
	int box1 = 0;
	gtk_widget_measure(box, GTK_ORIENTATION_HORIZONTAL, -1, &box1, &dummy, NULL, NULL);
	CHECK(box1 == box0 + 11);
	remove_provider(spacing_provider);

	/* currentColor resolves against the computed color. */
	gtk_widget_add_css_class(b, "cc");
	CHECK_U32(dtk_widget_get_css_style(b)->color, 0xff336699u);
	CHECK_U32(dtk_widget_get_css_style(b)->border_color, 0xff336699u);

	/* Relative font-size units resolve against parent/root sizes. */
	GtkWidget *parent = gtk_overlay_new();
	g_object_ref_sink(parent);
	gtk_widget_set_css_name(parent, "cssparent");
	GtkWidget *child = g_object_new(GTK_TYPE_WIDGET, NULL);
	g_object_ref_sink(child);
	gtk_widget_set_css_name(child, "csschild");
	gtk_overlay_set_child(GTK_OVERLAY(parent), child);
	GtkCssProvider *font_provider = load_provider(
		"cssparent { font-size: 20px; }\n");
	add_provider(font_provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	CHECK(dtk_widget_get_css_style(parent)->font_size == 20);
	gtk_widget_add_css_class(child, "em");
	CHECK(dtk_widget_get_css_style(child)->font_size == 30);
	gtk_widget_remove_css_class(child, "em");
	gtk_widget_add_css_class(child, "pct");
	CHECK(dtk_widget_get_css_style(child)->font_size == 10);
	gtk_widget_remove_css_class(child, "pct");
	gtk_widget_add_css_class(child, "rem");
	CHECK(dtk_widget_get_css_style(child)->font_size == 30);
	gtk_overlay_set_child(GTK_OVERLAY(parent), NULL);
	g_object_unref(child);
	g_object_unref(parent);

	/* CSS transform scale is parsed for built-in icons (arrow flipping). */
	GtkCssProvider *transform_provider = load_provider(
		".tf-flip { transform: scaleY(-1); }\n"
		".tf-scale { transform: scale(2, -3); }\n");
	add_provider(transform_provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	gtk_widget_add_css_class(a, "tf-flip");
	CHECK(dtk_widget_get_css_style(a)->transform_scale_x == 1.0f);
	CHECK(dtk_widget_get_css_style(a)->transform_scale_y == -1.0f);
	gtk_widget_remove_css_class(a, "tf-flip");
	gtk_widget_add_css_class(a, "tf-scale");
	CHECK(dtk_widget_get_css_style(a)->transform_scale_x == 2.0f);
	CHECK(dtk_widget_get_css_style(a)->transform_scale_y == -3.0f);
	gtk_widget_remove_css_class(a, "tf-scale");
	remove_provider(transform_provider);

	remove_provider(font_provider);
	remove_provider(provider);
	gtk_window_destroy(GTK_WINDOW(window));
}


static void test_side_borders_and_dropdown_button_selector(void)
{
	/* Per-side border parsing and computed helpers. */
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkCssProvider *provider = gtk_css_provider_new();
	gtk_css_provider_load_from_string(
		provider,
		"box { border-top: 2px solid #ff0000; border-left: 3px solid #00ff00; }");
	gtk_style_context_add_provider_for_display(
		gdk_display_get_default(), GTK_STYLE_PROVIDER(provider),
		GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	const DtkCssStyle *st = dtk_widget_get_css_style(box);
	CHECK(dtk_css_border_top(st) == 2);
	CHECK(dtk_css_border_left(st) == 3);
	CHECK(dtk_css_border_right(st) == 0 && dtk_css_border_bottom(st) == 0);
	CHECK(dtk_css_border_top_color(st) == 0xffff0000u);
	CHECK(dtk_css_border_left_color(st) == 0xff00ff00u);
	gtk_style_context_remove_provider_for_display(
		gdk_display_get_default(), GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
	g_object_ref_sink(box);
	g_object_unref(box);

	/* GtkDropDown paints itself, but app CSS targets dropdown > button. */
	GtkWidget *parent = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	const char *strings[] = { "Angle", "Very long unit name", NULL };
	GtkWidget *dd = gtk_drop_down_new_from_strings(strings);
	gtk_box_append(GTK_BOX(parent), dd);
	provider = gtk_css_provider_new();
	gtk_css_provider_load_from_string(
		provider, "box > dropdown > button { background-color: #123456; }");
	gtk_style_context_add_provider_for_display(
		gdk_display_get_default(), GTK_STYLE_PROVIDER(provider),
		GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	const DtkCssStyle *ds = dtk_widget_get_css_style(dd);
	CHECK_U32(ds->background, 0xff123456u);
	/* Selected item controls the natural width, not the longest model item. */
	int min_w = 0, nat_w = 0;
	gtk_widget_measure(dd, GTK_ORIENTATION_HORIZONTAL, -1, &min_w, &nat_w, NULL, NULL);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), 1);
	int long_min = 0, long_nat = 0;
	gtk_widget_measure(dd, GTK_ORIENTATION_HORIZONTAL, -1, &long_min, &long_nat, NULL, NULL);
	CHECK(long_nat > nat_w);
	gtk_style_context_remove_provider_for_display(
		gdk_display_get_default(), GTK_STYLE_PROVIDER(provider));
	g_object_unref(provider);
	g_object_ref_sink(parent);
	g_object_unref(parent);
}

static void test_at_rule_prelude_skipping(void)
{
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *label = gtk_label_new("media");
	gtk_box_append(GTK_BOX(box), label);
	GtkCssProvider *provider = gtk_css_provider_new();
	GError *error = NULL;
	CHECK(gtk_css_provider_load_from_string_full(
		provider,
		"@media (prefers-contrast: more) {\n"
		"  label { color: #ff0000; }\n"
		"}\n"
		"label { color: #112233; }\n", &error));
	CHECK(error == NULL);
	g_clear_error(&error);
	add_provider(provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	const DtkCssStyle *st = dtk_widget_get_css_style(label);
	CHECK_U32(st->color, 0xff112233u);
	remove_provider(provider);
	g_object_ref_sink(box);
	g_object_unref(box);
}

/* ------------------------------------------------------------------ */
/* 10. Compiled binary CSS: format validation, roundtrip, core exprs   */
/* ------------------------------------------------------------------ */

static guint32 test_crc32(const guint8 *data, gsize len)
{
	guint32 crc = 0xffffffffu;
	for (gsize i = 0; i < len; i++) {
		crc ^= data[i];
		for (int b = 0; b < 8; b++)
			crc = (crc >> 1) ^ (0xedb88320u & (guint32)-(gint32)(crc & 1u));
	}
	return ~crc;
}

static guint32 test_rd32(const guint8 *p)
{
	return (guint32)p[0] | ((guint32)p[1] << 8) | ((guint32)p[2] << 16) |
	       ((guint32)p[3] << 24);
}

static void test_fix_checksum(guint8 *data, gsize len)
{
	guint32 crc = test_crc32(data + DTK_CSS_BINARY_HEADER_SIZE,
				 len - DTK_CSS_BINARY_HEADER_SIZE);
	data[20] = (guint8)crc;
	data[21] = (guint8)(crc >> 8);
	data[22] = (guint8)(crc >> 16);
	data[23] = (guint8)(crc >> 24);
}

static void test_compiled_binary_css(void)
{
	GError *error = NULL;
	GBytes *bytes = g_resources_lookup_data("/org/dtk/css-test/css-fixture.dtkcss", 0,
						&error);
	CHECK(bytes != NULL);
	CHECK(error == NULL);
	g_clear_error(&error);
	if (!bytes)
		return;
	gsize len = 0;
	const guint8 *data = g_bytes_get_data(bytes, &len);
	CHECK(data != NULL && len > DTK_CSS_BINARY_HEADER_SIZE);
	CHECK(memcmp(data, DTK_CSS_BINARY_MAGIC, 8) == 0);
	CHECK(test_rd32(data + 8) == DTK_CSS_BINARY_VERSION);
	CHECK(test_rd32(data + 24) == DTK_CSS_BINARY_ENDIAN_TAG);
	printf("test-css: fixture crc32=%08x len=%" G_GSIZE_FORMAT "\n",
	       test_crc32(data, len), len);

	DtkCssBinary *bin = dtk_css_binary_load(bytes, &error);
	CHECK(bin != NULL);
	CHECK(error == NULL);
	g_clear_error(&error);
	if (bin) {
		CHECK(dtk_css_binary_rule_count(bin) > 0);
		CHECK(dtk_css_binary_named_color_count(bin) == 4);
		CHECK(dtk_css_binary_keyframes_count(bin) == 1);
		guint32 named_expr = 0;
		CHECK(dtk_css_binary_lookup_named_color(bin, "derived", &named_expr));
		CHECK(dtk_css_binary_lookup_named_color(bin, "foldedmix", &named_expr));
		guint32 kf_idx = 0;
		CHECK(dtk_css_binary_lookup_keyframes(bin, "compiled-pulse", &kf_idx));
	}
	dtk_css_binary_free(bin);

	/* Corrupt/truncated/invalid binary rejection with GError. */
	guint8 *copy = g_memdup2(data, len);
	GBytes *bad_bytes = g_bytes_new(copy, len / 2);
	DtkCssBinary *bad = dtk_css_binary_load(bad_bytes, &error);
	CHECK(bad == NULL && error != NULL);
	g_clear_error(&error);
	g_bytes_unref(bad_bytes);
	g_free(copy);

	copy = g_memdup2(data, len);
	copy[len - 1] ^= 0x5a;
	bad_bytes = g_bytes_new_take(copy, len);
	bad = dtk_css_binary_load(bad_bytes, &error);
	CHECK(bad == NULL && error != NULL);
	g_clear_error(&error);
	g_bytes_unref(bad_bytes);

	/* Fields mutated with a recomputed valid checksum must still be
	 * rejected by structural validation (no OOB reads). */
	struct {
		int offset;
		guint32 value;
	} bad_fields[] = {
		{ 36, 0x7fffffffu },  /* string pool size */
		{ 44, 0x7fffffffu },  /* class count */
		{ 52, 0x7fffffffu },  /* compound count */
		{ 76, 0x7fffffffu },  /* selector count */
		{ 84, 0x7fffffffu },  /* rule count */
		{ 92, 0x7fffffffu },  /* declaration count */
		{ 100, 0x7fffffffu }, /* expression count */
		{ 108, 0x7fffffffu }, /* named color count */
		{ 116, 0x7fffffffu }, /* keyframes count */
		{ 124, 0x7fffffffu }, /* frame count */
	};
	for (gsize i = 0; i < G_N_ELEMENTS(bad_fields); i++) {
		copy = g_memdup2(data, len);
		guint32 v = bad_fields[i].value;
		int o = bad_fields[i].offset;
		copy[o] = (guint8)v;
		copy[o + 1] = (guint8)(v >> 8);
		copy[o + 2] = (guint8)(v >> 16);
		copy[o + 3] = (guint8)(v >>24);
		test_fix_checksum(copy, len);
		bad_bytes = g_bytes_new_take(copy, len);
		error = NULL;
		bad = dtk_css_binary_load(bad_bytes, &error);
		CHECK(bad == NULL && error != NULL);
		g_clear_error(&error);
		g_bytes_unref(bad_bytes);
	}
	/* Index corruption: missing/truncated/malformed selector index is
	 * rejected even with a valid checksum. */
	guint32 index_off = test_rd32(data + 128);
	guint32 index_count = test_rd32(data + 132);
	CHECK(index_count > DTK_CSS_BIN_INDEX_HEADER_SIZE);
	CHECK(test_rd32(data + 8) == DTK_CSS_BINARY_VERSION);
	struct {
		guint32 off;
		guint32 val;
	} bad_index_fields[] = {
		{ index_off, 0x00000000u },              /* magic */
		{ index_off + 8, 0x7fffffffu },          /* bucket count */
		{ index_off + 12, 0x7fffffffu },         /* index rule count */
		{ index_off + 16, 1u },                  /* reserved */
		{ index_off + 20, 0x7fu },               /* first bucket kind */
		{ index_off + 24, 0x7fffffffu },         /* first bucket key_ref */
	};
	for (gsize i = 0; i < G_N_ELEMENTS(bad_index_fields); i++) {
		copy = g_memdup2(data, len);
		guint32 o = bad_index_fields[i].off;
		guint32 v = bad_index_fields[i].val;
		if (o == index_off)
			memset(copy + o, 0, 8);
		else {
			copy[o] = (guint8)v;
			copy[o + 1] = (guint8)(v >> 8);
			copy[o + 2] = (guint8)(v >> 16);
			copy[o + 3] = (guint8)(v >> 24);
		}
		test_fix_checksum(copy, len);
		bad_bytes = g_bytes_new_take(copy, len);
		error = NULL;
		bad = dtk_css_binary_load(bad_bytes, &error);
		CHECK(bad == NULL && error != NULL);
		g_clear_error(&error);
		g_bytes_unref(bad_bytes);
	}
	/* v2 without index is rejected; corrupted rule index rejected. */
	copy = g_memdup2(data, len);
	memset(copy + 128, 0, 8);
	test_fix_checksum(copy, len);
	bad_bytes = g_bytes_new_take(copy, len);
	error = NULL;
	bad = dtk_css_binary_load(bad_bytes, &error);
	CHECK(bad == NULL && error != NULL);
	g_clear_error(&error);
	g_bytes_unref(bad_bytes);

	guint32 bucket_count = test_rd32(data + index_off + 8);
	guint32 index_rules_off = index_off + DTK_CSS_BIN_INDEX_HEADER_SIZE +
				  bucket_count * DTK_CSS_BIN_INDEX_BUCKET_SIZE;
	copy = g_memdup2(data, len);
	memset(copy + index_rules_off, 0xff, 4);
	test_fix_checksum(copy, len);
	bad_bytes = g_bytes_new_take(copy, len);
	error = NULL;
	bad = dtk_css_binary_load(bad_bytes, &error);
	CHECK(bad == NULL && error != NULL);
	g_clear_error(&error);
	g_bytes_unref(bad_bytes);

	/* Bad version, bad endian tag, bad expression opcode, bad expr index. */
	int header_mut[] = { 8, 24 };
	for (gsize i = 0; i < G_N_ELEMENTS(header_mut); i++) {
		copy = g_memdup2(data, len);
		copy[header_mut[i]] ^= 1;
		test_fix_checksum(copy, len);
		bad_bytes = g_bytes_new_take(copy, len);
		error = NULL;
		bad = dtk_css_binary_load(bad_bytes, &error);
		CHECK(bad == NULL && error != NULL);
		g_clear_error(&error);
		g_bytes_unref(bad_bytes);
	}
	guint32 expr_off = test_rd32(data + 96);
	copy = g_memdup2(data, len);
	copy[expr_off] = 0xfe;
	test_fix_checksum(copy, len);
	bad_bytes = g_bytes_new_take(copy, len);
	error = NULL;
	bad = dtk_css_binary_load(bad_bytes, &error);
	CHECK(bad == NULL && error != NULL);
	g_clear_error(&error);
	g_bytes_unref(bad_bytes);

	/* Binary loader via provider + reverse CSS serialization. */
	GtkCssProvider *pbin = gtk_css_provider_new();
	CHECK(dtk_css_provider_load_binary_bytes(pbin, bytes, &error));
	CHECK(error == NULL);
	g_clear_error(&error);
	char *css = gtk_css_provider_to_string(pbin);
	CHECK(css != NULL && *css != '\0');
	if (!css) {
		g_bytes_unref(bytes);
		g_object_unref(pbin);
		return;
	}
	CHECK(strstr(css, "/*") == NULL);
	CHECK(strstr(css, "@define-color brand #123456;") != NULL);
	CHECK(strstr(css, "@keyframes compiled-pulse") != NULL);
	CHECK(strstr(css, "@define-color halfred ") != NULL);
	CHECK(strstr(css, "alpha(") == NULL); /* folded at compile time */
	CHECK(strstr(css, "mix(") == NULL || strstr(css, "foldedmix") != NULL);
	CHECK(strstr(css, ":not(.skip)") != NULL);
	CHECK(strstr(css, "!important") != NULL);
	CHECK(strstr(css, "font-family: red;") != NULL);
	CHECK(strstr(css, "unknown-prop: keep raw value;") != NULL);

	GtkCssProvider *ptext = gtk_css_provider_new();
	CHECK(gtk_css_provider_load_from_string_full(ptext, css, &error));
	CHECK(error == NULL);
	g_clear_error(&error);

	/* Built-in theme resources are compiled binaries and round-trip. */
	char *theme_css = NULL;
	GBytes *theme_bytes = g_resources_lookup_data(
		"/org/dtk/gtk/theme/base.dtkcss", 0, &error);
	CHECK(theme_bytes != NULL);
	g_clear_error(&error);
	if (theme_bytes) {
		CHECK(g_bytes_get_size(theme_bytes) > DTK_CSS_BINARY_HEADER_SIZE);
		GtkCssProvider *tp = gtk_css_provider_new();
		CHECK(dtk_css_provider_load_binary_bytes(tp, theme_bytes, &error));
		CHECK(error == NULL);
		g_clear_error(&error);
		theme_css = gtk_css_provider_to_string(tp);
		CHECK(theme_css && strstr(theme_css, "/*") == NULL);
		CHECK(theme_css && strstr(theme_css, "button") != NULL);
		g_object_unref(tp);
		g_bytes_unref(theme_bytes);
	}

	/* Widget styles: binary provider vs canonical CSS text provider. */
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(box, "compiled-parent");
	gtk_window_set_child(GTK_WINDOW(window), box);
	GtkWidget *b1 = gtk_button_new_with_label("b1");
	gtk_widget_add_css_class(b1, "compiled-child");
	GtkWidget *bskip = gtk_button_new_with_label("skip");
	gtk_widget_add_css_class(bskip, "compiled-child");
	gtk_widget_add_css_class(bskip, "skip");
	GtkWidget *bimp = gtk_button_new_with_label("imp");
	gtk_widget_add_css_class(bimp, "compiled-child");
	gtk_widget_add_css_class(bimp, "compiled-important");
	gtk_box_append(GTK_BOX(box), b1);
	gtk_box_append(GTK_BOX(box), bskip);
	gtk_box_append(GTK_BOX(box), bimp);

	add_provider(pbin, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	const DtkCssStyle *sbox = dtk_widget_get_css_style(box);
	CHECK_U32(sbox->color, 0xffabcdefu);
	CHECK_U32(sbox->background, 0xff123456u);
	CHECK_U32(sbox->border_color, 0x80ff0000u);
	CHECK(fabsf(sbox->radius - 6.0f) < 0.01f);
	CHECK(sbox->min_width == 30);
	CHECK(sbox->min_height == 12);
	CHECK(sbox->padding_top == 9 && sbox->padding_left == 9 &&
	      sbox->padding_right == 9 && sbox->padding_bottom == 9);
	CHECK(fabsf(sbox->opacity - 0.5f) < 0.001f);
	CHECK(sbox->n_animations == 0);
	GtkWidget *anim = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(anim, "compiled-anim");
	gtk_box_append(GTK_BOX(box), anim);
	const DtkCssStyle *sanim = dtk_widget_get_css_style(anim);
	CHECK(sanim->n_animations == 1);
	if (sanim->n_animations == 1) {
		CHECK(strcmp(sanim->animations[0].name, "compiled-pulse") == 0);
		CHECK(sanim->animations[0].duration_ms == 200);
	}
	CHECK_U32(sanim->background, 0xff010203u);
	CHECK(sanim->opacity < 0.001f);
	DtkCssStyle saved_anim = *sanim;
	GtkWidget *mathw = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(mathw, "compiled-math");
	gtk_box_append(GTK_BOX(box), mathw);
	const DtkCssStyle *smath = dtk_widget_get_css_style(mathw);
	CHECK(smath->min_width == 18);
	CHECK(smath->min_height == 30);
	CHECK(smath->margin_top == -20);
	CHECK(smath->margin_left == -5);
	CHECK(fabsf(smath->radius - 18.0f) < 0.01f);
	CHECK(smath->border_top_color != 0 && smath->border_bottom_color != 0);
	CHECK(smath->background != 0);
	DtkCssStyle saved_math = *smath;
	GtkWidget *shadoww = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(shadoww, "compiled-shadow");
	GtkWidget *gradw = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(gradw, "compiled-grad");
	GtkWidget *outlinew = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(outlinew, "compiled-outline");
	GtkWidget *cornerw = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(cornerw, "compiled-corners");
	gtk_box_append(GTK_BOX(box), shadoww);
	gtk_box_append(GTK_BOX(box), gradw);
	gtk_box_append(GTK_BOX(box), outlinew);
	gtk_box_append(GTK_BOX(box), cornerw);
	const DtkCssStyle *sshadow = dtk_widget_get_css_style(shadoww);
	CHECK(sshadow->n_shadows == 2);
	if (sshadow->n_shadows == 2) {
		CHECK(sshadow->shadows[0].offset_x == 0.0f);
		CHECK(sshadow->shadows[0].offset_y == 1.0f);
		CHECK(sshadow->shadows[0].blur == 3.0f);
		CHECK(sshadow->shadows[0].spread == 1.0f);
		CHECK(!sshadow->shadows[0].inset);
		CHECK_U32(sshadow->shadows[0].color, 0x11000006u);
		CHECK(sshadow->shadows[1].offset_x == 0.0f);
		CHECK(sshadow->shadows[1].offset_y == -1.0f);
		CHECK(sshadow->shadows[1].blur == 0.0f);
		CHECK(sshadow->shadows[1].spread == 0.0f);
		CHECK(sshadow->shadows[1].inset);
		CHECK_U32(sshadow->shadows[1].color, 0xff123456u);
	}
	const DtkCssStyle *sgrad = dtk_widget_get_css_style(gradw);
	CHECK(sgrad->bg_image_kind == 1);
	CHECK_U32(sgrad->bg_image_start, 0xff123456u);
	CHECK_U32(sgrad->bg_image_end, 0xffffffffu);
	CHECK(fabsf(sgrad->bg_image_start_pos - 0.2f) < 0.001f);
	CHECK(fabsf(sgrad->bg_image_end_pos - 0.9f) < 0.001f);
	CHECK(!sgrad->bg_image_start_abs && !sgrad->bg_image_end_abs);
	const DtkCssStyle *soutline = dtk_widget_get_css_style(outlinew);
	CHECK(soutline->outline_width == 1);
	CHECK_U32(soutline->outline_color, 0xff123456u);
	const DtkCssStyle *scorner = dtk_widget_get_css_style(cornerw);
	CHECK(fabsf(scorner->radius - 12.0f) < 0.01f);
	CHECK(fabsf(scorner->radius_tl - 12.0f) < 0.01f);
	CHECK(fabsf(scorner->radius_tr - 4.0f) < 0.01f);
	CHECK(fabsf(scorner->radius_br - 6.0f) < 0.01f);
	CHECK(fabsf(scorner->radius_bl - 0.0f) < 0.01f);
	DtkCssStyle saved_shadow = *sshadow;
	DtkCssStyle saved_grad = *sgrad;
	DtkCssStyle saved_outline = *soutline;
	DtkCssStyle saved_corner = *scorner;
	const DtkCssStyle *sb1 = dtk_widget_get_css_style(b1);
	CHECK_U32(sb1->color, 0xff123456u);
	CHECK_U32(sb1->background, 0xff4000bfu);
	CHECK(sb1->border_width == 2);
	CHECK(sb1->margin_top == 3 && sb1->margin_right == 4 &&
	      sb1->margin_bottom == 3 && sb1->margin_left == 4);
	CHECK_U32(dtk_widget_get_css_style(bskip)->color, 0xffeeeeecu);
	const DtkCssStyle *simp = dtk_widget_get_css_style(bimp);
	CHECK_U32(simp->color, 0xff222222u);
	CHECK(simp->padding_left == 7);

	DtkCssStyle saved_box = *sbox;
	DtkCssStyle saved_b1 = *sb1;
	DtkCssStyle saved_skip = *dtk_widget_get_css_style(bskip);
	DtkCssStyle saved_imp = *simp;
	char *ff = NULL, *saved_ff = NULL;
	dtk_css_get_widget_style_full(bimp, NULL, (const char **)&ff);
	saved_ff = g_strdup(ff);

	remove_provider(pbin);
	add_provider(ptext, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	const DtkCssStyle *tbox = dtk_widget_get_css_style(box);
	const DtkCssStyle *tb1 = dtk_widget_get_css_style(b1);
	const DtkCssStyle *tskip = dtk_widget_get_css_style(bskip);
	const DtkCssStyle *timp = dtk_widget_get_css_style(bimp);
	CHECK_U32(tbox->color, saved_box.color);
	CHECK_U32(tbox->background, saved_box.background);
	CHECK_U32(tbox->border_color, saved_box.border_color);
	CHECK(tbox->radius == saved_box.radius);
	CHECK(tbox->min_width == saved_box.min_width);
	CHECK(tbox->min_height == saved_box.min_height);
	CHECK(tbox->padding_top == saved_box.padding_top);
	CHECK(tbox->padding_left == saved_box.padding_left);
	CHECK(tbox->opacity == saved_box.opacity);
	CHECK(tbox->n_animations == saved_box.n_animations);
	const DtkCssStyle *tanim = dtk_widget_get_css_style(anim);
	CHECK_U32(tanim->background, saved_anim.background);
	CHECK(tanim->opacity == saved_anim.opacity);
	CHECK(tanim->n_animations == saved_anim.n_animations);
	const DtkCssStyle *tmath = dtk_widget_get_css_style(mathw);
	CHECK(tmath->min_width == saved_math.min_width);
	CHECK(tmath->min_height == saved_math.min_height);
	CHECK(tmath->margin_top == saved_math.margin_top);
	CHECK(tmath->margin_left == saved_math.margin_left);
	CHECK(tmath->radius == saved_math.radius);
	CHECK_U32(tmath->border_top_color, saved_math.border_top_color);
	CHECK_U32(tmath->border_bottom_color, saved_math.border_bottom_color);
	CHECK_U32(tmath->background, saved_math.background);
	const DtkCssStyle *tshadow = dtk_widget_get_css_style(shadoww);
	const DtkCssStyle *tgrad = dtk_widget_get_css_style(gradw);
	const DtkCssStyle *toutline = dtk_widget_get_css_style(outlinew);
	CHECK(tshadow->n_shadows == saved_shadow.n_shadows);
	CHECK(memcmp(tshadow->shadows, saved_shadow.shadows,
		     sizeof(saved_shadow.shadows)) == 0);
	const DtkCssStyle *tcorner = dtk_widget_get_css_style(cornerw);
	CHECK(fabsf(tcorner->radius_tl - saved_corner.radius_tl) < 0.01f);
	CHECK(fabsf(tcorner->radius_tr - saved_corner.radius_tr) < 0.01f);
	CHECK(fabsf(tcorner->radius_br - saved_corner.radius_br) < 0.01f);
	CHECK(fabsf(tcorner->radius_bl - saved_corner.radius_bl) < 0.01f);
	CHECK_U32(tgrad->bg_image_start, saved_grad.bg_image_start);
	CHECK_U32(tgrad->bg_image_end, saved_grad.bg_image_end);
	CHECK(tgrad->bg_image_kind == saved_grad.bg_image_kind);
	CHECK(tgrad->bg_image_start_pos == saved_grad.bg_image_start_pos);
	CHECK(tgrad->bg_image_end_pos == saved_grad.bg_image_end_pos);
	CHECK(tgrad->bg_image_start_abs == saved_grad.bg_image_start_abs);
	CHECK(tgrad->bg_image_end_abs == saved_grad.bg_image_end_abs);
	CHECK(toutline->outline_width == saved_outline.outline_width);
	CHECK_U32(toutline->outline_color, saved_outline.outline_color);
	CHECK_U32(tb1->color, saved_b1.color);
	CHECK_U32(tb1->background, saved_b1.background);
	CHECK(tb1->border_width == saved_b1.border_width);
	CHECK(tb1->margin_top == saved_b1.margin_top);
	CHECK(tb1->margin_left == saved_b1.margin_left);
	CHECK_U32(tb1->border_color, saved_b1.border_color);
	CHECK_U32(tskip->color, saved_skip.color);
	CHECK_U32(timp->color, saved_imp.color);
	CHECK(timp->padding_left == saved_imp.padding_left);
	ff = NULL;
	dtk_css_get_widget_style_full(bimp, NULL, (const char **)&ff);
	CHECK(ff && saved_ff && strcmp(ff, saved_ff) == 0);
	g_free(saved_ff);
	remove_provider(ptext);
	gtk_window_destroy(GTK_WINDOW(window));

	/* Text providers are compiled to the same canonical binary too; to_string
	 * reconstructs CSS without comments and with compile-time folding. */
	GtkCssProvider *ptxt = gtk_css_provider_new();
	CHECK(gtk_css_provider_load_from_string_full(ptxt,
		"/* stripped */ button { color: red; padding: calc(2px + 2px);"
		" background-color: #010203 !important; }", &error));
	CHECK(error == NULL);
	g_clear_error(&error);
	char *tcss = gtk_css_provider_to_string(ptxt);
	CHECK(tcss != NULL && strstr(tcss, "/*") == NULL);
	CHECK(tcss && strstr(tcss, "#ff0000") != NULL);
	CHECK(tcss && strstr(tcss, "4px") != NULL);
	CHECK(tcss && strstr(tcss, "#010203 !important") != NULL);
	CHECK(tcss && strstr(tcss, "button") != NULL);
	g_free(tcss);
	g_object_unref(ptxt);

	g_free(css);
	g_free(theme_css);
	g_bytes_unref(bytes);
}


/* ------------------------------------------------------------------ */
/* 11. Selector bucket index, compiled shorthands, style updates       */
/* ------------------------------------------------------------------ */

static GBytes *provider_binary_bytes(GtkCssProvider *provider)
{
	GtkCssProviderPrivate *priv = dtk_css_provider_get_priv(provider);
	if (!priv->binary || !priv->binary->bytes)
		return NULL;
	return g_bytes_ref(priv->binary->bytes);
}

static GBytes *strip_index_to_v1(GBytes *v2)
{
	gsize len = 0;
	const guint8 *data = g_bytes_get_data(v2, &len);
	guint32 index_off = test_rd32(data + 128);
	guint32 index_count = test_rd32(data + 132);
	CHECK(index_count > 0);
	CHECK(index_off > DTK_CSS_BINARY_HEADER_SIZE && index_off < len);
	if (index_count == 0 || index_off <= DTK_CSS_BINARY_HEADER_SIZE ||
	    index_off >= len)
		return NULL;
	guint8 *copy = g_memdup2(data, index_off);
	copy[8] = 1;
	copy[9] = copy[10] = copy[11] = 0;
	copy[16] = (guint8)index_off;
	copy[17] = (guint8)(index_off >> 8);
	copy[18] = (guint8)(index_off >> 16);
	copy[19] = (guint8)(index_off >> 24);
	memset(copy + 128, 0, 8);
	test_fix_checksum(copy, index_off);
	return g_bytes_new_take(copy, index_off);
}

static GtkWidget *make_index_tree(GtkWidget **widgets, int *n_out)
{
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *b1 = gtk_button_new_with_label("one");
	GtkWidget *b2 = gtk_button_new_with_label("two");
	GtkWidget *l1 = gtk_label_new("label");
	GtkWidget *single_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_css_name(single_box, "singlebox");
	GtkWidget *slabel = gtk_label_new("only");
	gtk_box_append(GTK_BOX(single_box), slabel);
	gtk_box_append(GTK_BOX(box), b1);
	gtk_box_append(GTK_BOX(box), b2);
	gtk_box_append(GTK_BOX(box), l1);
	gtk_box_append(GTK_BOX(box), single_box);
	gtk_window_set_child(GTK_WINDOW(window), box);
	if (widgets) {
		widgets[0] = window;
		widgets[1] = box;
		widgets[2] = b1;
		widgets[3] = b2;
		widgets[4] = l1;
		widgets[5] = single_box;
		widgets[6] = slabel;
		*n_out = 7;
	}
	return window;
}

static void run_index_scenario(GtkCssProvider *provider, GtkWidget *window,
			       GArray *styles)
{
	GtkWidget *widgets[7];
	int n = 0;
	(void)window;
	/* Recreate a fresh tree for each provider run so no state leaks. */
	GtkWidget *win = make_index_tree(widgets, &n);
	add_provider(provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	const guint toggle_mask = GTK_STATE_FLAG_PRELIGHT | GTK_STATE_FLAG_ACTIVE |
				  GTK_STATE_FLAG_FOCUSED | GTK_STATE_FLAG_SELECTED |
				  GTK_STATE_FLAG_CHECKED |
				  GTK_STATE_FLAG_FOCUS_VISIBLE |
				  GTK_STATE_FLAG_FOCUS_WITHIN;
	for (int step = 0; step < 12; step++) {
		for (int i = 0; i < n; i++) {
			const char *classes[5] = { NULL, NULL, NULL, NULL, NULL };
			int ci = 0;
			if ((step + i) & 1)
				classes[ci++] = "idx-class";
			if ((step + i) & 2)
				classes[ci++] = "idx-a";
			if ((step + i) & 4)
				classes[ci++] = "idx-b";
			if (((step >> 1) + i) & 1)
				classes[ci++] = "idx-skip";
			gtk_widget_set_css_classes(widgets[i], classes);
			GtkStateFlags flags = 0;
			if ((step + i) & 1)
				flags |= GTK_STATE_FLAG_PRELIGHT;
			if ((step + i) & 2)
				flags |= GTK_STATE_FLAG_FOCUSED;
			if ((step + i) & 4)
				flags |= GTK_STATE_FLAG_ACTIVE;
			if ((step >> 1) & 1)
				flags |= GTK_STATE_FLAG_SELECTED;
			if ((step >> 2) & 1)
				flags |= GTK_STATE_FLAG_CHECKED;
			gtk_widget_set_state_flags(widgets[i], toggle_mask, TRUE);
			if (flags)
				gtk_widget_set_state_flags(widgets[i], flags, FALSE);
			gtk_widget_set_sensitive(widgets[i], ((step + i) % 3) != 0);
		}
		for (int i = 0; i < n; i++) {
			const DtkCssStyle *sty = dtk_widget_get_css_style(widgets[i]);
			DtkCssStyle copy = *sty;
			g_array_append_val(styles, copy);
		}
	}
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(provider));
	gtk_window_destroy(GTK_WINDOW(win));
}

static void test_selector_index_and_buckets(void)
{
	const char *css =
		"* { min-width: 7px; }\n"
		":root { color: #010203; }\n"
		"#idx-id { background-color: #112233; }\n"
		".idx-skip { background-color: #010101; }\n"
		".idx-class { color: #223344; }\n"
		".idx-a.idx-b { border-color: #334455; }\n"
		"button:not(.idx-skip) { border-top-width: 2px; padding: 1px 2px 3px 4px; }\n"
		"box > button { min-height: 21px; }\n"
		"window box button { min-width: 22px; }\n"
		"button + label { border-radius: 6px; }\n"
		"button ~ label { margin-left: 5px; }\n"
		"button:first-child { padding-left: 9px; }\n"
		"button:last-child { padding-right: 10px; }\n"
		"button:hover, button:active { border-color: #445566; }\n"
		"button:disabled { opacity: 0.4; }\n"
		"button.idx-class:not(.idx-skip):hover { min-height: 25px; }\n"
		":not(.idx-skip) { outline-width: 3px; }\n"
		"singlebox > :only-child { outline-offset: 4px; }\n"
		"button { border: 1px solid #778899; }\n"
		"box { margin: 2px 3px; border-radius: 4px 5px; border-spacing: 3px 4px; }\n";

	GtkCssProvider *p2 = load_provider(css);
	GBytes *v2 = provider_binary_bytes(p2);
	CHECK(v2 != NULL);
	if (!v2) {
		g_object_unref(p2);
		return;
	}
	DtkCssBinary *bin = dtk_css_binary_load(v2, NULL);
	CHECK(bin != NULL);
	if (bin) {
		CHECK(bin->index_count > 0);
		CHECK(dtk_css_binary_index_bucket_count(bin) > 0);
		guint32 start = 0, count = 0;
		CHECK(dtk_css_binary_index_lookup(bin, DTK_CSS_INDEX_TYPE, "button",
						  &start, &count));
		CHECK(count > 0);
		CHECK(dtk_css_binary_index_lookup(bin, DTK_CSS_INDEX_ID, "idx-id",
						  &start, &count));
		CHECK(dtk_css_binary_index_lookup(bin, DTK_CSS_INDEX_CLASS, "idx-a",
						  &start, &count));
		CHECK(dtk_css_binary_index_lookup(bin, DTK_CSS_INDEX_FALLBACK, "",
						  &start, &count));
		CHECK(!dtk_css_binary_index_lookup(bin, DTK_CSS_INDEX_CLASS,
						   "does-not-exist", &start, &count));
		dtk_css_binary_free(bin);
	}
	GBytes *v1 = strip_index_to_v1(v2);
	CHECK(v1 != NULL);
	if (!v1) {
		g_bytes_unref(v2);
		g_object_unref(p2);
		return;
	}
	GtkCssProvider *p1 = gtk_css_provider_new();
	GError *error = NULL;
	CHECK(dtk_css_provider_load_binary_bytes(p1, v1, &error));
	CHECK(error == NULL);
	g_clear_error(&error);

	GArray *styles2 = g_array_new(FALSE, FALSE, sizeof(DtkCssStyle));
	GArray *styles1 = g_array_new(FALSE, FALSE, sizeof(DtkCssStyle));
	run_index_scenario(p2, NULL, styles2);
	run_index_scenario(p1, NULL, styles1);
	CHECK(styles2->len == styles1->len && styles2->len > 0);
	CHECK(styles2->len == styles1->len &&
	      memcmp(styles2->data, styles1->data,
		     (gsize)styles2->len * sizeof(DtkCssStyle)) == 0);
	g_array_unref(styles1);
	g_array_unref(styles2);
	g_bytes_unref(v1);
	g_object_unref(p1);

	/* Targeted cascade expectations with the indexed provider. */
	GtkWidget *w[7];
	int n = 0;
	GtkWidget *win = make_index_tree(w, &n);
	GtkWidget *window = w[0], *box = w[1], *b1 = w[2], *b2 = w[3];
	GtkWidget *l1 = w[4], *slabel = w[6];
	gtk_widget_set_name(b1, "idx-id");
	gtk_widget_add_css_class(b1, "idx-class");
	gtk_widget_add_css_class(b1, "idx-a");
	gtk_widget_add_css_class(b1, "idx-b");
	gtk_widget_add_css_class(b2, "idx-class");
	gtk_widget_add_css_class(b2, "idx-skip");
	add_provider(p2, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	gtk_widget_set_state_flags(b1, GTK_STATE_FLAG_PRELIGHT, FALSE);

	const DtkCssStyle *ws = dtk_widget_get_css_style(window);
	CHECK(ws->min_width == 7);
	CHECK_U32(ws->color, 0xff010203u);
	const DtkCssStyle *bs = dtk_widget_get_css_style(box);
	CHECK(bs->margin_top == 2 && bs->margin_left == 3 &&
	      bs->margin_bottom == 2);
	CHECK(fabsf(bs->radius - 5.0f) < 0.01f);
	CHECK(bs->border_spacing_x == 3 && bs->border_spacing_y == 4);

	const DtkCssStyle *s1 = dtk_widget_get_css_style(b1);
	CHECK_U32(s1->background, 0xff112233u);
	CHECK_U32(s1->color, 0xff223344u);
	CHECK_U32(s1->border_color, 0xff334455u);
	CHECK(s1->border_width == 1);
	CHECK(dtk_css_border_top(s1) == 2);
	CHECK(s1->padding_top == 1 && s1->padding_right == 2 &&
	      s1->padding_bottom == 3 && s1->padding_left == 9);
	CHECK(s1->min_width == 22 && s1->min_height == 25);
	CHECK(s1->outline_width == 3);
	CHECK(fabsf(s1->opacity - 1.0f) < 0.01f);

	const DtkCssStyle *s2 = dtk_widget_get_css_style(b2);
	CHECK_U32(s2->background, 0xff010101u);
	CHECK_U32(s2->color, 0xff223344u);
	CHECK_U32(s2->border_color, 0xff778899u);
	CHECK(dtk_css_border_top(s2) == 1);
	CHECK(s2->outline_width == 0);
	CHECK(s2->min_width == 22 && s2->min_height == 21);
	gtk_widget_set_sensitive(b2, FALSE);
	CHECK(fabsf(dtk_widget_get_css_style(b2)->opacity - 0.4f) < 0.01f);
	gtk_widget_set_sensitive(b2, TRUE);

	const DtkCssStyle *ls = dtk_widget_get_css_style(l1);
	CHECK_U32(ls->color, 0xff010203u);
	CHECK(fabsf(ls->radius - 6.0f) < 0.01f);
	CHECK(ls->margin_left == 5);
	CHECK(ls->min_width == 7 && ls->outline_width == 3);
	const DtkCssStyle *sls = dtk_widget_get_css_style(slabel);
	CHECK(sls->outline_offset == 4);
	CHECK(sls->min_width == 7);
	gtk_style_context_remove_provider_for_display(gdk_display_get_default(),
						      GTK_STYLE_PROVIDER(p2));
	gtk_window_destroy(GTK_WINDOW(win));
	g_object_unref(p2);
	g_bytes_unref(v2);
	(void)n;
}

static void test_compiled_shorthands_and_roundtrip(void)
{
	const char *css =
		"box { --w: 5px; padding: var(--w) calc(var(--w) + 1px);"
		" margin: -1px 2px 3px 4px; border: 2px solid #abcdef;"
		" border-radius: 5px 6px 7px 8px; border-spacing: 3px 4px; }\n"
		"button { border: 1px solid #778899; }\n"
		"button.bt { border-top: 3px dashed #102030; }\n"
		"button.bn { border: none; }\n"
		"box.sh { --multi: 4px 6px; --c: #123456;"
		" padding: var(--multi) 8px; border: 1px solid var(--c); }\n";
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *button = gtk_button_new_with_label("bt");
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_box_append(GTK_BOX(box), button);
	gtk_widget_add_css_class(button, "bt");
	GtkCssProvider *p = load_provider(css);
	add_provider(p, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	const DtkCssStyle *bs = dtk_widget_get_css_style(box);
	CHECK(bs->padding_top == 5 && bs->padding_right == 6 &&
	      bs->padding_bottom == 5 && bs->padding_left == 6);
	CHECK(bs->margin_top == -1 && bs->margin_right == 2 &&
	      bs->margin_bottom == 3 && bs->margin_left == 4);
	CHECK(bs->border_width == 2);
	CHECK_U32(bs->border_color, 0xffabcdefu);
	CHECK(dtk_css_border_top_color(bs) == 0xffabcdefu);
	CHECK(fabsf(bs->radius - 8.0f) < 0.01f);
	CHECK(fabsf(bs->radius_tl - 5.0f) < 0.01f &&
	      fabsf(bs->radius_tr - 6.0f) < 0.01f &&
	      fabsf(bs->radius_br - 7.0f) < 0.01f &&
	      fabsf(bs->radius_bl - 8.0f) < 0.01f);
	CHECK(bs->border_spacing_x == 3 && bs->border_spacing_y == 4);
	const DtkCssStyle *bts = dtk_widget_get_css_style(button);
	CHECK(bts->border_width == 1);
	CHECK_U32(bts->border_color, 0xff778899u);
	CHECK(dtk_css_border_top(bts) == 3);
	CHECK(dtk_css_border_top_color(bts) == 0xff102030u);
	CHECK(dtk_css_border_right(bts) == 1);
	GtkWidget *none_button = gtk_button_new_with_label("bn");
	gtk_box_append(GTK_BOX(box), none_button);
	gtk_widget_add_css_class(none_button, "bn");
	const DtkCssStyle *bns = dtk_widget_get_css_style(none_button);
	CHECK(bns->border_width == 0);
	CHECK_U32(bns->border_color, 0u);
	CHECK(dtk_css_border_top(bns) == 0);
	GtkWidget *shbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(shbox, "sh");
	gtk_box_append(GTK_BOX(box), shbox);
	const DtkCssStyle *shs = dtk_widget_get_css_style(shbox);
	CHECK(shs->padding_top == 4 && shs->padding_right == 6 &&
	      shs->padding_bottom == 8 && shs->padding_left == 6);
	CHECK(shs->border_width == 1);
	CHECK_U32(shs->border_color, 0xff123456u);
	DtkCssStyle saved_box = *bs;
	DtkCssStyle saved_bt = *bts;
	DtkCssStyle saved_sh = *shs;

	char *canon = gtk_css_provider_to_string(p);
	CHECK(canon != NULL);
	CHECK(canon && strstr(canon, "/*") == NULL);
	CHECK(canon && strstr(canon, "border: 2px solid #abcdef") != NULL);
	CHECK(canon && strstr(canon, "margin: -1px 2px 3px 4px") != NULL);
	CHECK(canon && strstr(canon, "padding: var(--w) calc(") != NULL);
	GtkCssProvider *p2 = gtk_css_provider_new();
	GError *error = NULL;
	CHECK(gtk_css_provider_load_from_string_full(p2, canon ? canon : "", &error));
	CHECK(error == NULL);
	g_clear_error(&error);
	remove_provider(p);
	add_provider(p2, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	const DtkCssStyle *bs2 = dtk_widget_get_css_style(box);
	const DtkCssStyle *bt2 = dtk_widget_get_css_style(button);
	const DtkCssStyle *sh2 = dtk_widget_get_css_style(shbox);
	CHECK(memcmp(bs2, &saved_box, sizeof(DtkCssStyle)) == 0);
	CHECK(memcmp(bt2, &saved_bt, sizeof(DtkCssStyle)) == 0);
	CHECK(memcmp(sh2, &saved_sh, sizeof(DtkCssStyle)) == 0);
	remove_provider(p2);
	g_free(canon);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_compiled_paint_values(void)
{
	const char *css =
		"@define-color shade #123456;\n"
		"box.pxgrad { background-image: linear-gradient(to top, #123456 2px, #abcdef); }\n"
		"box.downgrad { background-image: linear-gradient(#112233 10%, #445566 80%); }\n"
		"box.onegrad { background-image: linear-gradient(#010203); }\n"
		"box.vargrad { background-image: linear-gradient(to top, var(--g1, #010203) 10%, #040506 20%); }\n"
		"box.varpoly { --ls: 0 2px 4px #102030, inset 1px 0 var(--c, #405060);"
		" box-shadow: var(--ls); }\n"
		"box.three { box-shadow: 0 0 0 1px @shade, 0 1px 2px rgba(0, 0, 6, 0.1),"
		" inset 0 -1px 0 transparent; }\n"
		"box.outnone { outline: 2px solid #ff0000; outline: none; }\n"
		"box.outpartial { outline: 3px dashed #abcdef; }\n";
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);
	struct { const char *cls; GtkWidget *w; } items[] = {
		{ "pxgrad", NULL }, { "downgrad", NULL }, { "onegrad", NULL },
		{ "vargrad", NULL }, { "varpoly", NULL }, { "three", NULL },
		{ "outnone", NULL }, { "outpartial", NULL },
	};
	guint n_items = G_N_ELEMENTS(items);
	for (guint i = 0; i < n_items; i++) {
		items[i].w = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
		gtk_widget_add_css_class(items[i].w, items[i].cls);
		gtk_box_append(GTK_BOX(box), items[i].w);
	}
	GtkCssProvider *p = load_provider(css);
	add_provider(p, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	DtkCssStyle saved[G_N_ELEMENTS(items)];
	for (guint i = 0; i < n_items; i++)
		saved[i] = *dtk_widget_get_css_style(items[i].w);

	const DtkCssStyle *s = dtk_widget_get_css_style(items[0].w);
	CHECK(s->bg_image_kind == 1);
	CHECK_U32(s->bg_image_start, 0xff123456u);
	CHECK_U32(s->bg_image_end, 0xffabcdefu);
	CHECK(s->bg_image_start_pos == 2.0f && s->bg_image_start_abs);
	CHECK(s->bg_image_end_pos == 1.0f && !s->bg_image_end_abs);
	s = dtk_widget_get_css_style(items[1].w);
	CHECK(s->bg_image_kind == 2);
	CHECK_U32(s->bg_image_start, 0xff112233u);
	CHECK_U32(s->bg_image_end, 0xff445566u);
	CHECK(fabsf(s->bg_image_start_pos - 0.1f) < 0.001f);
	CHECK(fabsf(s->bg_image_end_pos - 0.8f) < 0.001f);
	s = dtk_widget_get_css_style(items[2].w);
	CHECK(s->bg_image_kind == 2);
	CHECK_U32(s->bg_image_start, 0xff010203u);
	CHECK_U32(s->bg_image_end, 0xff010203u);
	CHECK(s->bg_image_start_pos == 0.0f && s->bg_image_end_pos == 1.0f);
	s = dtk_widget_get_css_style(items[3].w);
	CHECK_U32(s->bg_image_start, 0xff010203u);
	CHECK_U32(s->bg_image_end, 0xff040506u);
	CHECK(fabsf(s->bg_image_start_pos - 0.1f) < 0.001f);
	CHECK(fabsf(s->bg_image_end_pos - 0.2f) < 0.001f);
	s = dtk_widget_get_css_style(items[4].w);
	CHECK(s->n_shadows == 2);
	if (s->n_shadows == 2) {
		CHECK(s->shadows[0].offset_y == 2.0f && s->shadows[0].blur == 4.0f);
		CHECK_U32(s->shadows[0].color, 0xff102030u);
		CHECK(s->shadows[1].inset && s->shadows[1].offset_x == 1.0f);
		CHECK_U32(s->shadows[1].color, 0xff405060u);
	}
	s = dtk_widget_get_css_style(items[5].w);
	CHECK(s->n_shadows == 3);
	if (s->n_shadows == 3) {
		CHECK_U32(s->shadows[0].color, 0xff123456u);
		CHECK(s->shadows[0].spread == 1.0f);
		CHECK(s->shadows[1].blur == 2.0f);
		CHECK_U32(s->shadows[1].color, 0x19000006u);
		CHECK(s->shadows[2].inset && s->shadows[2].offset_y == -1.0f);
		CHECK_U32(s->shadows[2].color, 0x00000000u);
	}
	s = dtk_widget_get_css_style(items[6].w);
	CHECK(s->outline_width == 0 && s->outline_color == 0);
	s = dtk_widget_get_css_style(items[7].w);
	CHECK(s->outline_width == 3);
	CHECK_U32(s->outline_color, 0xffabcdefu);

	char *canon = gtk_css_provider_to_string(p);
	CHECK(canon != NULL);
	CHECK(canon && strstr(canon, "linear-gradient(to top, #123456 2px, #abcdef)") != NULL);
	CHECK(canon && strstr(canon, "linear-gradient(#112233 10%, #445566 80%)") != NULL);
	CHECK(canon && strstr(canon, "box-shadow: 0 0 0 1px @shade, 0 1px 2px 0 #00000619, inset 0 -1px 0 0 #00000000") != NULL);
	CHECK(canon && strstr(canon, "outline: 3px solid #abcdef") != NULL);
	GtkCssProvider *p2 = gtk_css_provider_new();
	GError *error = NULL;
	CHECK(gtk_css_provider_load_from_string_full(p2, canon ? canon : "", &error));
	CHECK(error == NULL);
	g_clear_error(&error);
	/* Canonical output must be a fixed point and preserve all styles. */
	char *canon2 = gtk_css_provider_to_string(p2);
	CHECK(canon && canon2 && strcmp(canon, canon2) == 0);
	g_free(canon2);
	/* Loader structural validation for the new paint opcodes. */
	GBytes *pbytes = provider_binary_bytes(p);
	CHECK(pbytes != NULL);
	if (pbytes) {
		gsize blen = 0;
		const guint8 *bdata = g_bytes_get_data(pbytes, &blen);
		guint32 expr_off = test_rd32(bdata + 96);
		guint32 expr_count = test_rd32(bdata + 100);
		guint32 seen = 0;
		for (guint32 i = 0; i < expr_count; i++) {
			const guint8 *ep = bdata + expr_off + (gsize)i * 24;
			guint8 op = ep[0];
			if (op < DTK_CSS_EXPR_OUTLINE || op > DTK_CSS_EXPR_SHADOW_LIST)
				continue;
			seen |= 1u << (op - DTK_CSS_EXPR_OUTLINE);
			guint8 *copy = g_memdup2(bdata, blen);
			guint8 *mp = copy + expr_off + (gsize)i * 24;
			if (op == DTK_CSS_EXPR_OUTLINE || op == DTK_CSS_EXPR_GRADIENT) {
				mp[2] = 1; /* non-zero reserved byte / payload */
				mp[20] = 1;
			} else if (op == DTK_CSS_EXPR_SHADOW_LAYER) {
				mp[1] = 2; /* invalid unit flags */
			} else {
				mp[16] = 1; /* shadow list payload must be zero */
			}
			test_fix_checksum(copy, blen);
			GBytes *badb = g_bytes_new_take(copy, blen);
			g_clear_error(&error);
			DtkCssBinary *badbin = dtk_css_binary_load(badb, &error);
			CHECK(badbin == NULL && error != NULL);
			dtk_css_binary_free(badbin);
			g_clear_error(&error);
			g_bytes_unref(badb);
		}
		CHECK(seen == 0x0fu);
		g_bytes_unref(pbytes);
	}
	remove_provider(p);
	add_provider(p2, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	for (guint i = 0; i < n_items; i++)
		CHECK(memcmp(dtk_widget_get_css_style(items[i].w), &saved[i],
			     sizeof(DtkCssStyle)) == 0);
	remove_provider(p2);
	g_free(canon);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_style_updates_invalidation(void)
{
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *label = gtk_label_new("child");
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_box_append(GTK_BOX(box), label);
	gtk_widget_add_css_class(box, "x");
	GtkCssProvider *p = load_provider(
		".x { color: #111111; --v: #222222; }\n"
		"label { color: var(--v, #333333); padding: 2px 4px;"
		" border: 1px solid #444444; }\n"
		"box { background-color: #010101; }\n");
	add_provider(p, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	const DtkCssStyle *ls = dtk_widget_get_css_style(label);
	CHECK_U32(ls->color, 0xff222222u);
	CHECK(ls->padding_top == 2 && ls->padding_right == 4);
	CHECK(ls->border_width == 1);
	CHECK_U32(ls->border_color, 0xff444444u);
	CHECK_U32(dtk_widget_get_css_style(box)->background, 0xff010101u);

	CHECK(gtk_css_provider_load_from_string_full(p,
		".x { color: #555555; --v: #666666; }\n"
		"label { color: var(--v); padding: 3px 5px;"
		" border: 2px solid #777777; }\n"
		"box { background-color: #020202; }\n", NULL));
	ls = dtk_widget_get_css_style(label);
	CHECK_U32(ls->color, 0xff666666u);
	CHECK(ls->padding_top == 3 && ls->padding_right == 5);
	CHECK(ls->border_width == 2);
	CHECK_U32(ls->border_color, 0xff777777u);
	CHECK_U32(dtk_widget_get_css_style(box)->background, 0xff020202u);

	GtkCssProvider *high = load_provider("box { background-color: #030303; }\n");
	add_provider(high, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
	CHECK_U32(dtk_widget_get_css_style(box)->background, 0xff030303u);
	remove_provider(high);
	CHECK_U32(dtk_widget_get_css_style(box)->background, 0xff020202u);

	/* Inherited custom property override through a later class rule. */
	gtk_widget_remove_css_class(box, "x");
	CHECK(gtk_css_provider_load_from_string_full(p,
		"label { color: var(--v, #333333); }\n"
		".x { --v: #888888; }\n"
		"box.host { --v: #999999; }\n", NULL));
	CHECK_U32(dtk_widget_get_css_style(label)->color, 0xff333333u);
	gtk_widget_add_css_class(box, "host");
	CHECK_U32(dtk_widget_get_css_style(label)->color, 0xff999999u);
	gtk_widget_remove_css_class(box, "host");
	CHECK_U32(dtk_widget_get_css_style(label)->color, 0xff333333u);
	remove_provider(p);

	/* Theme variant switch invalidates cached styles and restores. */
	guint32 dark_bg = dtk_widget_get_css_style(window)->background;
	guint32 accent_default = 0;
	CHECK(dtk_css_lookup_named_color("accent_color", &accent_default));
	dtk_css_set_theme_variant(FALSE, FALSE, 0);
	guint32 light_bg = dtk_widget_get_css_style(window)->background;
	CHECK(light_bg != dark_bg);
	dtk_css_set_theme_variant(TRUE, FALSE, 0xffaa0000u);
	guint32 accent_custom = 0;
	CHECK(dtk_css_lookup_named_color("accent_color", &accent_custom));
	CHECK(accent_custom != accent_default);
	dtk_css_set_theme_variant(TRUE, FALSE, 0);
	CHECK_U32(dtk_widget_get_css_style(window)->background, dark_bg);
	gtk_window_destroy(GTK_WINDOW(window));
}

static void test_compact_variants(void)
{
	dtk_css_enable_adwaita();
	GtkWidget *win = gtk_window_new();
	/* .compact on a container applies to all descendants via token inherit. */
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(win), box);
	GtkWidget *b = gtk_button_new_with_label("Button");
	GtkWidget *e = gtk_entry_new();
	GtkWidget *sb = gtk_button_new_with_label("Small");
	gtk_widget_add_css_class(sb, "small-button");
	GtkWidget *se = gtk_entry_new();
	gtk_widget_add_css_class(se, "small");
	GtkWidget *s2 = gtk_button_new_with_label("SmallClass");
	gtk_widget_add_css_class(s2, "small");
	GtkWidget *title = gtk_label_new("Title");
	gtk_widget_add_css_class(title, "title-1");
	GtkWidget *plain = gtk_label_new("Plain");
	gtk_box_append(GTK_BOX(box), b);
	gtk_box_append(GTK_BOX(box), e);
	gtk_box_append(GTK_BOX(box), sb);
	gtk_box_append(GTK_BOX(box), se);
	gtk_box_append(GTK_BOX(box), s2);
	gtk_box_append(GTK_BOX(box), title);
	gtk_box_append(GTK_BOX(box), plain);

	/* Default Adwaita density and typography. */
	const DtkCssStyle *st = dtk_widget_get_css_style(b);
	CHECK(st->padding_top == 5 && st->padding_bottom == 5);
	CHECK(st->padding_left == 17 && st->padding_right == 17);
	CHECK(st->min_height == 24 && st->font_size == 15);
	st = dtk_widget_get_css_style(e);
	CHECK(st->min_height == 34 && st->padding_left == 9 && st->padding_right == 9);
	CHECK(st->font_size == 15);
	st = dtk_widget_get_css_style(title);
	CHECK(st->font_size == 27);
	CHECK(dtk_widget_get_css_style(plain)->font_size == 15);

	/* Explicit .small / .small-button variants shrink independently of
	 * .compact: 2x6 padding, 20px min size, 6px radius, 82% font. */
	st = dtk_widget_get_css_style(sb);
	CHECK(st->padding_top == 2 && st->padding_bottom == 2);
	CHECK(st->padding_left == 6 && st->padding_right == 6);
	CHECK(st->min_width == 20 && st->min_height == 20);
	CHECK(st->radius >= 5.99f && st->radius <= 6.01f);
	CHECK(st->font_size == 12);
	st = dtk_widget_get_css_style(s2);
	CHECK(st->padding_top == 2 && st->padding_left == 6);
	CHECK(st->min_width == 20 && st->min_height == 20);
	CHECK(st->font_size == 12);
	st = dtk_widget_get_css_style(se);
	CHECK(st->min_height == 24 && st->padding_top == 1 && st->padding_bottom == 1);
	CHECK(st->font_size == 12);

	/* .compact on the ancestor container overrides root density tokens. */
	gtk_widget_add_css_class(box, "compact");
	st = dtk_widget_get_css_style(b);
	CHECK(st->padding_top == 1 && st->padding_bottom == 1);
	CHECK(st->padding_left == 8 && st->padding_right == 8);
	CHECK(st->min_height == 18);
	CHECK(st->radius >= 3.99f && st->radius <= 4.01f);
	CHECK(st->font_size == 10);
	st = dtk_widget_get_css_style(e);
	CHECK(st->min_height == 24 && st->padding_left == 5 && st->padding_right == 5);
	CHECK(st->font_size == 12);
	st = dtk_widget_get_css_style(title);
	CHECK(st->font_size == 20);
	/* Container .compact also shrinks the inherited root font size. */
	CHECK(dtk_widget_get_css_style(plain)->font_size == 12);
	/* Explicit small variants stay small inside compact containers. */
	st = dtk_widget_get_css_style(sb);
	CHECK(st->padding_left == 6 && st->padding_top == 2);
	CHECK(st->min_height == 20 && st->font_size == 10);
	st = dtk_widget_get_css_style(se);
	CHECK(st->min_height == 20 && st->padding_top == 1);
	gtk_window_destroy(GTK_WINDOW(win));
}

static void test_auto_compact_window(void)
{
	dtk_css_enable_adwaita();
	GtkWindow *win = g_object_new(GTK_TYPE_WINDOW, NULL);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *label = gtk_label_new("Plain");
	gtk_window_set_child(win, box);
	gtk_box_append(GTK_BOX(box), label);
	gtk_window_set_default_size(win, 240, 320);
	gtk_window_present(win);
	gdk_display_sync(gdk_display_get_default());
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(win), "compact"));
	CHECK(dtk_widget_get_css_style(label)->font_size == 12);
	gtk_window_destroy(win);

	win = g_object_new(GTK_TYPE_WINDOW, NULL);
	box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	label = gtk_label_new("Plain");
	gtk_window_set_child(win, box);
	gtk_box_append(GTK_BOX(box), label);
	gtk_window_set_default_size(win, 1280, 900);
	gtk_window_present(win);
	gdk_display_sync(gdk_display_get_default());
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(win), "compact"));
	CHECK(dtk_widget_get_css_style(label)->font_size == 15);
	gtk_window_destroy(win);

	/* Apps that already set .compact keep it, and the legacy test opt-out
	 * disables automatic toggling without touching an explicit class. */
	win = g_object_new(GTK_TYPE_WINDOW, NULL);
	gtk_widget_add_css_class(GTK_WIDGET(win), "compact");
	gtk_window_set_default_size(win, 1280, 900);
	gtk_window_present(win);
	gdk_display_sync(gdk_display_get_default());
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(win), "compact"));
	gtk_window_destroy(win);
}

static void test_compact_metrics_and_root_font(void)
{
	dtk_css_enable_adwaita();
	/* A real auto-compacted 240x320 window: build representative widgets and
	 * verify the compact token geometry vs a 1280x900 window. */
	GtkWindow *cwin = g_object_new(GTK_TYPE_WINDOW, NULL);
	GtkWidget *cbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *cbtn = gtk_button_new_with_label("Button");
	GtkWidget *centry = gtk_entry_new();
	GtkWidget *cspin = gtk_spin_button_new_with_range(0, 10, 1);
	GtkWidget *cdd = gtk_drop_down_new(NULL, NULL);
	GtkWidget *cmb = gtk_menu_button_new();
	GtkWidget *ctog = gtk_toggle_button_new_with_label("Toggle");
	GtkWidget *crow = g_object_new(GTK_TYPE_LIST_BOX_ROW, NULL);
	GtkWidget *cheader = gtk_header_bar_new();
	GtkWidget *clabel = gtk_label_new("Plain");
	gtk_box_append(GTK_BOX(cbox), centry);
	gtk_box_append(GTK_BOX(cbox), cspin);
	gtk_box_append(GTK_BOX(cbox), cdd);
	gtk_box_append(GTK_BOX(cbox), cmb);
	gtk_box_append(GTK_BOX(cbox), ctog);
	gtk_box_append(GTK_BOX(cbox), crow);
	gtk_box_append(GTK_BOX(cbox), cbtn);
	gtk_box_append(GTK_BOX(cbox), cheader);
	gtk_box_append(GTK_BOX(cbox), clabel);
	gtk_window_set_child(cwin, cbox);
	gtk_window_set_title(cwin, "compact");
	/* headerbar as window titlebar is exercised separately via style */
	gtk_window_set_default_size(cwin, 240, 320);
	gtk_window_present(cwin);
	gdk_display_sync(gdk_display_get_default());
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(cwin), "compact"));

	const DtkCssStyle *st = dtk_widget_get_css_style(cbtn);
	CHECK(st->padding_top == 1 && st->padding_bottom == 1);
	CHECK(st->padding_left == 8 && st->padding_right == 8);
	CHECK(st->min_height == 18 && st->min_width == 14);
	CHECK(st->radius >= 3.99f && st->radius <= 4.01f);
	CHECK(st->font_size == 10);
	st = dtk_widget_get_css_style(centry);
	CHECK(st->min_height == 24 && st->padding_left == 5 && st->padding_right == 5);
	CHECK(st->padding_top == 0 && st->padding_bottom == 0);
	CHECK(st->radius >= 3.99f && st->radius <= 4.01f && st->font_size == 12);
	st = dtk_widget_get_css_style(cspin);
	CHECK(st->min_height == 24 && st->min_width == 38);
	CHECK(st->padding_top == 1 && st->padding_bottom == 1);
	CHECK(st->padding_left == 4 && st->padding_right == 4);
	st = dtk_widget_get_css_style(cdd);
	CHECK(st->min_height == 24 && st->padding_left == 4 && st->padding_right == 4);
	CHECK(st->padding_top == 1 && st->padding_bottom == 1 && st->font_size == 12);
	GtkWidget *mbbtn = gtk_widget_get_first_child(cmb);
	CHECK(mbbtn != NULL);
	st = dtk_widget_get_css_style(mbbtn);
	CHECK(st->min_height == 18 && st->padding_top == 1 && st->padding_left == 2);
	st = dtk_widget_get_css_style(ctog);
	CHECK(st->min_height == 18 && st->padding_left == 8 && st->font_size == 10);
	st = dtk_widget_get_css_style(crow);
	CHECK(st->min_height == 34);
	CHECK(st->padding_top == 1 && st->padding_bottom == 1);
	CHECK(st->padding_left == 6 && st->padding_right == 6);
	st = dtk_widget_get_css_style(clabel);
	CHECK(st->font_size == 12);
	st = dtk_widget_get_css_style(cheader);
	CHECK(st->min_height == 32 && st->padding_top == 2 && st->padding_bottom == 2);
	CHECK(st->padding_left == 4 && st->padding_right == 4);

	/* Changing the root font size scales all rem tokens coherently. */
	GtkCssProvider *root_font = load_provider("window { font-size: 18px; }\n");
	add_provider(root_font, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	st = dtk_widget_get_css_style(cheader);
	CHECK(st->min_height == 48); /* 2.66667rem * 18px */
	st = dtk_widget_get_css_style(crow);
	CHECK(st->min_height == 51); /* 2.83333rem * 18px */
	st = dtk_widget_get_css_style(cbtn);
	CHECK(st->padding_left == 12 && st->padding_right == 12); /* 0.66667rem * 18 */
	st = dtk_widget_get_css_style(clabel);
	CHECK(st->font_size == 18);
	remove_provider(root_font);
	st = dtk_widget_get_css_style(cheader);
	CHECK(st->min_height == 32);
	gtk_window_destroy(cwin);

	GtkWindow *nwin = g_object_new(GTK_TYPE_WINDOW, NULL);
	GtkWidget *nbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *nbtn = gtk_button_new_with_label("Button");
	GtkWidget *nentry = gtk_entry_new();
	GtkWidget *nspin = gtk_spin_button_new_with_range(0, 10, 1);
	GtkWidget *ndd = gtk_drop_down_new(NULL, NULL);
	GtkWidget *nrow = g_object_new(GTK_TYPE_LIST_BOX_ROW, NULL);
	GtkWidget *nheader = gtk_header_bar_new();
	gtk_box_append(GTK_BOX(nbox), nentry);
	gtk_box_append(GTK_BOX(nbox), nspin);
	gtk_box_append(GTK_BOX(nbox), ndd);
	gtk_box_append(GTK_BOX(nbox), nrow);
	gtk_box_append(GTK_BOX(nbox), nbtn);
	gtk_window_set_child(nwin, nbox);
	gtk_window_set_default_size(nwin, 1280, 900);
	gtk_window_present(nwin);
	gdk_display_sync(gdk_display_get_default());
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(nwin), "compact"));
	st = dtk_widget_get_css_style(nbtn);
	CHECK(st->padding_top == 5 && st->padding_bottom == 5);
	CHECK(st->padding_left == 17 && st->padding_right == 17);
	CHECK(st->min_height == 24 && st->font_size == 15);
	st = dtk_widget_get_css_style(nentry);
	CHECK(st->min_height == 34 && st->padding_left == 9 && st->font_size == 15);
	st = dtk_widget_get_css_style(nspin);
	CHECK(st->min_height == 34 && st->min_width == 60);
	st = dtk_widget_get_css_style(ndd);
	CHECK(st->min_height == 34 && st->padding_left == 10 && st->font_size == 15);
	st = dtk_widget_get_css_style(nrow);
	CHECK(st->min_height == 0 && st->padding_top == 2 && st->padding_left == 2);
	st = dtk_widget_get_css_style(nheader);
	CHECK(st->min_height == 47 && st->padding_top == 6 && st->padding_left == 7);
	gtk_window_destroy(nwin);

	/* Text-provider rem/em lengths resolve against the root/own font size. */
	GtkCssProvider *rel = load_provider(
		"window { font-size: 20px; }\n"
		".t-rem { padding: 1rem; margin: 0.5rem; min-height: 2rem; }\n"
		".t-em { font-size: 10px; padding: 1em; margin: 0.5em; min-height: 2em; }\n");
	GtkWindow *rwin = g_object_new(GTK_TYPE_WINDOW, NULL);
	dtk_window_set_auto_compact_enabled(rwin, FALSE);
	GtkWidget *rbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *trem = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(trem, "t-rem");
	GtkWidget *tem = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_add_css_class(tem, "t-em");
	gtk_box_append(GTK_BOX(rbox), trem);
	gtk_box_append(GTK_BOX(rbox), tem);
	gtk_window_set_child(rwin, rbox);
	add_provider(rel, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	st = dtk_widget_get_css_style(trem);
	CHECK(st->padding_top == 20 && st->padding_left == 20);
	CHECK(st->margin_top == 10 && st->margin_left == 10);
	CHECK(st->min_height == 40);
	st = dtk_widget_get_css_style(tem);
	CHECK(st->font_size == 10);
	CHECK(st->padding_top == 10 && st->padding_left == 10);
	CHECK(st->margin_top == 5 && st->margin_left == 5);
	CHECK(st->min_height == 20);
	/* Root font override cascades through rem but not static em styles. */
	remove_provider(rel);
	rel = load_provider("window { font-size: 30px; }\n"
			    ".t-rem { padding: 1rem; margin: 0.5rem; min-height: 2rem; }\n"
			    ".t-em { font-size: 10px; padding: 1em; margin: 0.5em; min-height: 2em; }\n");
	add_provider(rel, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	st = dtk_widget_get_css_style(trem);
	CHECK(st->padding_top == 30 && st->padding_left == 30);
	CHECK(st->margin_top == 15 && st->min_height == 60);
	st = dtk_widget_get_css_style(tem);
	CHECK(st->padding_top == 10 && st->padding_left == 10);
	CHECK(st->min_height == 20);
	remove_provider(rel);
	gtk_window_destroy(rwin);
}

static void test_compact_resize_transitions(void)
{
	dtk_css_enable_adwaita();
	gdk_headless_set_csd_enabled(FALSE);
	GtkWindow *win = g_object_new(GTK_TYPE_WINDOW, NULL);
	GtkWidget *label = gtk_label_new("Plain");
	gtk_window_set_child(win, label);
	gtk_window_set_default_size(win, 1280, 900);
	gtk_window_present(win);
	gdk_display_sync(gdk_display_get_default());
	CHECK(!gtk_widget_has_css_class(GTK_WIDGET(win), "compact"));
	GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(win));
	CHECK(surface != NULL);

	struct { int w, h; gboolean compact; } cases[] = {
		{ 320, 900, TRUE },   /* width exactly at threshold */
		{ 321, 900, FALSE },
		{ 800, 360, TRUE },   /* height exactly at threshold */
		{ 800, 361, FALSE },
		{ 240, 320, TRUE },
		{ 1280, 900, FALSE },
		{ 240, 900, TRUE },
		{ 1280, 320, TRUE },
		{ 321, 361, FALSE },
	};
	for (gsize i = 0; i < G_N_ELEMENTS(cases); i++) {
		CHECK(dtk_gdk_surface_configure(surface, cases[i].w, cases[i].h));
		dtk_window_request_layout(win);
		gdk_display_sync(gdk_display_get_default());
		gboolean got = gtk_widget_has_css_class(GTK_WIDGET(win), "compact");
		if (got != cases[i].compact) {
			fprintf(stderr, "FAIL resize %dx%d: compact=%d expected=%d\n",
				cases[i].w, cases[i].h, got, cases[i].compact);
			failures++;
		}
		CHECK(dtk_widget_get_css_style(label)->font_size ==
		      (cases[i].compact ? 12 : 15));
	}
	/* App-owned .compact is preserved across a resize back to large. */
	gtk_widget_add_css_class(GTK_WIDGET(win), "compact");
	CHECK(dtk_gdk_surface_configure(surface, 1280, 900));
	dtk_window_request_layout(win);
	gdk_display_sync(gdk_display_get_default());
	CHECK(gtk_widget_has_css_class(GTK_WIDGET(win), "compact"));
	gtk_window_destroy(win);
	gdk_headless_set_csd_enabled(TRUE);
}

static void test_adwaita_style_classes(void)
{
	dtk_css_enable_adwaita();
	GtkWidget *window = gtk_window_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_window_set_child(GTK_WINDOW(window), box);
	GtkWidget *pill = gtk_button_new_with_label("Pill");
	gtk_widget_add_css_class(pill, "pill");
	GtkWidget *sugg = gtk_button_new_with_label("Go");
	gtk_widget_add_css_class(sugg, "pill");
	gtk_widget_add_css_class(sugg, "suggested-action");
	GtkWidget *circ = gtk_button_new_from_icon_name("list-add-symbolic");
	gtk_widget_add_css_class(circ, "circular");
	GtkWidget *opaque = gtk_button_new_with_label("Opaque");
	gtk_widget_add_css_class(opaque, "opaque");
	GtkWidget *flat = gtk_button_new_with_label("Flat");
	gtk_widget_add_css_class(flat, "flat");
	GtkWidget *linkb = gtk_button_new_with_label("Link");
	gtk_widget_add_css_class(linkb, "link");
	GtkWidget *entry_pill = gtk_entry_new();
	gtk_widget_add_css_class(entry_pill, "pill");
	GtkWidget *entry_flat = gtk_entry_new();
	gtk_widget_add_css_class(entry_flat, "flat");
	GtkWidget *spin = gtk_spin_button_new_with_range(0, 10, 1);
	gtk_widget_add_css_class(spin, "pill");
	GtkWidget *drop = gtk_drop_down_new(NULL, NULL);
	gtk_widget_add_css_class(drop, "pill");
	GtkWidget *linked_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_widget_add_css_class(linked_box, "linked");
	GtkWidget *lb1 = gtk_button_new_with_label("A");
	GtkWidget *lb2 = gtk_button_new_with_label("B");
	GtkWidget *lb3 = gtk_button_new_with_label("C");
	gtk_box_append(GTK_BOX(linked_box), lb1);
	gtk_box_append(GTK_BOX(linked_box), lb2);
	gtk_box_append(GTK_BOX(linked_box), lb3);
	GtkWidget *list = gtk_list_box_new();
	gtk_widget_add_css_class(list, "boxed-list-separate");
	GtkWidget *separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(separator, "spacer");
	gtk_box_append(GTK_BOX(box), pill);
	gtk_box_append(GTK_BOX(box), sugg);
	gtk_box_append(GTK_BOX(box), circ);
	gtk_box_append(GTK_BOX(box), opaque);
	gtk_box_append(GTK_BOX(box), flat);
	gtk_box_append(GTK_BOX(box), linkb);
	gtk_box_append(GTK_BOX(box), entry_pill);
	gtk_box_append(GTK_BOX(box), entry_flat);
	gtk_box_append(GTK_BOX(box), spin);
	gtk_box_append(GTK_BOX(box), drop);
	gtk_box_append(GTK_BOX(box), linked_box);
	gtk_box_append(GTK_BOX(box), list);
	gtk_box_append(GTK_BOX(box), separator);

	guint32 accent = 0, accent_bg = 0, card_bg = 0, opaque_bg = 0;
	CHECK(dtk_css_lookup_named_color("accent_color", &accent));
	CHECK(dtk_css_lookup_named_color("accent_bg_color", &accent_bg));
	CHECK(dtk_css_lookup_named_color("card_bg_color", &card_bg));
	CHECK(dtk_css_lookup_named_color("dtk_opaque_button_bg", &opaque_bg));

	const DtkCssStyle *st = dtk_widget_get_css_style(pill);
	CHECK(st->radius >= 9999.0f);
	CHECK(st->padding_left == 32 && st->padding_right == 32);
	CHECK(st->padding_top == 10 && st->padding_bottom == 10);
	st = dtk_widget_get_css_style(sugg);
	CHECK_U32(st->background, accent_bg);
	CHECK(st->radius >= 9999.0f && st->padding_left == 32);
	st = dtk_widget_get_css_style(circ);
	CHECK(st->radius >= 9999.0f);
	CHECK(st->min_width == 34 && st->min_height == 34);
	CHECK(st->padding_left == 0 && st->padding_right == 0);
	st = dtk_widget_get_css_style(opaque);
	CHECK_U32(st->background, opaque_bg);
	st = dtk_widget_get_css_style(flat);
	CHECK_U32(st->background, 0u);
	st = dtk_widget_get_css_style(linkb);
	CHECK_U32(st->background, 0u);
	CHECK_U32(st->color, accent);
	CHECK(st->padding_left == 0 && st->min_width == 0);
	st = dtk_widget_get_css_style(entry_pill);
	CHECK(st->radius >= 9999.0f);
	CHECK(st->padding_left == 14 && st->padding_right == 14);
	st = dtk_widget_get_css_style(entry_flat);
	CHECK_U32(st->background, 0u);
	CHECK(st->border_width == 0);
	st = dtk_widget_get_css_style(spin);
	CHECK(st->radius >= 9999.0f);
	CHECK(st->padding_left == 14);
	st = dtk_widget_get_css_style(drop);
	CHECK(st->radius >= 9999.0f && st->padding_left == 16);
	st = dtk_widget_get_css_style(list);
	CHECK_U32(st->background, card_bg);
	CHECK(st->radius >= 12.0f && st->radius < 13.0f);
	st = dtk_widget_get_css_style(separator);
	CHECK_U32(st->background, 0u);
	/* Linked horizontal buttons: outer corners rounded, inner corners 0, and
	 * adjacent buttons overlap by 1px (upstream .linked corners). */
	float linked_r[3][4];
	for (int i = 0; i < 3; i++) {
		GtkWidget *b = i == 0 ? lb1 : (i == 1 ? lb2 : lb3);
		const DtkCssStyle *lst = dtk_widget_get_css_style(b);
		dtk_css_style_get_radii(lst, 0.0f, linked_r[i]);
		CHECK(lst->margin_left == (i == 0 ? 0 : -1));
	}
	/* Order is TL, TR, BR, BL: first has rounded TL/BL, zero TR/BR. */
	CHECK(linked_r[0][0] > 8.0f && linked_r[0][3] > 8.0f);
	CHECK(linked_r[0][1] == 0.0f && linked_r[0][2] == 0.0f);
	CHECK(linked_r[1][0] == 0.0f && linked_r[1][1] == 0.0f &&
	      linked_r[1][2] == 0.0f && linked_r[1][3] == 0.0f);
	CHECK(linked_r[2][1] > 8.0f && linked_r[2][2] > 8.0f);
	CHECK(linked_r[2][0] == 0.0f && linked_r[2][3] == 0.0f);
	gtk_window_destroy(GTK_WINDOW(window));
}

int main(void)
{
	test_pre_display_provider();
	if (!gtk_init_check()) {
		fprintf(stderr, "test-css: gtk_init_check failed\n");
		return 1;
	}
	test_parser_and_cascade();
	test_selectors();
	test_inheritance_variables_calc();
	test_colors();
	test_errors();
	test_rendering_and_reload();
	test_style_context_and_canonical();
	test_animation_parsing();
	test_css_compat_features();
	test_app_style_features();
	test_side_borders_and_dropdown_button_selector();
	test_at_rule_prelude_skipping();
	test_compiled_binary_css();
	test_selector_index_and_buckets();
	test_compiled_shorthands_and_roundtrip();
	test_compiled_paint_values();
	test_style_updates_invalidation();
	test_adwaita_style_classes();
	test_compact_variants();
	test_compact_metrics_and_root_font();
	test_compact_resize_transitions();
	test_auto_compact_window();
	if (failures) {
		fprintf(stderr, "test-css: %d failure(s)\n", failures);
		return 1;
	}
	printf("test-css: all checks passed\n");
	return 0;
}

#endif /* DTK_CSS_COMPAT_PROBE */
