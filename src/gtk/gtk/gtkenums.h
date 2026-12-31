/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GTK enumerations. */
#ifndef __GTK_ENUMS_H__
#define __GTK_ENUMS_H__

#include <glib.h>

/**
 * SECTION:gtkenums
 * @title: GTK Enumerations
 * @short_description: Shared GTK enumerations
 *
 * Shared GTK enumerations
 */

G_BEGIN_DECLS

/**
 * GtkOrientation:
 * @GTK_ORIENTATION_HORIZONTAL: horizontal layout
 * @GTK_ORIENTATION_VERTICAL: vertical layout
 *
 * Represents the orientation of widgets and containers.
 *
 * Since: 4.0
 */
/**
 * GTK_TYPE_MESSAGE_TYPE:
 *
 * Gets the #GType of #GtkMessageType.
 */
#define GTK_TYPE_MESSAGE_TYPE (gtk_message_type_get_type())
DTK_PUBLIC GType gtk_message_type_get_type(void);

/**
 * GtkMessageType:
 * @GTK_MESSAGE_INFO: informational message
 * @GTK_MESSAGE_WARNING: non-fatal warning message
 * @GTK_MESSAGE_QUESTION: question requiring a choice
 * @GTK_MESSAGE_ERROR: fatal error message
 * @GTK_MESSAGE_OTHER: none of the above
 *
 * The type of message being displayed in a message dialog or toast.
 */
typedef enum {
	GTK_MESSAGE_INFO,
	GTK_MESSAGE_WARNING,
	GTK_MESSAGE_QUESTION,
	GTK_MESSAGE_ERROR,
	GTK_MESSAGE_OTHER
} GtkMessageType;

typedef enum {
	GTK_ORIENTATION_HORIZONTAL,
	GTK_ORIENTATION_VERTICAL
} GtkOrientation;

