/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Standalone public header compile/link smoke test (-Wall -Wextra -Werror).
 * Verifies type macros, enum values and representative API symbols.
 */
#include <vte/vte.h>

#include <string.h>

_Static_assert(VTE_MAJOR_VERSION == 0, "major version");
_Static_assert(VTE_MINOR_VERSION == 84, "minor version");
_Static_assert(VTE_MICRO_VERSION == 3, "micro version");
_Static_assert(VTE_FORMAT_TEXT == 1 && VTE_FORMAT_HTML == 2, "VteFormat values");
_Static_assert(VTE_CURSOR_SHAPE_BLOCK == 0 && VTE_CURSOR_SHAPE_IBEAM == 1 &&
	       VTE_CURSOR_SHAPE_UNDERLINE == 2, "VteCursorShape values");
_Static_assert(VTE_CURSOR_BLINK_SYSTEM == 0 && VTE_CURSOR_BLINK_ON == 1 &&
	       VTE_CURSOR_BLINK_OFF == 2, "VteCursorBlinkMode values");
_Static_assert(VTE_TEXT_BLINK_NEVER == 0 && VTE_TEXT_BLINK_ALWAYS == 3,
	       "VteTextBlinkMode values");
_Static_assert(VTE_PTY_DEFAULT == 0 && VTE_PTY_NO_SESSION == (1 << 5) &&
	       VTE_PTY_NO_CTTY == (1 << 6), "VtePtyFlags values");
_Static_assert(VTE_SPAWN_NO_PARENT_ENVV == (1 << 25), "spawn flag");
_Static_assert(GTK_CHECK_VERSION(4, 24, 0), "GTK 4.24 required");

int main(void)
{
	if (!VTE_CHECK_VERSION(0, 84, 3))
		return 1;
	if (vte_get_major_version() != 0 || vte_get_minor_version() != 84 ||
	    vte_get_micro_version() != 3)
		return 2;
	if (strstr(vte_get_features(), "sixel") != NULL)
		return 3;
	if (vte_get_feature_flags() != 0)
		return 4;

	GType types[] = {
		VTE_TYPE_TERMINAL, VTE_TYPE_PTY, VTE_TYPE_CURSOR_BLINK_MODE,
		VTE_TYPE_CURSOR_SHAPE, VTE_TYPE_TEXT_BLINK_MODE, VTE_TYPE_ERASE_BINDING,
		VTE_TYPE_FORMAT, VTE_TYPE_ALIGN, VTE_TYPE_PTY_FLAGS,
	};
	for (unsigned i = 0; i < G_N_ELEMENTS(types); i++) {
		if (types[i] == 0)
			return 5;
	}

	/* Link/API surface references that are compile-time checked. */
	VteTerminal *term = VTE_TERMINAL(vte_terminal_new());
	if (!term || !VTE_IS_TERMINAL(term))
		return 6;
	VteTerminalClass *klass = VTE_TERMINAL_GET_CLASS(term);
	if (!klass || !VTE_IS_TERMINAL_CLASS(klass))
		return 7;
	if (g_object_is_floating(term))
		g_object_ref_sink(term);
	g_object_unref(term);
	return 0;
}
