/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkInscription label-like widget. */
#ifndef __GTK_INSCRIPTION_H__
#define __GTK_INSCRIPTION_H__

#include <gtk/gtkwidget.h>

/**
 * SECTION:gtkinscription
 * @title: Inscription
 * @short_description: Compact label with ellipsizing and sizing hints
 *
 * #GtkInscription displays text with configurable minimum/natural character
 * and line sizes, alignment, wrapping mode and overflow ellipsizing. Markup
 * is stored but rendered as plain text; Pango attribute lists are ignored.
 */

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#ifndef PANGO_VERSION_MAJOR
/**
 * PangoAttrList:
 *
 * Forward declaration of a Pango attribute list (unused in DTK).
 *
 * Since: 4.8
 */
typedef struct _PangoAttrList PangoAttrList;
#endif
#ifndef DTK_PANGO_WRAP_MODE_DEFINED
#define DTK_PANGO_WRAP_MODE_DEFINED
#ifndef PANGO_VERSION_MAJOR
/**
 * PangoWrapMode:
 * @PANGO_WRAP_WORD: wrap at word boundaries
 * @PANGO_WRAP_CHAR: wrap at character boundaries
 * @PANGO_WRAP_WORD_CHAR: wrap at word or character boundaries
 *
 * Pango line wrapping mode subset.
 *
 * Since: 4.8
 */
typedef enum {
	PANGO_WRAP_WORD,
	PANGO_WRAP_CHAR,
	PANGO_WRAP_WORD_CHAR
} PangoWrapMode;
#endif
#endif

/**
 * GtkInscriptionOverflow:
 * @GTK_INSCRIPTION_OVERFLOW_CLIP: clip overflowing text
 * @GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_START: ellipsize at the start
 * @GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_MIDDLE: ellipsize in the middle
 * @GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_END: ellipsize at the end
 *
 * Controls how overflowing text is displayed.
 *
 * Since: 4.8
 */
typedef enum {
	GTK_INSCRIPTION_OVERFLOW_CLIP,
	GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_START,
	GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_MIDDLE,
	GTK_INSCRIPTION_OVERFLOW_ELLIPSIZE_END
} GtkInscriptionOverflow;

/**
 * GTK_TYPE_INSCRIPTION:
 *
 * Gets the #GType of #GtkInscription.
 *
 * Since: 4.8
 */
#define GTK_TYPE_INSCRIPTION (gtk_inscription_get_type())
/**
 * gtk_inscription_get_type:
 *
 * Returns the #GType identifier for #GtkInscription.
 *
 * Returns: the #GType of #GtkInscription
 *
 * Since: 4.8
 */
DTK_PUBLIC GType gtk_inscription_get_type(void);
/**
 * GtkInscription:
 *
 * Label-like widget with sizing hints and ellipsizing.
 *
 * Since: 4.8
 */
G_DECLARE_FINAL_TYPE(GtkInscription, gtk_inscription, GTK, INSCRIPTION, GtkWidget)

/**
 * gtk_inscription_new:
 * @text: (nullable): the text
 *
 * Creates a new #GtkInscription.
 *
 * Returns: (transfer none): a new floating #GtkWidget
 *
 * Since: 4.8
 */
DTK_PUBLIC GtkWidget *gtk_inscription_new(const char *text);
/**
 * gtk_inscription_get_text:
 * @self: a #GtkInscription
 *
 * Returns the plain text of @self.
 *
 * Returns: (transfer none) (nullable): the text
 *
 * Since: 4.8
 */
DTK_PUBLIC const char *gtk_inscription_get_text(GtkInscription *self);
/**
 * gtk_inscription_set_text:
 * @self: a #GtkInscription
 * @text: (nullable): the text
 *
 * Sets the plain text of @self.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_inscription_set_text(GtkInscription *self, const char *text);
/**
 * gtk_inscription_get_attributes:
 * @self: a #GtkInscription
 *
 * Returns the attribute list (always %NULL; Pango attributes are unsupported).
 *
 * Returns: (transfer none) (nullable): %NULL
 *
 * Since: 4.8
 */
DTK_PUBLIC PangoAttrList *gtk_inscription_get_attributes(GtkInscription *self);
/**
 * gtk_inscription_set_attributes:
 * @self: a #GtkInscription
 * @attrs: (nullable): attributes
 *
 * Ignores Pango attributes in DTK.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_inscription_set_attributes(GtkInscription *self, PangoAttrList *attrs);
/**
 * gtk_inscription_set_markup:
 * @self: a #GtkInscription
 * @markup: (nullable): Pango markup text
 *
 * Sets markup, storing it for gtk_inscription_get_markup() while rendering
 * the stripped plain text.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_inscription_set_markup(GtkInscription *self, const char *markup);
/**
 * gtk_inscription_get_markup:
 * @self: a #GtkInscription
 *
 * Returns the markup set with gtk_inscription_set_markup().
 *
 * This is a DTK extension; upstream GTK 4.24 does not expose a getter.
 *
 * Returns: (transfer none) (nullable): the markup
 *
 * Since: 4.24
 */