/**
 * GtkAlign:
 * @GTK_ALIGN_FILL: fill the allocated area
 * @GTK_ALIGN_START: align at the start
 * @GTK_ALIGN_END: align at the end
 * @GTK_ALIGN_CENTER: align in the center
 * @GTK_ALIGN_BASELINE_FILL: align to the baseline, filling the area
 * @GTK_ALIGN_BASELINE_CENTER: align to the baseline, centered
 * @GTK_ALIGN_BASELINE_START: align to the baseline at the start
 * @GTK_ALIGN_BASELINE_END: align to the baseline at the end
 *
 * Controls how a widget is aligned within the space given to it.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_ALIGN_FILL,
	GTK_ALIGN_START,
	GTK_ALIGN_END,
	GTK_ALIGN_CENTER,
	GTK_ALIGN_BASELINE_FILL,
	GTK_ALIGN_BASELINE_CENTER,
	GTK_ALIGN_BASELINE_START,
	GTK_ALIGN_BASELINE_END
} GtkAlign;

/**
 * GtkSizeRequestMode:
 * @GTK_SIZE_REQUEST_CONSTANT_SIZE: constant size
 * @GTK_SIZE_REQUEST_HEIGHT_FOR_WIDTH: height depends on width
 * @GTK_SIZE_REQUEST_WIDTH_FOR_HEIGHT: width depends on height
 *
 * Specifies how a widget's size request depends on its opposite dimension.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_SIZE_REQUEST_CONSTANT_SIZE,
	GTK_SIZE_REQUEST_HEIGHT_FOR_WIDTH,
	GTK_SIZE_REQUEST_WIDTH_FOR_HEIGHT
} GtkSizeRequestMode;

/**
 * GtkStateFlags:
 * @GTK_STATE_FLAG_NORMAL: no state
 * @GTK_STATE_FLAG_ACTIVE: pressed/active
 * @GTK_STATE_FLAG_PRELIGHT: pointer hovering
 * @GTK_STATE_FLAG_SELECTED: selected
 * @GTK_STATE_FLAG_INSENSITIVE: not sensitive
 * @GTK_STATE_FLAG_INCONSISTENT: inconsistent
 * @GTK_STATE_FLAG_FOCUSED: has keyboard focus
 * @GTK_STATE_FLAG_BACKDROP: window is not active
 * @GTK_STATE_FLAG_DIR_LTR: left-to-right direction
 * @GTK_STATE_FLAG_DIR_RTL: right-to-left direction
 * @GTK_STATE_FLAG_FOCUS_VISIBLE: focus should be drawn
 * @GTK_STATE_FLAG_FOCUS_WITHIN: a descendant has focus
 * @GTK_STATE_FLAG_CHECKED: checked
 * @GTK_STATE_FLAG_DROP_ACTIVE: drop target active
 *
 * Flags describing the state of a widget for styling and rendering.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_STATE_FLAG_NORMAL = 0,
	GTK_STATE_FLAG_ACTIVE = 1 << 0,
	GTK_STATE_FLAG_PRELIGHT = 1 << 1,
	GTK_STATE_FLAG_SELECTED = 1 << 2,
	GTK_STATE_FLAG_INSENSITIVE = 1 << 3,
	GTK_STATE_FLAG_INCONSISTENT = 1 << 4,
	GTK_STATE_FLAG_FOCUSED = 1 << 5,
	GTK_STATE_FLAG_BACKDROP = 1 << 6,
	GTK_STATE_FLAG_DIR_LTR = 1 << 7,
	GTK_STATE_FLAG_DIR_RTL = 1 << 8,
	GTK_STATE_FLAG_LINK = 1 << 9,
	GTK_STATE_FLAG_VISITED = 1 << 10,
	GTK_STATE_FLAG_CHECKED = 1 << 11,
	GTK_STATE_FLAG_DROP_ACTIVE = 1 << 12,
	GTK_STATE_FLAG_FOCUS_VISIBLE = 1 << 13,
	GTK_STATE_FLAG_FOCUS_WITHIN = 1 << 14
} GtkStateFlags;

/**
 * GtkJustification:
 * @GTK_JUSTIFY_LEFT: left
 * @GTK_JUSTIFY_RIGHT: right
 * @GTK_JUSTIFY_CENTER: center
 * @GTK_JUSTIFY_FILL: fill
 *
 * Describes how text is justified inside its allocated area.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_JUSTIFY_LEFT,
	GTK_JUSTIFY_RIGHT,
	GTK_JUSTIFY_CENTER,
	GTK_JUSTIFY_FILL
} GtkJustification;

/**
 * GtkOverflow:
 * @GTK_OVERFLOW_VISIBLE: content may overflow
 * @GTK_OVERFLOW_HIDDEN: clip content
 * @GTK_OVERFLOW_SCROLL: scroll content
 *
 * Describes how a widget handles content that does not fit.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_OVERFLOW_VISIBLE,
	GTK_OVERFLOW_HIDDEN,
	GTK_OVERFLOW_SCROLL
} GtkOverflow;

/**
 * GtkDirectionType:
 * @GTK_DIR_TAB_FORWARD: forward tab
 * @GTK_DIR_TAB_BACKWARD: backward tab
 * @GTK_DIR_UP: up
 * @GTK_DIR_DOWN: down
 * @GTK_DIR_LEFT: left
 * @GTK_DIR_RIGHT: right
 *
 * Focus movement direction for focus traversal.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_DIR_TAB_FORWARD,
	GTK_DIR_TAB_BACKWARD,
	GTK_DIR_UP,
	GTK_DIR_DOWN,
	GTK_DIR_LEFT,
	GTK_DIR_RIGHT
} GtkDirectionType;

/**
 * GtkPickFlags:
 * @GTK_PICK_DEFAULT: pick widgets that receive events
 * @GTK_PICK_INSENSITIVE: also pick insensitive widgets
 * @GTK_PICK_NON_TARGETABLE: also pick widgets with can-target unset
 *
 * Flags influencing widget picking.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_PICK_DEFAULT = 0,
	GTK_PICK_INSENSITIVE = 1 << 0,
	GTK_PICK_NON_TARGETABLE = 1 << 1
} GtkPickFlags;

/**
 * GtkTextDirection:
 * @GTK_TEXT_DIR_NONE: none
 * @GTK_TEXT_DIR_LTR: left-to-right
 * @GTK_TEXT_DIR_RTL: right-to-left
 *
 * Text and layout direction.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_TEXT_DIR_NONE,
	GTK_TEXT_DIR_LTR,
	GTK_TEXT_DIR_RTL
} GtkTextDirection;

/**
 * GtkSystemSetting:
 * @GTK_SYSTEM_SETTING_DPI: display DPI changed
 * @GTK_SYSTEM_SETTING_FONT_NAME: default font name changed
 * @GTK_SYSTEM_SETTING_FONT_CONFIG: font configuration changed
 * @GTK_SYSTEM_SETTING_DISPLAY: display changed
 * @GTK_SYSTEM_SETTING_CURSOR_THEME: cursor theme changed
 * @GTK_SYSTEM_SETTING_CURSOR_SIZE: cursor size changed
 * @GTK_SYSTEM_SETTING_ANIMATION: animation setting changed
 * @GTK_SYSTEM_SETTING_XFT_ANTIALIAS: Xft antialiasing changed
 * @GTK_SYSTEM_SETTING_XFT_HINTING: Xft hinting changed
 * @GTK_SYSTEM_SETTING_XFT_HINTSTYLE: Xft hint style changed
 * @GTK_SYSTEM_SETTING_XFT_RGBA: Xft subpixel order changed
 * @GTK_SYSTEM_SETTING_XFT_DPI: Xft DPI changed
 * @GTK_SYSTEM_SETTING_FONT_SCALE: font scale changed
 *
 * Identifies a system setting that may change at runtime.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_SYSTEM_SETTING_DPI,
	GTK_SYSTEM_SETTING_FONT_NAME,
	GTK_SYSTEM_SETTING_FONT_CONFIG,
	GTK_SYSTEM_SETTING_DISPLAY,
	GTK_SYSTEM_SETTING_CURSOR_THEME,
	GTK_SYSTEM_SETTING_CURSOR_SIZE,
	GTK_SYSTEM_SETTING_ANIMATION,
	GTK_SYSTEM_SETTING_XFT_ANTIALIAS,
	GTK_SYSTEM_SETTING_XFT_HINTING,
	GTK_SYSTEM_SETTING_XFT_HINTSTYLE,
	GTK_SYSTEM_SETTING_XFT_RGBA,
	GTK_SYSTEM_SETTING_XFT_DPI,
	GTK_SYSTEM_SETTING_FONT_SCALE
} GtkSystemSetting;

/**
 * GtkBaselinePosition:
 * @GTK_BASELINE_POSITION_TOP: top
 * @GTK_BASELINE_POSITION_CENTER: center
 * @GTK_BASELINE_POSITION_BOTTOM: bottom
 *
 * Reference point for baseline alignment.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_BASELINE_POSITION_TOP,
	GTK_BASELINE_POSITION_CENTER,
	GTK_BASELINE_POSITION_BOTTOM
} GtkBaselinePosition;

/**
 * GtkPolicyType:
 * @GTK_POLICY_ALWAYS: the scrollbar is always visible
 * @GTK_POLICY_AUTOMATIC: the scrollbar appears when needed
 * @GTK_POLICY_NEVER: the scrollbar is never shown
 * @GTK_POLICY_EXTERNAL: no scrollbar is shown and content size is not propagated
 *
 * Scrollbar visibility policy.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_POLICY_ALWAYS,
	GTK_POLICY_AUTOMATIC,
	GTK_POLICY_NEVER,
	GTK_POLICY_EXTERNAL
} GtkPolicyType;

/**
 * GtkSelectionMode:
 * @GTK_SELECTION_NONE: no selection is possible
 * @GTK_SELECTION_SINGLE: at most one row may be selected
 * @GTK_SELECTION_BROWSE: exactly one row is selected when possible
 * @GTK_SELECTION_MULTIPLE: any number of rows may be selected
 *
 * Selection mode for list-like widgets.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_SELECTION_NONE,
	GTK_SELECTION_SINGLE,
	GTK_SELECTION_BROWSE,
	GTK_SELECTION_MULTIPLE
} GtkSelectionMode;

/**
 * GtkPositionType:
 * @GTK_POS_LEFT: the feature is at the left edge
 * @GTK_POS_RIGHT: the feature is at the right edge
 * @GTK_POS_TOP: the feature is at the top edge
 * @GTK_POS_BOTTOM: the feature is at the bottom edge
 *
 * Describes which edge of a widget a certain feature is positioned at.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_POS_LEFT,
	GTK_POS_RIGHT,
	GTK_POS_TOP,
	GTK_POS_BOTTOM
} GtkPositionType;

/**
 * GtkIconSize:
 * @GTK_ICON_SIZE_INHERIT: keep the size of the parent element
 * @GTK_ICON_SIZE_NORMAL: size similar to text size
 * @GTK_ICON_SIZE_LARGE: large size
 *
 * Built-in icon sizes.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_ICON_SIZE_INHERIT,
	GTK_ICON_SIZE_NORMAL,
	GTK_ICON_SIZE_LARGE
} GtkIconSize;

/**
 * GtkSizeGroupMode:
 * @GTK_SIZE_GROUP_NONE: group has no effect
 * @GTK_SIZE_GROUP_HORIZONTAL: group affects horizontal requisition
 * @GTK_SIZE_GROUP_VERTICAL: group affects vertical requisition
 * @GTK_SIZE_GROUP_BOTH: group affects both horizontal and vertical requisition
 *
 * The mode of a size group determines the directions in which the size group
 * affects the requested sizes of its component widgets.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_SIZE_GROUP_NONE,
	GTK_SIZE_GROUP_HORIZONTAL,
	GTK_SIZE_GROUP_VERTICAL,
	GTK_SIZE_GROUP_BOTH
} GtkSizeGroupMode;

/**
 * GtkStackTransitionType:
 * @GTK_STACK_TRANSITION_TYPE_NONE: no transition
 * @GTK_STACK_TRANSITION_TYPE_CROSSFADE: cross-fade
 * @GTK_STACK_TRANSITION_TYPE_SLIDE_RIGHT: slide from the left
 * @GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT: slide from the right
 * @GTK_STACK_TRANSITION_TYPE_SLIDE_UP: slide from the bottom
 * @GTK_STACK_TRANSITION_TYPE_SLIDE_DOWN: slide from the top
 * @GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT: full-width slide left/right
 * @GTK_STACK_TRANSITION_TYPE_SLIDE_UP_DOWN: full-height slide up/down
 * @GTK_STACK_TRANSITION_TYPE_OVER_UP: slide over from bottom
 * @GTK_STACK_TRANSITION_TYPE_OVER_DOWN: slide over from top
 * @GTK_STACK_TRANSITION_TYPE_OVER_LEFT: slide over from right
 * @GTK_STACK_TRANSITION_TYPE_OVER_RIGHT: slide over from left
 * @GTK_STACK_TRANSITION_TYPE_UNDER_UP: slide under from bottom
 * @GTK_STACK_TRANSITION_TYPE_UNDER_DOWN: slide under from top
 * @GTK_STACK_TRANSITION_TYPE_UNDER_LEFT: slide under from right
 * @GTK_STACK_TRANSITION_TYPE_UNDER_RIGHT: slide under from left
 * @GTK_STACK_TRANSITION_TYPE_OVER_UP_DOWN: slide over up/down
 * @GTK_STACK_TRANSITION_TYPE_OVER_DOWN_UP: slide over down/up
 * @GTK_STACK_TRANSITION_TYPE_OVER_LEFT_RIGHT: slide over left/right
 * @GTK_STACK_TRANSITION_TYPE_OVER_RIGHT_LEFT: slide over right/left
 * @GTK_STACK_TRANSITION_TYPE_ROTATE_LEFT: rotate left
 * @GTK_STACK_TRANSITION_TYPE_ROTATE_RIGHT: rotate right
 * @GTK_STACK_TRANSITION_TYPE_ROTATE_LEFT_RIGHT: rotate left/right
 *
 * Possible transitions between pages in a #GtkStack.
 *
 * DTK stores the transition type and duration; page transitions currently
 * switch immediately (no animation frames are generated).
 *
 * Since: 4.0
 */
