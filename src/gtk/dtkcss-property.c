/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Known CSS property name <-> ID table shared by stack and host compiler. */
#include "dtkcss-private.h"

#include <string.h>

static const char *const property_names[DTK_CSS_PROP_COUNT] = {
	[DTK_CSS_PROP_UNKNOWN] = NULL,
	[DTK_CSS_PROP_COLOR] = "color",
	[DTK_CSS_PROP_BACKGROUND_COLOR] = "background-color",
	[DTK_CSS_PROP_BACKGROUND] = "background",
	[DTK_CSS_PROP_BACKGROUND_IMAGE] = "background-image",
	[DTK_CSS_PROP_BORDER_COLOR] = "border-color",
	[DTK_CSS_PROP_BORDER_WIDTH] = "border-width",
	[DTK_CSS_PROP_BORDER_STYLE] = "border-style",
	[DTK_CSS_PROP_BORDER] = "border",
	[DTK_CSS_PROP_BORDER_TOP] = "border-top",
	[DTK_CSS_PROP_BORDER_RIGHT] = "border-right",
	[DTK_CSS_PROP_BORDER_BOTTOM] = "border-bottom",
	[DTK_CSS_PROP_BORDER_LEFT] = "border-left",
	[DTK_CSS_PROP_BORDER_TOP_WIDTH] = "border-top-width",
	[DTK_CSS_PROP_BORDER_RIGHT_WIDTH] = "border-right-width",
	[DTK_CSS_PROP_BORDER_BOTTOM_WIDTH] = "border-bottom-width",
	[DTK_CSS_PROP_BORDER_LEFT_WIDTH] = "border-left-width",
	[DTK_CSS_PROP_BORDER_TOP_COLOR] = "border-top-color",
	[DTK_CSS_PROP_BORDER_RIGHT_COLOR] = "border-right-color",
	[DTK_CSS_PROP_BORDER_BOTTOM_COLOR] = "border-bottom-color",
	[DTK_CSS_PROP_BORDER_LEFT_COLOR] = "border-left-color",
	[DTK_CSS_PROP_BORDER_TOP_STYLE] = "border-top-style",
	[DTK_CSS_PROP_BORDER_RIGHT_STYLE] = "border-right-style",
	[DTK_CSS_PROP_BORDER_BOTTOM_STYLE] = "border-bottom-style",
	[DTK_CSS_PROP_BORDER_LEFT_STYLE] = "border-left-style",
	[DTK_CSS_PROP_BORDER_RADIUS] = "border-radius",
	[DTK_CSS_PROP_BORDER_SPACING] = "border-spacing",
	[DTK_CSS_PROP_PADDING] = "padding",
	[DTK_CSS_PROP_MARGIN] = "margin",
	[DTK_CSS_PROP_PADDING_TOP] = "padding-top",
	[DTK_CSS_PROP_PADDING_RIGHT] = "padding-right",
	[DTK_CSS_PROP_PADDING_BOTTOM] = "padding-bottom",
	[DTK_CSS_PROP_PADDING_LEFT] = "padding-left",
	[DTK_CSS_PROP_MARGIN_TOP] = "margin-top",
	[DTK_CSS_PROP_MARGIN_RIGHT] = "margin-right",
	[DTK_CSS_PROP_MARGIN_BOTTOM] = "margin-bottom",
	[DTK_CSS_PROP_MARGIN_LEFT] = "margin-left",
	[DTK_CSS_PROP_MIN_WIDTH] = "min-width",
	[DTK_CSS_PROP_MIN_HEIGHT] = "min-height",
	[DTK_CSS_PROP_OPACITY] = "opacity",
	[DTK_CSS_PROP_TRANSFORM] = "transform",
	[DTK_CSS_PROP_FONT_SIZE] = "font-size",
	[DTK_CSS_PROP_GTK_ICON_SIZE] = "-gtk-icon-size",
	[DTK_CSS_PROP_FONT_WEIGHT] = "font-weight",
	[DTK_CSS_PROP_FONT_STYLE] = "font-style",
	[DTK_CSS_PROP_FONT_FAMILY] = "font-family",
	[DTK_CSS_PROP_FONT] = "font",
	[DTK_CSS_PROP_OUTLINE_COLOR] = "outline-color",
	[DTK_CSS_PROP_OUTLINE_WIDTH] = "outline-width",
	[DTK_CSS_PROP_OUTLINE_OFFSET] = "outline-offset",
	[DTK_CSS_PROP_OUTLINE] = "outline",
	[DTK_CSS_PROP_BOX_SHADOW] = "box-shadow",
	[DTK_CSS_PROP_TRANSITION] = "transition",
	[DTK_CSS_PROP_TRANSITION_PROPERTY] = "transition-property",
	[DTK_CSS_PROP_TRANSITION_DURATION] = "transition-duration",
	[DTK_CSS_PROP_TRANSITION_DELAY] = "transition-delay",
	[DTK_CSS_PROP_TRANSITION_TIMING_FUNCTION] = "transition-timing-function",
	[DTK_CSS_PROP_ANIMATION] = "animation",
	[DTK_CSS_PROP_ANIMATION_NAME] = "animation-name",
	[DTK_CSS_PROP_ANIMATION_DURATION] = "animation-duration",
	[DTK_CSS_PROP_ANIMATION_DELAY] = "animation-delay",
	[DTK_CSS_PROP_ANIMATION_TIMING_FUNCTION] = "animation-timing-function",
	[DTK_CSS_PROP_ANIMATION_ITERATION_COUNT] = "animation-iteration-count",
	[DTK_CSS_PROP_ANIMATION_DIRECTION] = "animation-direction",
	[DTK_CSS_PROP_ANIMATION_FILL_MODE] = "animation-fill-mode",
	[DTK_CSS_PROP_ANIMATION_PLAY_STATE] = "animation-play-state",
	[DTK_CSS_PROP_BORDER_TOP_LEFT_RADIUS] = "border-top-left-radius",
	[DTK_CSS_PROP_BORDER_TOP_RIGHT_RADIUS] = "border-top-right-radius",
	[DTK_CSS_PROP_BORDER_BOTTOM_RIGHT_RADIUS] = "border-bottom-right-radius",
	[DTK_CSS_PROP_BORDER_BOTTOM_LEFT_RADIUS] = "border-bottom-left-radius",
};

GQuark dtk_css_error_quark(void)
{
	return g_quark_from_static_string("GTK_CSS_PROVIDER_ERROR");
}

guint16 dtk_css_property_id_from_name(const char *name)
{
	if (!name || !*name)
		return DTK_CSS_PROP_UNKNOWN;
	for (guint i = 1; i < G_N_ELEMENTS(property_names); i++) {
		if (property_names[i] && strcmp(property_names[i], name) == 0)
			return (guint16)i;
	}
	return DTK_CSS_PROP_UNKNOWN;
}

const char *dtk_css_property_name(guint16 id)
{
	if (id >= DTK_CSS_PROP_COUNT)
		return NULL;
	return property_names[id];
}
