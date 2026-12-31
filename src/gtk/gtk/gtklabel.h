/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkLabel text widget. */
#ifndef __GTK_LABEL_H__
#define __GTK_LABEL_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtklabel
 * @title: Label
 * @short_description: Text display widget
 *
 * Text display widget
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

/**
 * DTK_PANGO_WRAP_MODE_DEFINED:
 *
 * Internal guard macro marking that the DTK PangoWrapMode subset typedef
 * has been declared (shared between gtklabel.h and gtkinscription.h).
 *
 * Since: 4.0
 */
#ifndef DTK_PANGO_WRAP_MODE_DEFINED
#define DTK_PANGO_WRAP_MODE_DEFINED
#ifndef PANGO_VERSION_MAJOR
/**
 * PangoWrapMode:
 * @PANGO_WRAP_WORD: wrap at word boundaries
 * @PANGO_WRAP_CHAR: wrap at character boundaries
 * @PANGO_WRAP_WORD_CHAR: wrap at word or character boundaries
 *
 * Pango line wrapping mode subset (shared with GtkInscription).
 *
 * Since: 4.0
 */
typedef enum {
	PANGO_WRAP_WORD,
	PANGO_WRAP_CHAR,
	PANGO_WRAP_WORD_CHAR
} PangoWrapMode;
#endif
#endif

/**
 * DTK_PANGO_ELLIPSIZE_MODE_DEFINED:
 *
 * Internal guard macro marking that the DTK PangoEllipsizeMode subset
 * typedef has been declared.
 *
 * Since: 4.0
 */
#ifndef DTK_PANGO_ELLIPSIZE_MODE_DEFINED
#define DTK_PANGO_ELLIPSIZE_MODE_DEFINED
#ifndef PANGO_VERSION_MAJOR
/**
 * PangoEllipsizeMode:
 * @PANGO_ELLIPSIZE_NONE: no ellipsizing
 * @PANGO_ELLIPSIZE_START: ellipsize at the start
 * @PANGO_ELLIPSIZE_MIDDLE: ellipsize in the middle
 * @PANGO_ELLIPSIZE_END: ellipsize at the end
 *
 * Pango text ellipsizing mode subset used by #GtkLabel.
 *
 * Since: 4.0
 */
typedef enum {
	PANGO_ELLIPSIZE_NONE,
	PANGO_ELLIPSIZE_START,
	PANGO_ELLIPSIZE_MIDDLE,
	PANGO_ELLIPSIZE_END
} PangoEllipsizeMode;
#endif
#endif

/**
 * GTK_TYPE_LABEL:
 *
 * Gets the #GType of #GtkLabel.
 *
 * Since: 4.0
 */
#define GTK_TYPE_LABEL (gtk_label_get_type())
/**
 * gtk_label_get_type:
 *
 * Returns the #GType identifier for #GtkLabel.
 *
 * Since: 4.0
 */
DTK_PUBLIC GType gtk_label_get_type(void);
/**
 * GtkLabel:
 *
 * Text display widget.
 *
 * Since: 4.0
 */
G_DECLARE_FINAL_TYPE(GtkLabel, gtk_label, GTK, LABEL, GtkWidget)