typedef enum {
	GTK_STACK_TRANSITION_TYPE_NONE,
	GTK_STACK_TRANSITION_TYPE_CROSSFADE,
	GTK_STACK_TRANSITION_TYPE_SLIDE_RIGHT,
	GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT,
	GTK_STACK_TRANSITION_TYPE_SLIDE_UP,
	GTK_STACK_TRANSITION_TYPE_SLIDE_DOWN,
	GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT,
	GTK_STACK_TRANSITION_TYPE_SLIDE_UP_DOWN,
	GTK_STACK_TRANSITION_TYPE_OVER_UP,
	GTK_STACK_TRANSITION_TYPE_OVER_DOWN,
	GTK_STACK_TRANSITION_TYPE_OVER_LEFT,
	GTK_STACK_TRANSITION_TYPE_OVER_RIGHT,
	GTK_STACK_TRANSITION_TYPE_UNDER_UP,
	GTK_STACK_TRANSITION_TYPE_UNDER_DOWN,
	GTK_STACK_TRANSITION_TYPE_UNDER_LEFT,
	GTK_STACK_TRANSITION_TYPE_UNDER_RIGHT,
	GTK_STACK_TRANSITION_TYPE_OVER_UP_DOWN,
	GTK_STACK_TRANSITION_TYPE_OVER_DOWN_UP,
	GTK_STACK_TRANSITION_TYPE_OVER_LEFT_RIGHT,
	GTK_STACK_TRANSITION_TYPE_OVER_RIGHT_LEFT,
	GTK_STACK_TRANSITION_TYPE_ROTATE_LEFT,
	GTK_STACK_TRANSITION_TYPE_ROTATE_RIGHT,
	GTK_STACK_TRANSITION_TYPE_ROTATE_LEFT_RIGHT
} GtkStackTransitionType;

/**
 * GtkRevealerTransitionType:
 * @GTK_REVEALER_TRANSITION_TYPE_NONE: no transition
 * @GTK_REVEALER_TRANSITION_TYPE_CROSSFADE: fade in
 * @GTK_REVEALER_TRANSITION_TYPE_SLIDE_RIGHT: slide in from the left
 * @GTK_REVEALER_TRANSITION_TYPE_SLIDE_LEFT: slide in from the right
 * @GTK_REVEALER_TRANSITION_TYPE_SLIDE_UP: slide in from the bottom
 * @GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN: slide in from the top
 * @GTK_REVEALER_TRANSITION_TYPE_SWING_RIGHT: swing in from the left
 * @GTK_REVEALER_TRANSITION_TYPE_SWING_LEFT: swing in from the right
 * @GTK_REVEALER_TRANSITION_TYPE_SWING_UP: swing in from the bottom
 * @GTK_REVEALER_TRANSITION_TYPE_SWING_DOWN: swing in from the top
 * @GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_RIGHT: fade and slide from the left
 * @GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_LEFT: fade and slide from the right
 * @GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_UP: fade and slide from the bottom
 * @GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_DOWN: fade and slide from the top
 *
 * Transition types for #GtkRevealer.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_REVEALER_TRANSITION_TYPE_NONE,
	GTK_REVEALER_TRANSITION_TYPE_CROSSFADE,
	GTK_REVEALER_TRANSITION_TYPE_SLIDE_RIGHT,
	GTK_REVEALER_TRANSITION_TYPE_SLIDE_LEFT,
	GTK_REVEALER_TRANSITION_TYPE_SLIDE_UP,
	GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN,
	GTK_REVEALER_TRANSITION_TYPE_SWING_RIGHT,
	GTK_REVEALER_TRANSITION_TYPE_SWING_LEFT,
	GTK_REVEALER_TRANSITION_TYPE_SWING_UP,
	GTK_REVEALER_TRANSITION_TYPE_SWING_DOWN,
	GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_RIGHT,
	GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_LEFT,
	GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_UP,
	GTK_REVEALER_TRANSITION_TYPE_FADE_SLIDE_DOWN
} GtkRevealerTransitionType;

/**
 * GtkImageType:
 * @GTK_IMAGE_EMPTY: there is no image displayed by the widget
 * @GTK_IMAGE_ICON_NAME: the widget contains a named icon
 * @GTK_IMAGE_GICON: the widget contains a #GIcon
 * @GTK_IMAGE_PAINTABLE: the widget contains a #GdkPaintable
 *
 * Describes the image data representation used by a #GtkImage.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_IMAGE_EMPTY,
	GTK_IMAGE_ICON_NAME,
	GTK_IMAGE_GICON,
	GTK_IMAGE_PAINTABLE
} GtkImageType;

/**
 * GtkArrowType:
 * @GTK_ARROW_UP: an upward-pointing arrow
 * @GTK_ARROW_DOWN: a downward-pointing arrow
 * @GTK_ARROW_LEFT: a left-pointing arrow
 * @GTK_ARROW_RIGHT: a right-pointing arrow
 * @GTK_ARROW_NONE: no arrow
 *
 * Indicates the direction in which an arrow should point.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_ARROW_UP,
	GTK_ARROW_DOWN,
	GTK_ARROW_LEFT,
	GTK_ARROW_RIGHT,
	GTK_ARROW_NONE
} GtkArrowType;

/**
 * GtkPopoverMenuFlags:
 * @GTK_POPOVER_MENU_SLIDING: submenus are shown by sliding
 * @GTK_POPOVER_MENU_NESTED: submenus are shown as nested popovers
 *
 * Flags that affect how a #GtkPopoverMenu is displayed.
 *
 * Since: 4.14
 */