DTK_PUBLIC const char *gtk_inscription_get_markup(GtkInscription *self);
/**
 * gtk_inscription_get_text_overflow:
 * @self: a #GtkInscription
 *
 * Returns the overflow mode.
 *
 * Returns: the #GtkInscriptionOverflow
 *
 * Since: 4.8
 */
DTK_PUBLIC GtkInscriptionOverflow gtk_inscription_get_text_overflow(GtkInscription *self);
/**
 * gtk_inscription_set_text_overflow:
 * @self: a #GtkInscription
 * @overflow: the #GtkInscriptionOverflow
 *
 * Sets the overflow mode.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_inscription_set_text_overflow(GtkInscription *self,
						  GtkInscriptionOverflow overflow);
/**
 * gtk_inscription_get_wrap_mode:
 * @self: a #GtkInscription
 *
 * Returns the wrap mode.
 *
 * Returns: the PangoWrapMode
 *
 * Since: 4.8
 */
DTK_PUBLIC PangoWrapMode gtk_inscription_get_wrap_mode(GtkInscription *self);
/**
 * gtk_inscription_set_wrap_mode:
 * @self: a #GtkInscription
 * @wrap_mode: the PangoWrapMode
 *
 * Sets the wrap mode.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_inscription_set_wrap_mode(GtkInscription *self, PangoWrapMode wrap_mode);
/**
 * gtk_inscription_get_min_chars:
 * @self: a #GtkInscription
 *
 * Returns the minimum character width request.
 *
 * Returns: the minimum characters
 *
 * Since: 4.8
 */
DTK_PUBLIC guint gtk_inscription_get_min_chars(GtkInscription *self);
/**
 * gtk_inscription_set_min_chars:
 * @self: a #GtkInscription
 * @min_chars: minimum characters
 *
 * Sets the minimum character width request.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_inscription_set_min_chars(GtkInscription *self, guint min_chars);
/**
 * gtk_inscription_get_nat_chars:
 * @self: a #GtkInscription
 *
 * Returns the natural character width request.
 *
 * Returns: the natural characters
 *
 * Since: 4.8
 */
DTK_PUBLIC guint gtk_inscription_get_nat_chars(GtkInscription *self);
/**
 * gtk_inscription_set_nat_chars:
 * @self: a #GtkInscription
 * @nat_chars: natural characters
 *
 * Sets the natural character width request.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_inscription_set_nat_chars(GtkInscription *self, guint nat_chars);
/**
 * gtk_inscription_get_min_lines:
 * @self: a #GtkInscription
 *
 * Returns the minimum line count request.
 *
 * Returns: the minimum lines
 *
 * Since: 4.8
 */
DTK_PUBLIC guint gtk_inscription_get_min_lines(GtkInscription *self);
/**
 * gtk_inscription_set_min_lines:
 * @self: a #GtkInscription
 * @min_lines: minimum lines
 *
 * Sets the minimum line count request.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_inscription_set_min_lines(GtkInscription *self, guint min_lines);
/**
 * gtk_inscription_get_nat_lines:
 * @self: a #GtkInscription
 *
 * Returns the natural line count request.
 *
 * Returns: the natural lines
 *
 * Since: 4.8
 */
DTK_PUBLIC guint gtk_inscription_get_nat_lines(GtkInscription *self);
/**
 * gtk_inscription_set_nat_lines:
 * @self: a #GtkInscription
 * @nat_lines: natural lines
 *
 * Sets the natural line count request.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_inscription_set_nat_lines(GtkInscription *self, guint nat_lines);
/**
 * gtk_inscription_get_xalign:
 * @self: a #GtkInscription
 *
 * Returns the horizontal alignment.
 *
 * Returns: the alignment
 *
 * Since: 4.8
 */
DTK_PUBLIC float gtk_inscription_get_xalign(GtkInscription *self);
/**
 * gtk_inscription_set_xalign:
 * @self: a #GtkInscription
 * @xalign: horizontal alignment
 *
 * Sets the horizontal alignment.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_inscription_set_xalign(GtkInscription *self, float xalign);
/**
 * gtk_inscription_get_yalign:
 * @self: a #GtkInscription
 *
 * Returns the vertical alignment.
 *
 * Returns: the alignment
 *
 * Since: 4.8
 */
DTK_PUBLIC float gtk_inscription_get_yalign(GtkInscription *self);
/**
 * gtk_inscription_set_yalign:
 * @self: a #GtkInscription
 * @yalign: vertical alignment
 *
 * Sets the vertical alignment.
 *
 * Since: 4.8
 */
DTK_PUBLIC void gtk_inscription_set_yalign(GtkInscription *self, float yalign);

/**
 * gtk_inscription_set_use_underline:
 * @self: a #GtkInscription
 * @use_underline: whether underscores mark mnemonics
 *
 * Sets whether underscores in the text are interpreted as mnemonics.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_inscription_set_use_underline(GtkInscription *self,
						  gboolean use_underline);

/**
 * gtk_inscription_get_use_underline:
 * @self: a #GtkInscription
 *
 * Returns: whether underscores are interpreted as mnemonics
 *
 * Since: 4.24
 */
DTK_PUBLIC gboolean gtk_inscription_get_use_underline(GtkInscription *self);

G_END_DECLS

#endif /* __GTK_INSCRIPTION_H__ */