/**
 * gtk_label_new:
 * @str: (nullable) the string
 *
 * Creates a new #GtkLabel showing @str.
 *
 * Returns: (transfer none) a new #GtkWidget
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkWidget *gtk_label_new(const char *str);
/**
 * gtk_label_set_text:
 * @self: the instance
 * @str: the string
 *
 * Sets the text of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_label_set_text(GtkLabel *self, const char *str);
DTK_PUBLIC void gtk_label_set_use_markup(GtkLabel *self, gboolean use_markup);
DTK_PUBLIC gboolean gtk_label_get_use_markup(GtkLabel *self);
DTK_PUBLIC void gtk_label_set_use_underline(GtkLabel *self, gboolean use_underline);
DTK_PUBLIC gboolean gtk_label_get_use_underline(GtkLabel *self);
/**
 * gtk_label_set_selectable:
 * @self: a #GtkLabel
 * @selectable: whether the label text can be selected
 *
 * Sets whether the text of @self can be selected.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_label_set_selectable(GtkLabel *self, gboolean selectable);
/**
 * gtk_label_get_selectable:
 * @self: a #GtkLabel
 *
 * Returns whether the text of @self can be selected.
 *
 * Returns: %TRUE if selectable
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_label_get_selectable(GtkLabel *self);

/**
 * gtk_label_set_attributes:
 * @self: a #GtkLabel
 * @attrs: (nullable): a #PangoAttrList, or %NULL
 *
 * Sets Pango attributes for the label text. DTK renders font family, size,
 * weight and style attributes through its font pipeline when available.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_label_set_attributes(GtkLabel *self, PangoAttrList *attrs);

/**
 * gtk_label_get_attributes:
 * @self: a #GtkLabel
 *
 * Gets the Pango attributes set on @self.
 *
 * Returns: (transfer none) (nullable): the attributes
 *
 * Since: 4.0
 */
DTK_PUBLIC PangoAttrList *gtk_label_get_attributes(GtkLabel *self);
/**
 * gtk_label_get_text:
 * @self: the instance
 *
 * Returns the text of @self.
 *
 * Returns: (transfer none) the text
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_label_get_text(GtkLabel *self);
/**
 * gtk_label_set_label:
 * @self: the instance
 * @str: the string
 *
 * Sets the label text of @self without changing @use-markup or
 * @use-underline; the text is interpreted accordingly.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_label_set_label(GtkLabel *self, const char *str);
/**
 * gtk_label_set_markup:
 * @self: a #GtkLabel
 * @str: (nullable): markup string
 *
 * Sets the label text, stripping Pango markup tags. DTK renders plain text
 * only; markup attributes are not interpreted.
 */
DTK_PUBLIC void gtk_label_set_markup(GtkLabel *self, const char *str);

/**
 * gtk_label_get_label:
 * @self: the instance
 *
 * Returns the label text of @self.
 *
 * Returns: (transfer none) the label text
 *
 * Since: 4.0
 */
DTK_PUBLIC const char *gtk_label_get_label(GtkLabel *self);
/**
 * gtk_label_set_xalign:
 * @self: the instance
 * @xalign: the horizontal alignment
 *
 * Sets the horizontal alignment of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_label_set_xalign(GtkLabel *self, float xalign);
/**
 * gtk_label_get_xalign:
 * @self: the instance
 *
 * Returns the horizontal alignment of @self.
 *
 * Returns: the xalign
 *
 * Since: 4.0
 */
DTK_PUBLIC float gtk_label_get_xalign(GtkLabel *self);
/**
 * gtk_label_set_yalign:
 * @self: the instance
 * @yalign: the vertical alignment
 *
 * Sets the vertical alignment of @self.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_label_set_yalign(GtkLabel *self, float yalign);
/**
 * gtk_label_get_yalign:
 * @self: the instance
 *
 * Returns the vertical alignment of @self.
 *
 * Returns: the yalign
 *
 * Since: 4.0
 */
DTK_PUBLIC float gtk_label_get_yalign(GtkLabel *self);
/**
 * gtk_label_set_justify:
 * @self: the instance
 * @jtype: the #GtkJustification
 *
 * Sets the justification mode of @self.
 *
 * The value is stored but currently not applied by the bitmap text renderer.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_label_set_justify(GtkLabel *self, GtkJustification jtype);
/**
 * gtk_label_get_justify:
 * @self: the instance
 *
 * Returns the justification mode of @self.
 *
 * Returns: (transfer none) the justify
 *
 * Since: 4.0
 */
DTK_PUBLIC GtkJustification gtk_label_get_justify(GtkLabel *self);
/**
 * gtk_label_set_wrap:
 * @self: the instance
 * @wrap: whether to wrap the text
 *
 * Sets whether the label text is wrapped to the allocated width. When
 * wrapping is disabled the label keeps its single-line natural size (or
 * ellipsizes if an ellipsize mode is set).
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_label_set_wrap(GtkLabel *self, gboolean wrap);
/**
 * gtk_label_get_wrap:
 * @self: the instance
 *
 * Returns whether wrapping is enabled.
 *
 * Returns: %TRUE if wrapping is enabled
 *
 * Since: 4.0
 */