typedef enum {
	GTK_POPOVER_MENU_SLIDING = 0,
	GTK_POPOVER_MENU_NESTED = 1 << 0
} GtkPopoverMenuFlags;

/**
 * GtkSpinButtonUpdatePolicy:
 * @GTK_UPDATE_ALWAYS: the value is always displayed
 * @GTK_UPDATE_IF_VALID: the value is only displayed when valid
 *
 * Determines whether a #GtkSpinButton displays values outside its adjustment
 * bounds.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_UPDATE_ALWAYS,
	GTK_UPDATE_IF_VALID
} GtkSpinButtonUpdatePolicy;

/**
 * GtkSpinType:
 * @GTK_SPIN_STEP_FORWARD: increment by the step increment
 * @GTK_SPIN_STEP_BACKWARD: decrement by the step increment
 * @GTK_SPIN_PAGE_FORWARD: increment by the page increment
 * @GTK_SPIN_PAGE_BACKWARD: decrement by the page increment
 * @GTK_SPIN_HOME: go to the lower bound
 * @GTK_SPIN_END: go to the upper bound
 * @GTK_SPIN_USER_DEFINED: change by a specified amount
 *
 * Specifies the change made by gtk_spin_button_spin().
 *
 * Since: 4.0
 */
typedef enum {
	GTK_SPIN_STEP_FORWARD,
	GTK_SPIN_STEP_BACKWARD,
	GTK_SPIN_PAGE_FORWARD,
	GTK_SPIN_PAGE_BACKWARD,
	GTK_SPIN_HOME,
	GTK_SPIN_END,
	GTK_SPIN_USER_DEFINED
} GtkSpinType;

/**
 * GtkWrapMode:
 * @GTK_WRAP_NONE: do not wrap lines
 * @GTK_WRAP_CHAR: wrap at character boundaries
 * @GTK_WRAP_WORD: wrap at word boundaries
 * @GTK_WRAP_WORD_CHAR: wrap at word boundaries, or character boundaries if
 *   a word is too long
 *
 * Controls line wrapping in text widgets.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_WRAP_NONE,
	GTK_WRAP_CHAR,
	GTK_WRAP_WORD,
	GTK_WRAP_WORD_CHAR
} GtkWrapMode;

/**
 * GtkLevelBarMode:
 * @GTK_LEVEL_BAR_MODE_CONTINUOUS: the bar is continuous
 * @GTK_LEVEL_BAR_MODE_DISCRETE: the bar is split into blocks
 *
 * Describes how a #GtkLevelBar is rendered.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_LEVEL_BAR_MODE_CONTINUOUS,
	GTK_LEVEL_BAR_MODE_DISCRETE
} GtkLevelBarMode;

/**
 * GtkPackType:
 * @GTK_PACK_START: the child is packed at the start
 * @GTK_PACK_END: the child is packed at the end
 *
 * Represents the packing location of a child in its parent.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_PACK_START,
	GTK_PACK_END
} GtkPackType;

#define GTK_TYPE_PACK_TYPE (gtk_pack_type_get_type())
/**
 * gtk_pack_type_get_type:
 *
 * Returns the #GType identifier for #GtkPackType.
 *
 * Returns: the #GType of #GtkPackType
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_pack_type_get_type(void);

/**
 * GtkContentFit:
 * @GTK_CONTENT_FIT_FILL: fill the allocation
 * @GTK_CONTENT_FIT_CONTAIN: scale to fit inside the allocation
 * @GTK_CONTENT_FIT_COVER: cover the allocation while preserving aspect
 * @GTK_CONTENT_FIT_SCALE_DOWN: like contain, but never scale up
 *
 * Controls how content is scaled inside a #GtkPicture.
 *
 * Since: 4.8
 */
typedef enum {
	GTK_CONTENT_FIT_FILL,
	GTK_CONTENT_FIT_CONTAIN,
	GTK_CONTENT_FIT_COVER,
	GTK_CONTENT_FIT_SCALE_DOWN
} GtkContentFit;

/**
 * GtkInputPurpose:
 * @GTK_INPUT_PURPOSE_FREE_FORM: allow any character
 * @GTK_INPUT_PURPOSE_ALPHA: allow only alphabetic characters
 * @GTK_INPUT_PURPOSE_DIGITS: allow only digits
 * @GTK_INPUT_PURPOSE_NUMBER: expect a number
 * @GTK_INPUT_PURPOSE_PHONE: expect a phone number
 * @GTK_INPUT_PURPOSE_URL: expect a URL
 * @GTK_INPUT_PURPOSE_EMAIL: expect an email address
 * @GTK_INPUT_PURPOSE_NAME: expect a person's name
 * @GTK_INPUT_PURPOSE_PASSWORD: like free form, but hidden
 * @GTK_INPUT_PURPOSE_PIN: like digits, but hidden
 * @GTK_INPUT_PURPOSE_TERMINAL: free form including control codes
 *
 * Describes the purpose of an input field.
 *
 * Since: 4.14
 */
typedef enum {
	GTK_INPUT_PURPOSE_FREE_FORM,
	GTK_INPUT_PURPOSE_ALPHA,
	GTK_INPUT_PURPOSE_DIGITS,
	GTK_INPUT_PURPOSE_NUMBER,
	GTK_INPUT_PURPOSE_PHONE,
	GTK_INPUT_PURPOSE_URL,
	GTK_INPUT_PURPOSE_EMAIL,
	GTK_INPUT_PURPOSE_NAME,
	GTK_INPUT_PURPOSE_PASSWORD,
	GTK_INPUT_PURPOSE_PIN,
	GTK_INPUT_PURPOSE_TERMINAL
} GtkInputPurpose;

/**
 * GtkInputHints:
 * @GTK_INPUT_HINT_NONE: no special behaviour
 * @GTK_INPUT_HINT_SPELLCHECK: suggest spell checking
 * @GTK_INPUT_HINT_NO_SPELLCHECK: do not suggest spell checking
 * @GTK_INPUT_HINT_WORD_COMPLETION: suggest word completion
 * @GTK_INPUT_HINT_LOWERCASE: suggest lowercase text
 * @GTK_INPUT_HINT_UPPERCASE_CHARS: suggest uppercase characters
 * @GTK_INPUT_HINT_UPPERCASE_WORDS: suggest uppercase words
 * @GTK_INPUT_HINT_UPPERCASE_SENTENCES: suggest uppercase sentences
 * @GTK_INPUT_HINT_INHIBIT_OSK: do not show an onscreen keyboard
 * @GTK_INPUT_HINT_VERTICAL_WRITING: vertical writing
 * @GTK_INPUT_HINT_EMOJI: offer emoji
 * @GTK_INPUT_HINT_NO_EMOJI: do not offer emoji
 * @GTK_INPUT_HINT_PRIVATE: keep the input private
 *
 * Hints about how an input field should be presented.
 *
 * Since: 4.14
 */
typedef enum {
	GTK_INPUT_HINT_NONE = 0,
	GTK_INPUT_HINT_SPELLCHECK = 1 << 0,
	GTK_INPUT_HINT_NO_SPELLCHECK = 1 << 1,
	GTK_INPUT_HINT_WORD_COMPLETION = 1 << 2,
	GTK_INPUT_HINT_LOWERCASE = 1 << 3,
	GTK_INPUT_HINT_UPPERCASE_CHARS = 1 << 4,
	GTK_INPUT_HINT_UPPERCASE_WORDS = 1 << 5,
	GTK_INPUT_HINT_UPPERCASE_SENTENCES = 1 << 6,
	GTK_INPUT_HINT_INHIBIT_OSK = 1 << 7,
	GTK_INPUT_HINT_VERTICAL_WRITING = 1 << 8,
	GTK_INPUT_HINT_EMOJI = 1 << 9,
	GTK_INPUT_HINT_NO_EMOJI = 1 << 10,
	GTK_INPUT_HINT_PRIVATE = 1 << 11
} GtkInputHints;


/**
 * GtkLicense:
 * @GTK_LICENSE_UNKNOWN: no license specified
 * @GTK_LICENSE_CUSTOM: a custom license
 * @GTK_LICENSE_GPL_2_0: GNU General Public License, version 2.0 or later
 * @GTK_LICENSE_GPL_3_0: GNU General Public License, version 3.0 or later
 * @GTK_LICENSE_LGPL_2_1: GNU Lesser General Public License, version 2.1 or later
 * @GTK_LICENSE_LGPL_3_0: GNU Lesser General Public License, version 3.0 or later
 * @GTK_LICENSE_BSD: BSD standard license
 * @GTK_LICENSE_MIT_X11: MIT/X11 license
 * @GTK_LICENSE_ARTISTIC: Artistic license 2.0
 * @GTK_LICENSE_GPL_2_0_ONLY: GNU General Public License, version 2.0 only
 * @GTK_LICENSE_GPL_3_0_ONLY: GNU General Public License, version 3.0 only
 * @GTK_LICENSE_LGPL_2_1_ONLY: GNU Lesser General Public License, version 2.1 only
 * @GTK_LICENSE_LGPL_3_0_ONLY: GNU Lesser General Public License, version 3.0 only
 * @GTK_LICENSE_AGPL_3_0: GNU Affero General Public License, version 3.0 or later
 * @GTK_LICENSE_AGPL_3_0_ONLY: GNU Affero General Public License, version 3.0 only
 * @GTK_LICENSE_BSD_3: BSD 3-clause license
 * @GTK_LICENSE_APACHE_2_0: Apache License, version 2.0
 * @GTK_LICENSE_MPL_2_0: Mozilla Public License, version 2.0
 *
 * The license of a program.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_LICENSE_UNKNOWN,
	GTK_LICENSE_CUSTOM,
	GTK_LICENSE_GPL_2_0,
	GTK_LICENSE_GPL_3_0,
	GTK_LICENSE_LGPL_2_1,
	GTK_LICENSE_LGPL_3_0,
	GTK_LICENSE_BSD,
	GTK_LICENSE_MIT_X11,
	GTK_LICENSE_ARTISTIC,
	GTK_LICENSE_GPL_2_0_ONLY,
	GTK_LICENSE_GPL_3_0_ONLY,
	GTK_LICENSE_LGPL_2_1_ONLY,
	GTK_LICENSE_LGPL_3_0_ONLY,
	GTK_LICENSE_AGPL_3_0,
	GTK_LICENSE_AGPL_3_0_ONLY,
	GTK_LICENSE_BSD_3,
	GTK_LICENSE_APACHE_2_0,
	GTK_LICENSE_MPL_2_0,
	GTK_LICENSE_0BSD
} GtkLicense;

/**
 * GtkPropagationPhase:
 * @GTK_PHASE_NONE: Events are not delivered.
 * @GTK_PHASE_CAPTURE: Events are delivered in the capture phase, from the
 *   toplevel down to the event widget.
 * @GTK_PHASE_BUBBLE: Events are delivered in the bubble phase, from the event
 *   widget up to the toplevel.
 * @GTK_PHASE_TARGET: Events are delivered in the default handlers of the
 *   event widget.
 *
 * Describes the stage at which events are fed into a #GtkEventController.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_PHASE_NONE,
	GTK_PHASE_CAPTURE,
	GTK_PHASE_BUBBLE,
	GTK_PHASE_TARGET
} GtkPropagationPhase;

/**
 * GtkPropagationLimit:
 * @GTK_LIMIT_NONE: Events are handled regardless of what their target is.
 * @GTK_LIMIT_SAME_NATIVE: Events are only handled if their target is in the
 *   same #GtkNative as the event controller's widget.
 *
 * Describes limits of a #GtkEventController for handling events targeting
 * other widgets.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_LIMIT_NONE,
	GTK_LIMIT_SAME_NATIVE
} GtkPropagationLimit;

/**
 * GtkEventSequenceState:
 * @GTK_EVENT_SEQUENCE_NONE: The sequence is handled, but not grabbed.
 * @GTK_EVENT_SEQUENCE_CLAIMED: The sequence is handled and grabbed.
 * @GTK_EVENT_SEQUENCE_DENIED: The sequence is denied.
 *
 * Describes the state of a #GdkEventSequence in a #GtkGesture.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_EVENT_SEQUENCE_NONE,
	GTK_EVENT_SEQUENCE_CLAIMED,
	GTK_EVENT_SEQUENCE_DENIED
} GtkEventSequenceState;

/**
 * GTK_TYPE_PROPAGATION_PHASE:
 *
 * Gets the #GType of #GtkPropagationPhase.
 *
 * Since: 4.24
 */
#define GTK_TYPE_PROPAGATION_PHASE (gtk_propagation_phase_get_type())
/**
 * gtk_propagation_phase_get_type:
 *
 * Returns the #GType identifier for #GtkPropagationPhase.
 *
 * Returns: the #GType of #GtkPropagationPhase
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gtk_propagation_phase_get_type(void);
/**
 * GTK_TYPE_PROPAGATION_LIMIT:
 *
 * Gets the #GType of #GtkPropagationLimit.
 *
 * Since: 4.24
 */
#define GTK_TYPE_PROPAGATION_LIMIT (gtk_propagation_limit_get_type())
/**
 * gtk_propagation_limit_get_type:
 *
 * Returns the #GType identifier for #GtkPropagationLimit.
 *
 * Returns: the #GType of #GtkPropagationLimit
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gtk_propagation_limit_get_type(void);
/**
 * GTK_TYPE_EVENT_SEQUENCE_STATE:
 *
 * Gets the #GType of #GtkEventSequenceState.
 *
 * Since: 4.24
 */