DTK_PUBLIC gboolean gtk_label_get_wrap(GtkLabel *self);
/**
 * gtk_label_set_wrap_mode:
 * @self: the instance
 * @wrap_mode: the #PangoWrapMode
 *
 * Sets how the text is wrapped when wrapping is enabled.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_label_set_wrap_mode(GtkLabel *self, PangoWrapMode wrap_mode);
/**
 * gtk_label_get_wrap_mode:
 * @self: the instance
 *
 * Returns the wrap mode.
 *
 * Returns: the #PangoWrapMode
 *
 * Since: 4.0
 */
DTK_PUBLIC PangoWrapMode gtk_label_get_wrap_mode(GtkLabel *self);
/**
 * gtk_label_set_ellipsize:
 * @self: the instance
 * @mode: the #PangoEllipsizeMode
 *
 * Sets how overflowing single-line text is ellipsized.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_label_set_ellipsize(GtkLabel *self, PangoEllipsizeMode mode);
/**
 * gtk_label_get_ellipsize:
 * @self: the instance
 *
 * Returns the ellipsize mode.
 *
 * Returns: the #PangoEllipsizeMode
 *
 * Since: 4.0
 */
DTK_PUBLIC PangoEllipsizeMode gtk_label_get_ellipsize(GtkLabel *self);
/**
 * gtk_label_set_max_width_chars:
 * @self: the instance
 * @n_chars: maximum width in characters, or -1 for no limit
 *
 * Sets the maximum natural width of the label in approximate character
 * units. Values below 1 (including -1) disable the limit.
 *
 * Since: 4.0
 */
DTK_PUBLIC void gtk_label_set_max_width_chars(GtkLabel *self, int n_chars);
/**
 * gtk_label_get_max_width_chars:
 * @self: the instance
 *
 * Returns the maximum width in characters.
 *
 * Returns: the maximum width in characters, or -1
 *
 * Since: 4.0
 */
DTK_PUBLIC int gtk_label_get_max_width_chars(GtkLabel *self);
/**
 * gtk_label_set_single_line_mode:
 * @self: a #GtkLabel
 * @single_line_mode: whether to put the label in single-line mode
 *
 * Sets whether @self is in single-line mode. In single-line mode the label
 * ignores line breaks and does not wrap.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_label_set_single_line_mode(GtkLabel *self, gboolean single_line_mode);
/**
 * gtk_label_get_single_line_mode:
 * @self: a #GtkLabel
 *
 * Returns whether @self is in single-line mode.
 *
 * Returns: %TRUE if the label is in single-line mode
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gtk_label_get_single_line_mode(GtkLabel *self);

DTK_PUBLIC void gtk_label_set_width_chars(GtkLabel *self, int n_chars);
DTK_PUBLIC int gtk_label_get_width_chars(GtkLabel *self);
DTK_PUBLIC void gtk_label_set_lines(GtkLabel *self, int lines);
DTK_PUBLIC int gtk_label_get_lines(GtkLabel *self);
DTK_PUBLIC void gtk_label_set_natural_wrap_mode(GtkLabel *self, GtkNaturalWrapMode wrap_mode);
DTK_PUBLIC GtkNaturalWrapMode gtk_label_get_natural_wrap_mode(GtkLabel *self);
DTK_PUBLIC void gtk_label_select_region(GtkLabel *self, int start_offset, int end_offset);
DTK_PUBLIC PangoLayout *gtk_label_get_layout(GtkLabel *self);
DTK_PUBLIC const char *gtk_label_get_current_uri(GtkLabel *self);
DTK_PUBLIC void gtk_label_set_mnemonic_widget(GtkLabel *self, GtkWidget *widget);
DTK_PUBLIC GtkWidget *gtk_label_get_mnemonic_widget(GtkLabel *self);
G_END_DECLS

#endif /* __GTK_LABEL_H__ */