#define GTK_TYPE_EVENT_SEQUENCE_STATE (gtk_event_sequence_state_get_type())
/**
 * gtk_event_sequence_state_get_type:
 *
 * Returns the #GType identifier for #GtkEventSequenceState.
 *
 * Returns: the #GType of #GtkEventSequenceState
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gtk_event_sequence_state_get_type(void);

/**
 * GtkListTabBehavior:
 * @GTK_LIST_TAB_ALL: Cycle through all focusable items of the list
 * @GTK_LIST_TAB_ITEM: Cycle through a single list element, then move focus
 *   out of the list
 * @GTK_LIST_TAB_CELL: Cycle only through a single cell, then move focus out
 *   of the list
 *
 * Used to configure the focus behavior in the
 * %GTK_DIR_TAB_FORWARD and %GTK_DIR_TAB_BACKWARD directions in list widgets.
 *
 * Since: 4.12
 */
typedef enum {
	GTK_LIST_TAB_ALL,
	GTK_LIST_TAB_ITEM,
	GTK_LIST_TAB_CELL
} GtkListTabBehavior;

/**
 * GtkListScrollFlags:
 * @GTK_LIST_SCROLL_NONE: Don't do anything extra
 * @GTK_LIST_SCROLL_FOCUS: Focus the target item
 * @GTK_LIST_SCROLL_SELECT: Select the target item and unselect all others
 *
 * List of actions to perform when scrolling to items in a list widget.
 *
 * Since: 4.12
 */
typedef enum {
	GTK_LIST_SCROLL_NONE = 0,
	GTK_LIST_SCROLL_FOCUS = 1 << 0,
	GTK_LIST_SCROLL_SELECT = 1 << 1
} GtkListScrollFlags;

/**
 * GtkSortType:
 * @GTK_SORT_ASCENDING: Sorting is in ascending order
 * @GTK_SORT_DESCENDING: Sorting is in descending order
 *
 * Determines the direction of sorting.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_SORT_ASCENDING,
	GTK_SORT_DESCENDING
} GtkSortType;

/**
 * GtkOrdering:
 * @GTK_ORDERING_SMALLER: the first value is smaller than the second
 * @GTK_ORDERING_EQUAL: the two values are equal
 * @GTK_ORDERING_LARGER: the first value is larger than the second
 *
 * Describes the way two values can be compared.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_ORDERING_SMALLER = -1,
	GTK_ORDERING_EQUAL = 0,
	GTK_ORDERING_LARGER = 1
} GtkOrdering;

/**
 * gtk_ordering_from_cmpfunc:
 * @cmpfunc_result: result of a comparison function
 *
 * Converts the result of a `GCompareFunc` to a #GtkOrdering value.
 *
 * Returns: the corresponding #GtkOrdering
 *
 * Since: 4.0
 */
static inline GtkOrdering gtk_ordering_from_cmpfunc(int cmpfunc_result)
{
	return (GtkOrdering)((cmpfunc_result > 0) - (cmpfunc_result < 0));
}

/**
 * GtkSorterOrder:
 * @GTK_SORTER_ORDER_PARTIAL: A partial order
 * @GTK_SORTER_ORDER_NONE: No order, all elements are considered equal
 * @GTK_SORTER_ORDER_TOTAL: A total order
 *
 * Describes the type of order that a #GtkSorter may produce.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_SORTER_ORDER_PARTIAL,
	GTK_SORTER_ORDER_NONE,
	GTK_SORTER_ORDER_TOTAL
} GtkSorterOrder;

/**
 * GtkSorterChange:
 * @GTK_SORTER_CHANGE_DIFFERENT: the sorter change cannot be described by any
 *   of the other enumeration values
 * @GTK_SORTER_CHANGE_INVERTED: the sort order was inverted
 * @GTK_SORTER_CHANGE_LESS_STRICT: the sorter is less strict
 * @GTK_SORTER_CHANGE_MORE_STRICT: the sorter is more strict
 *
 * Describes changes in a #GtkSorter in more detail.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_SORTER_CHANGE_DIFFERENT,
	GTK_SORTER_CHANGE_INVERTED,
	GTK_SORTER_CHANGE_LESS_STRICT,
	GTK_SORTER_CHANGE_MORE_STRICT
} GtkSorterChange;

/**
 * GtkCollation:
 * @GTK_COLLATION_NONE: Don't do any collation
 * @GTK_COLLATION_UNICODE: Use Unicode collation
 * @GTK_COLLATION_FILENAME: Use filename collation
 *
 * Describes how a #GtkStringSorter compares strings.
 *
 * Since: 4.10
 */
typedef enum {
	GTK_COLLATION_NONE,
	GTK_COLLATION_UNICODE,
	GTK_COLLATION_FILENAME
} GtkCollation;

/**
 * GTK_TYPE_SORT_TYPE:
 *
 * Gets the #GType of #GtkSortType.
 *
 * Since: 4.24
 */
#define GTK_TYPE_SORT_TYPE (gtk_sort_type_get_type())
/**
 * gtk_sort_type_get_type:
 *
 * Returns the #GType identifier for #GtkSortType.
 *
 * Returns: the #GType of #GtkSortType
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gtk_sort_type_get_type(void);
/**
 * GTK_TYPE_ORDERING:
 *
 * Gets the #GType of #GtkOrdering.
 *
 * Since: 4.24
 */
#define GTK_TYPE_ORDERING (gtk_ordering_get_type())
/**
 * gtk_ordering_get_type:
 *
 * Returns the #GType identifier for #GtkOrdering.
 *
 * Returns: the #GType of #GtkOrdering
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gtk_ordering_get_type(void);
/**
 * GTK_TYPE_LIST_TAB_BEHAVIOR:
 *
 * Gets the #GType of #GtkListTabBehavior.
 *
 * Since: 4.24
 */
#define GTK_TYPE_LIST_TAB_BEHAVIOR (gtk_list_tab_behavior_get_type())
/**
 * gtk_list_tab_behavior_get_type:
 *
 * Returns the #GType identifier for #GtkListTabBehavior.
 *
 * Returns: the #GType of #GtkListTabBehavior
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gtk_list_tab_behavior_get_type(void);
/**
 * GTK_TYPE_LIST_SCROLL_FLAGS:
 *
 * Gets the #GType of #GtkListScrollFlags.
 *
 * Since: 4.24
 */
#define GTK_TYPE_LIST_SCROLL_FLAGS (gtk_list_scroll_flags_get_type())
/**
 * gtk_list_scroll_flags_get_type:
 *
 * Returns the #GType identifier for #GtkListScrollFlags.
 *
 * Returns: the #GType of #GtkListScrollFlags
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gtk_list_scroll_flags_get_type(void);
/**
 * GTK_TYPE_SORTER_ORDER:
 *
 * Gets the #GType of #GtkSorterOrder.
 *
 * Since: 4.24
 */
#define GTK_TYPE_SORTER_ORDER (gtk_sorter_order_get_type())
/**
 * gtk_sorter_order_get_type:
 *
 * Returns the #GType identifier for #GtkSorterOrder.
 *
 * Returns: the #GType of #GtkSorterOrder
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gtk_sorter_order_get_type(void);
/**
 * GTK_TYPE_SORTER_CHANGE:
 *
 * Gets the #GType of #GtkSorterChange.
 *
 * Since: 4.24
 */
#define GTK_TYPE_SORTER_CHANGE (gtk_sorter_change_get_type())
/**
 * gtk_sorter_change_get_type:
 *
 * Returns the #GType identifier for #GtkSorterChange.
 *
 * Returns: the #GType of #GtkSorterChange
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gtk_sorter_change_get_type(void);
/**
 * GTK_TYPE_COLLATION:
 *
 * Gets the #GType of #GtkCollation.
 *
 * Since: 4.24
 */
#define GTK_TYPE_COLLATION (gtk_collation_get_type())
/**
 * gtk_collation_get_type:
 *
 * Returns the #GType identifier for #GtkCollation.
 *
 * Returns: the #GType of #GtkCollation
 *
 * Since: 4.24
 */
DTK_PUBLIC GType gtk_collation_get_type(void);


/**
 * GtkMovementStep:
 * @GTK_MOVEMENT_LOGICAL_POSITIONS: logical positions
 * @GTK_MOVEMENT_VISUAL_POSITIONS: visual positions
 * @GTK_MOVEMENT_WORDS: words
 * @GTK_MOVEMENT_DISPLAY_LINES: display lines
 * @GTK_MOVEMENT_DISPLAY_LINE_ENDS: display line ends
 * @GTK_MOVEMENT_PARAGRAPH_ENDS: paragraph ends
 * @GTK_MOVEMENT_PARAGRAPHS: paragraphs
 * @GTK_MOVEMENT_PAGES: pages
 * @GTK_MOVEMENT_BUFFER_ENDS: buffer ends
 * @GTK_MOVEMENT_HORIZONTAL_PAGES: horizontal pages
 *
 * Cursor movement steps for text widgets.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_MOVEMENT_LOGICAL_POSITIONS,
	GTK_MOVEMENT_VISUAL_POSITIONS,
	GTK_MOVEMENT_WORDS,
	GTK_MOVEMENT_DISPLAY_LINES,
	GTK_MOVEMENT_DISPLAY_LINE_ENDS,
	GTK_MOVEMENT_PARAGRAPH_ENDS,
	GTK_MOVEMENT_PARAGRAPHS,
	GTK_MOVEMENT_PAGES,
	GTK_MOVEMENT_BUFFER_ENDS,
	GTK_MOVEMENT_HORIZONTAL_PAGES
} GtkMovementStep;

/**
 * GtkEntryIconPosition:
 * @GTK_ENTRY_ICON_PRIMARY: primary icon
 * @GTK_ENTRY_ICON_SECONDARY: secondary icon
 *
 * Position of an icon in a #GtkEntry.
 *
 * Since: 4.0
 */
typedef enum {
	GTK_ENTRY_ICON_PRIMARY,
	GTK_ENTRY_ICON_SECONDARY
} GtkEntryIconPosition;


/**
 * GtkAccessibleRole:
 *
 * Accessibility role of a widget. The values mirror GTK 4.24's
 * #GtkAccessibleRole enumeration.
 */
typedef enum {
	GTK_ACCESSIBLE_ROLE_ALERT,
	GTK_ACCESSIBLE_ROLE_ALERT_DIALOG,
	GTK_ACCESSIBLE_ROLE_BANNER,
	GTK_ACCESSIBLE_ROLE_BUTTON,
	GTK_ACCESSIBLE_ROLE_CAPTION,
	GTK_ACCESSIBLE_ROLE_CELL,
	GTK_ACCESSIBLE_ROLE_CHECKBOX,
	GTK_ACCESSIBLE_ROLE_COLUMN_HEADER,
	GTK_ACCESSIBLE_ROLE_COMBO_BOX,
	GTK_ACCESSIBLE_ROLE_COMMAND,
	GTK_ACCESSIBLE_ROLE_COMPOSITE,
	GTK_ACCESSIBLE_ROLE_DIALOG,
	GTK_ACCESSIBLE_ROLE_DOCUMENT,
	GTK_ACCESSIBLE_ROLE_FEED,
	GTK_ACCESSIBLE_ROLE_FORM,
	GTK_ACCESSIBLE_ROLE_GENERIC,
	GTK_ACCESSIBLE_ROLE_GRID,
	GTK_ACCESSIBLE_ROLE_GRID_CELL,
	GTK_ACCESSIBLE_ROLE_GROUP,
	GTK_ACCESSIBLE_ROLE_HEADING,
	GTK_ACCESSIBLE_ROLE_IMG,
	GTK_ACCESSIBLE_ROLE_INPUT,
	GTK_ACCESSIBLE_ROLE_LABEL,
	GTK_ACCESSIBLE_ROLE_LANDMARK,
	GTK_ACCESSIBLE_ROLE_LEGEND,
	GTK_ACCESSIBLE_ROLE_LINK,
	GTK_ACCESSIBLE_ROLE_LIST,
	GTK_ACCESSIBLE_ROLE_LIST_BOX,
	GTK_ACCESSIBLE_ROLE_LIST_ITEM,
	GTK_ACCESSIBLE_ROLE_LOG,
	GTK_ACCESSIBLE_ROLE_MAIN,
	GTK_ACCESSIBLE_ROLE_MARQUEE,
	GTK_ACCESSIBLE_ROLE_MATH,
	GTK_ACCESSIBLE_ROLE_METER,
	GTK_ACCESSIBLE_ROLE_MENU,
	GTK_ACCESSIBLE_ROLE_MENU_BAR,
	GTK_ACCESSIBLE_ROLE_MENU_ITEM,
	GTK_ACCESSIBLE_ROLE_MENU_ITEM_CHECKBOX,
	GTK_ACCESSIBLE_ROLE_MENU_ITEM_RADIO,
	GTK_ACCESSIBLE_ROLE_NAVIGATION,
	GTK_ACCESSIBLE_ROLE_NONE,
	GTK_ACCESSIBLE_ROLE_NOTE,
	GTK_ACCESSIBLE_ROLE_OPTION,
	GTK_ACCESSIBLE_ROLE_PRESENTATION,
	GTK_ACCESSIBLE_ROLE_PROGRESS_BAR,
	GTK_ACCESSIBLE_ROLE_RADIO,
	GTK_ACCESSIBLE_ROLE_RADIO_GROUP,
	GTK_ACCESSIBLE_ROLE_RANGE,
	GTK_ACCESSIBLE_ROLE_REGION,
	GTK_ACCESSIBLE_ROLE_ROW,
	GTK_ACCESSIBLE_ROLE_ROW_GROUP,
	GTK_ACCESSIBLE_ROLE_ROW_HEADER,
	GTK_ACCESSIBLE_ROLE_SCROLLBAR,
	GTK_ACCESSIBLE_ROLE_SEARCH,
	GTK_ACCESSIBLE_ROLE_SEARCH_BOX,
	GTK_ACCESSIBLE_ROLE_SECTION,
	GTK_ACCESSIBLE_ROLE_SECTION_HEAD,
	GTK_ACCESSIBLE_ROLE_SELECT,
	GTK_ACCESSIBLE_ROLE_SEPARATOR,
	GTK_ACCESSIBLE_ROLE_SLIDER,
	GTK_ACCESSIBLE_ROLE_SPIN_BUTTON,
	GTK_ACCESSIBLE_ROLE_STATUS,
	GTK_ACCESSIBLE_ROLE_STRUCTURE,
	GTK_ACCESSIBLE_ROLE_SWITCH,
	GTK_ACCESSIBLE_ROLE_TAB,
	GTK_ACCESSIBLE_ROLE_TABLE,
	GTK_ACCESSIBLE_ROLE_TAB_LIST,
	GTK_ACCESSIBLE_ROLE_TAB_PANEL,
	GTK_ACCESSIBLE_ROLE_TEXT_BOX,
	GTK_ACCESSIBLE_ROLE_TIME,
	GTK_ACCESSIBLE_ROLE_TIMER,
	GTK_ACCESSIBLE_ROLE_TOOLBAR,
	GTK_ACCESSIBLE_ROLE_TOOLTIP,
	GTK_ACCESSIBLE_ROLE_TREE,
	GTK_ACCESSIBLE_ROLE_TREE_GRID,
	GTK_ACCESSIBLE_ROLE_TREE_ITEM,
	GTK_ACCESSIBLE_ROLE_WIDGET,
	GTK_ACCESSIBLE_ROLE_WINDOW,
	GTK_ACCESSIBLE_ROLE_TOGGLE_BUTTON,
	GTK_ACCESSIBLE_ROLE_APPLICATION,
	GTK_ACCESSIBLE_ROLE_PARAGRAPH,
	GTK_ACCESSIBLE_ROLE_BLOCK_QUOTE,
	GTK_ACCESSIBLE_ROLE_ARTICLE,
	GTK_ACCESSIBLE_ROLE_COMMENT,
	GTK_ACCESSIBLE_ROLE_TERMINAL,
} GtkAccessibleRole;

#define GTK_TYPE_ORIENTATION (gtk_orientation_get_type())
DTK_PUBLIC GType gtk_orientation_get_type(void);
#define GTK_TYPE_BASELINE_POSITION (gtk_baseline_position_get_type())
DTK_PUBLIC GType gtk_baseline_position_get_type(void);

/* Additional GTK 4.24 enumerations and GTypes. */
typedef enum {
	GTK_PAN_DIRECTION_LEFT,
	GTK_PAN_DIRECTION_RIGHT,
	GTK_PAN_DIRECTION_UP,
	GTK_PAN_DIRECTION_DOWN
} GtkPanDirection;

typedef enum {
	GTK_SCROLL_MINIMUM = 0,
	GTK_SCROLL_NATURAL = 1
} GtkScrollablePolicy;

typedef enum {
	GTK_NATURAL_WRAP_INHERIT,
	GTK_NATURAL_WRAP_NONE,
	GTK_NATURAL_WRAP_WORD
} GtkNaturalWrapMode;

typedef enum {
	GTK_SYMBOLIC_COLOR_FOREGROUND,
	GTK_SYMBOLIC_COLOR_ERROR,
	GTK_SYMBOLIC_COLOR_WARNING,
	GTK_SYMBOLIC_COLOR_SUCCESS,
	GTK_SYMBOLIC_COLOR_ACCENT
} GtkSymbolicColor;

typedef enum {
	GTK_INTERFACE_COLOR_SCHEME_UNSUPPORTED,
	GTK_INTERFACE_COLOR_SCHEME_DEFAULT,
	GTK_INTERFACE_COLOR_SCHEME_DARK,
	GTK_INTERFACE_COLOR_SCHEME_LIGHT
} GtkInterfaceColorScheme;

typedef enum {
	GTK_INTERFACE_CONTRAST_UNSUPPORTED,
	GTK_INTERFACE_CONTRAST_NO_PREFERENCE,
	GTK_INTERFACE_CONTRAST_MORE,
	GTK_INTERFACE_CONTRAST_LESS
} GtkInterfaceContrast;

typedef enum {
	GTK_REDUCED_MOTION_NO_PREFERENCE,
	GTK_REDUCED_MOTION_REDUCE
} GtkReducedMotion;

#define GTK_TYPE_ORIENTATION (gtk_orientation_get_type())
DTK_PUBLIC GType gtk_orientation_get_type(void);
#define GTK_TYPE_BASELINE_POSITION (gtk_baseline_position_get_type())
DTK_PUBLIC GType gtk_baseline_position_get_type(void);
#define GTK_TYPE_TEXT_DIRECTION (gtk_text_direction_get_type())
DTK_PUBLIC GType gtk_text_direction_get_type(void);
#define GTK_TYPE_INPUT_HINTS (gtk_input_hints_get_type())
DTK_PUBLIC GType gtk_input_hints_get_type(void);
#define GTK_TYPE_INPUT_PURPOSE (gtk_input_purpose_get_type())
DTK_PUBLIC GType gtk_input_purpose_get_type(void);
#define GTK_TYPE_STATE_FLAGS (gtk_state_flags_get_type())
DTK_PUBLIC GType gtk_state_flags_get_type(void);
#define GTK_TYPE_LICENSE (gtk_license_get_type())
DTK_PUBLIC GType gtk_license_get_type(void);
#define GTK_TYPE_PAN_DIRECTION (gtk_pan_direction_get_type())
DTK_PUBLIC GType gtk_pan_direction_get_type(void);
#define GTK_TYPE_SCROLLABLE_POLICY (gtk_scrollable_policy_get_type())
DTK_PUBLIC GType gtk_scrollable_policy_get_type(void);
#define GTK_TYPE_NATURAL_WRAP_MODE (gtk_natural_wrap_mode_get_type())
DTK_PUBLIC GType gtk_natural_wrap_mode_get_type(void);
#define GTK_TYPE_SYMBOLIC_COLOR (gtk_symbolic_color_get_type())
DTK_PUBLIC GType gtk_symbolic_color_get_type(void);
#define GTK_TYPE_INTERFACE_COLOR_SCHEME (gtk_interface_color_scheme_get_type())
DTK_PUBLIC GType gtk_interface_color_scheme_get_type(void);
#define GTK_TYPE_INTERFACE_CONTRAST (gtk_interface_contrast_get_type())
DTK_PUBLIC GType gtk_interface_contrast_get_type(void);
#define GTK_TYPE_REDUCED_MOTION (gtk_reduced_motion_get_type())
DTK_PUBLIC GType gtk_reduced_motion_get_type(void);
#define GTK_TYPE_ARROW_TYPE (gtk_arrow_type_get_type())
DTK_PUBLIC GType gtk_arrow_type_get_type(void);
#define GTK_TYPE_SPIN_BUTTON_UPDATE_POLICY (gtk_spin_button_update_policy_get_type())
DTK_PUBLIC GType gtk_spin_button_update_policy_get_type(void);
G_END_DECLS

#endif /* __GTK_ENUMS_H__ */
