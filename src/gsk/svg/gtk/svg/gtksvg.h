/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK native SVG paintable, source-compatible with GTK 4.24 gtk/svg/gtksvg.h.
 *
 * Original upstream API design: Copyright (C) 2025 Red Hat, Inc,
 * Authors: Matthias Clasen; implemented independently for DTK on top of the
 * built-in GSK paint/path pipeline (no librsvg or other SVG library).
 * Reference: https://gitlab.gnome.org/GNOME/gtk/-/blob/main/gtk/svg/gtksvg.h
 */
#ifndef __GTK_SVG_H__
#define __GTK_SVG_H__

#if !defined (__GTK_H_INSIDE__) && !defined (GTK_COMPILATION)
#error "Only <gtk/gtk.h> can be included directly."
#endif

#include <gdk/gdk.h>
#include <gsk/gsk.h>
#include <gtk/gtksnapshot.h>
#include <gtk/gtkenums.h>
#include <gtk/svg/gtksvgenumtypes.h>

G_BEGIN_DECLS

/**
 * SECTION:gtksvg
 * @title: SVG
 * @short_description: A paintable that renders SVG with animations and states
 *
 * #GtkSvg is a native SVG paintable built on DTK's GSK path, fill, stroke and
 * gradient engine. It implements #GdkPaintable and #GtkSymbolicPaintable,
 * supports SVG states (gpa extensions), basic SVG animations driven by a
 * #GdkFrameClock, symbolic recoloring and user stylesheets. SVG is not a
 * separate process or third-party library: parsing, styling and rasterizing
 * are implemented inside DTK.
 *
 * Since: 4.22
 */

/**
 * GTK_TYPE_SVG:
 *
 * Gets the #GType of #GtkSvg.
 *
 * Since: 4.22
 */
#define GTK_TYPE_SVG (gtk_svg_get_type())

DTK_PUBLIC GType gtk_svg_get_type(void);
G_DECLARE_FINAL_TYPE(GtkSvg, gtk_svg, GTK, SVG, GObject)

/**
 * gtk_svg_new:
 *
 * Creates a new empty SVG paintable.
 *
 * Returns: (transfer full): a new #GtkSvg
 *
 * Since: 4.22
 */
DTK_PUBLIC GtkSvg *gtk_svg_new(void);

/**
 * gtk_svg_new_from_bytes:
 * @bytes: the SVG data
 *
 * Parses the SVG data in @bytes and creates a paintable.
 *
 * Returns: (transfer full): the new #GtkSvg
 *
 * Since: 4.22
 */
DTK_PUBLIC GtkSvg *gtk_svg_new_from_bytes(GBytes *bytes);

/**
 * gtk_svg_new_from_resource:
 * @path: the resource path
 *
 * Parses the SVG data in the resource and creates a paintable.
 *
 * Returns: (transfer full): the new #GtkSvg
 *
 * Since: 4.22
 */
DTK_PUBLIC GtkSvg *gtk_svg_new_from_resource(const char *path);

/**
 * gtk_svg_load_from_bytes:
 * @self: an SVG paintable
 * @bytes: the data to load
 *
 * Loads SVG content into an existing SVG paintable.
 *
 * To track errors while loading SVG content, connect to the
 * #GtkSvg::error signal. This clears any previously loaded content.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_svg_load_from_bytes(GtkSvg *self, GBytes *bytes);

/**
 * gtk_svg_load_from_resource:
 * @self: an SVG paintable
 * @path: the resource path
 *
 * Loads SVG content from a resource into an existing SVG paintable.
 *
 * To track errors while loading SVG content, connect to the
 * #GtkSvg::error signal. This clears any previously loaded content.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_svg_load_from_resource(GtkSvg *self, const char *path);

/**
 * gtk_svg_serialize:
 * @self: an SVG paintable
 *
 * Serializes the content of @self to SVG bytes.
 *
 * DTK returns the original loaded SVG bytes (or a minimal empty SVG document
 * when nothing was loaded). The returned data is always a valid SVG document.
 *
 * Returns: (transfer full): the serialized SVG data
 *
 * Since: 4.22
 */
DTK_PUBLIC GBytes *gtk_svg_serialize(GtkSvg *self);

/**
 * gtk_svg_write_to_file:
 * @self: an SVG paintable
 * @filename: the file to write
 * @error: (out) (nullable): return location for an error
 *
 * Writes the serialized SVG content to @filename.
 *
 * Returns: %TRUE on success
 *
 * Since: 4.22
 */
DTK_PUBLIC gboolean gtk_svg_write_to_file(GtkSvg *self,
							       const char *filename,
							       GError **error);

/**
 * gtk_svg_set_weight:
 * @self: an SVG paintable
 * @weight: the font weight, as a value between -1 and 1000
 *
 * Sets the weight that is used when rendering.
 *
 * The weight affects the effective linewidth when stroking paths that carry
 * a `gpa:stroke-width` minimum/nominal/maximum triple. The default value of
 * -1 means to use the weight supplied by the caller (normally 400).
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_svg_set_weight(GtkSvg *self, double weight);

/**
 * gtk_svg_get_weight:
 * @self: an SVG paintable
 *
 * Gets the value of the weight property.
 *
 * Returns: the weight
 *
 * Since: 4.22
 */
DTK_PUBLIC double gtk_svg_get_weight(GtkSvg *self);

/**
 * gtk_svg_set_state:
 * @self: an SVG paintable
 * @state: the state to set, as a value between 0 and 63
 *
 * Sets the state of the paintable.
 *
 * If the paintable is currently playing, the state change will apply
 * transitions that are defined in the SVG. If the paintable is not playing,
 * the state change takes effect instantaneously.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_svg_set_state(GtkSvg *self, unsigned int state);

/**
 * gtk_svg_get_state:
 * @self: an SVG paintable
 *
 * Gets the current state of the paintable.
 *
 * Returns: the state
 *
 * Since: 4.22
 */
DTK_PUBLIC unsigned int gtk_svg_get_state(GtkSvg *self);

/**
 * gtk_svg_get_state_names:
 * @self: an SVG paintable
 * @length: (out) (nullable): return location for the number of strings
 *
 * Returns a %NULL-terminated array of state names, if available.
 *
 * The returned array and its strings are owned by @self and only valid until
 * the SVG is cleared or reloaded.
 *
 * Returns: (nullable) (transfer none): the state names
 *
 * Since: 4.22
 */
DTK_PUBLIC const char **gtk_svg_get_state_names(GtkSvg *self,
								     unsigned int *length);

/**
 * gtk_svg_set_frame_clock:
 * @self: an SVG paintable
 * @clock: (nullable): the frame clock
 *
 * Sets a frame clock. Without a frame clock, GtkSvg will not advance
 * animations.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_svg_set_frame_clock(GtkSvg *self,
							      GdkFrameClock *clock);

/**
 * gtk_svg_play:
 * @self: an SVG paintable
 *
 * Starts playing animations and state transitions.
 *
 * Animations can be paused and started repeatedly.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_svg_play(GtkSvg *self);

/**
 * gtk_svg_pause:
 * @self: an SVG paintable
 *
 * Stops any playing animations and state transitions.
 *
 * Animations can be paused and started repeatedly.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_svg_pause(GtkSvg *self);

/**
 * gtk_svg_set_overflow:
 * @self: an SVG paintable
 * @overflow: the new overflow value
 *
 * Sets whether rendering is clipped to the bounds.
 *
 * Clipping is expected for #GdkPaintable semantics, so this property should
 * not be changed when using a #GtkSvg as a paintable.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_svg_set_overflow(GtkSvg *self,
							   GtkOverflow overflow);

/**
 * gtk_svg_get_overflow:
 * @self: an SVG paintable
 *
 * Gets the current overflow value.
 *
 * Returns: the current overflow value
 *
 * Since: 4.24
 */
DTK_PUBLIC GtkOverflow gtk_svg_get_overflow(GtkSvg *self);

/**
 * gtk_svg_set_stylesheet:
 * @self: an SVG paintable
 * @bytes: (nullable): CSS data
 *
 * Sets a CSS user stylesheet to use.
 *
 * Note that styles are applied at load time, so this function must be called
 * before loading SVG.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_svg_set_stylesheet(GtkSvg *self, GBytes *bytes);

/**
 * gtk_svg_get_stylesheet:
 * @self: an SVG paintable
 *
 * Gets the CSS user stylesheet.
 *
 * Returns: (nullable) (transfer none): a #GBytes with the CSS data
 *
 * Since: 4.24
 */
DTK_PUBLIC GBytes *gtk_svg_get_stylesheet(GtkSvg *self);

/**
 * gtk_svg_set_settings:
 * @self: an SVG paintable
 * @settings: (nullable): the settings object
 *
 * Sets a settings object holding settings used when rendering the SVG.
 *
 * Since: 4.24
 */
DTK_PUBLIC void gtk_svg_set_settings(GtkSvg *self,
							   GtkSettings *settings);

/**
 * GtkSvgFeatures:
 * @GTK_SVG_ANIMATIONS: Whether to run animations. If disabled, state changes
 *   are applied without transitions
 * @GTK_SVG_SYSTEM_RESOURCES: Whether to use system resources, such as fonts.
 *   If disabled, only embedded fonts are used (DTK only has its embedded font
 *   atlas, so this flag currently has no additional effect)
 * @GTK_SVG_EXTERNAL_RESOURCES: Whether to load external resources, such as
 *   images. If disabled, only embedded images are loaded
 * @GTK_SVG_EXTENSIONS: Whether to allow gpa extensions, such as states and
 *   transitions
 * @GTK_SVG_TRADITIONAL_SYMBOLIC: Compatibility mode for old symbolic icons.
 *   If enabled, fill and stroke attributes are ignored. Used colors are
 *   derived from symbolic style classes if present, and the default fill
 *   color is the symbolic foreground color.
 *
 * Features of the SVG renderer that can be enabled or disabled.
 *
 * By default, all features except `GTK_SVG_TRADITIONAL_SYMBOLIC` are enabled.
 * New values may be added in the future.
 *
 * Since: 4.22
 */
typedef enum {
	GTK_SVG_ANIMATIONS = 1 << 0,
	GTK_SVG_SYSTEM_RESOURCES = 1 << 1,
	GTK_SVG_EXTERNAL_RESOURCES = 1 << 2,
	GTK_SVG_EXTENSIONS = 1 << 3,
	GTK_SVG_TRADITIONAL_SYMBOLIC = 1 << 4
} GtkSvgFeatures;

/**
 * GTK_SVG_DEFAULT_FEATURES:
 *
 * The #GtkSvgFeatures that are enabled by default.
 *
 * Since: 4.22
 */
#define GTK_SVG_DEFAULT_FEATURES \
	(GTK_SVG_ANIMATIONS | GTK_SVG_SYSTEM_RESOURCES | \
	 GTK_SVG_EXTERNAL_RESOURCES | GTK_SVG_EXTENSIONS)

/**
 * gtk_svg_set_features:
 * @self: an SVG paintable
 * @features: features to enable
 *
 * Enables or disables features of the SVG paintable.
 *
 * Note that this call only has an effect before the SVG is loaded.
 *
 * Since: 4.22
 */
DTK_PUBLIC void gtk_svg_set_features(GtkSvg *self,
							   GtkSvgFeatures features);

/**
 * gtk_svg_get_features:
 * @self: an SVG paintable
 *
 * Returns the currently enabled features.
 *
 * Returns: the enabled features
 *
 * Since: 4.22
 */
DTK_PUBLIC GtkSvgFeatures gtk_svg_get_features(GtkSvg *self);

/**
 * GtkSvgError:
 * @GTK_SVG_ERROR_INVALID_SYNTAX: The XML syntax is broken in some way
 * @GTK_SVG_ERROR_INVALID_ELEMENT: An XML element is invalid
 * @GTK_SVG_ERROR_INVALID_ATTRIBUTE: An attribute is invalid
 * @GTK_SVG_ERROR_MISSING_ATTRIBUTE: A required attribute is missing
 * @GTK_SVG_ERROR_INVALID_REFERENCE: A reference does not point to a suitable element
 * @GTK_SVG_ERROR_FAILED_UPDATE: An animation could not be updated
 * @GTK_SVG_ERROR_FAILED_RENDERING: Rendering is not according to expectations
 * @GTK_SVG_ERROR_IGNORED_ELEMENT: An XML element is ignored but should not affect rendering
 * @GTK_SVG_ERROR_LIMITS_EXCEEDED: An implementation limit has been hit
 * @GTK_SVG_ERROR_NOT_IMPLEMENTED: The SVG uses features that are not supported
 * @GTK_SVG_ERROR_FEATURE_DISABLED: The SVG uses features disabled with gtk_svg_set_features()
 *
 * Error codes in the `GTK_SVG_ERROR` domain for errors that happen during
 * parsing or rendering of SVG.
 *
 * Since: 4.22
 */
typedef enum {
	GTK_SVG_ERROR_INVALID_SYNTAX,
	GTK_SVG_ERROR_INVALID_ELEMENT,
	GTK_SVG_ERROR_INVALID_ATTRIBUTE,
	GTK_SVG_ERROR_MISSING_ATTRIBUTE,
	GTK_SVG_ERROR_INVALID_REFERENCE,
	GTK_SVG_ERROR_FAILED_UPDATE,
	GTK_SVG_ERROR_FAILED_RENDERING,
	GTK_SVG_ERROR_IGNORED_ELEMENT,
	GTK_SVG_ERROR_LIMITS_EXCEEDED,
	GTK_SVG_ERROR_NOT_IMPLEMENTED,
	GTK_SVG_ERROR_FEATURE_DISABLED
} GtkSvgError;

/**
 * GtkSvgLocation:
 * @bytes: byte offset in the input
 * @lines: line number (0-based)
 * @line_chars: character offset within the line (0-based)
 *
 * A location in an SVG input.
 *
 * Since: 4.22
 */
typedef struct {
	size_t bytes;
	size_t lines;
	size_t line_chars;
} GtkSvgLocation;

/**
 * GTK_SVG_ERROR:
 *
 * Error domain for #GtkSvg parsing and rendering errors.
 *
 * Since: 4.22
 */
#define GTK_SVG_ERROR (gtk_svg_error_quark())

/**
 * gtk_svg_error_quark:
 *
 * Returns the #GQuark for the `GTK_SVG_ERROR` error domain.
 *
 * Returns: the error #GQuark
 *
 * Since: 4.22
 */
DTK_PUBLIC GQuark gtk_svg_error_quark(void);

/**
 * gtk_svg_error_get_element:
 * @error: an error in the #GTK_SVG_ERROR domain
 *
 * Returns context information about what XML element the parsing error
 * occurred in.
 *
 * Returns: (nullable): the element name
 *
 * Since: 4.22
 */
DTK_PUBLIC const char *gtk_svg_error_get_element(const GError *error);

/**
 * gtk_svg_error_get_attribute:
 * @error: an error in the #GTK_SVG_ERROR domain
 *
 * Returns context information about what XML attribute the parsing error
 * occurred in.
 *
 * Returns: (nullable): the attribute name
 *
 * Since: 4.22
 */
DTK_PUBLIC const char *gtk_svg_error_get_attribute(const GError *error);

/**
 * gtk_svg_error_get_start:
 * @error: an error in the #GTK_SVG_ERROR domain
 *
 * Returns context information about where the parsing error started.
 *
 * Returns: (nullable): the start location
 *
 * Since: 4.22
 */
DTK_PUBLIC const GtkSvgLocation *gtk_svg_error_get_start(const GError *error);

/**
 * gtk_svg_error_get_end:
 * @error: an error in the #GTK_SVG_ERROR domain
 *
 * Returns context information about where the parsing error ended.
 *
 * Returns: (nullable): the end location
 *
 * Since: 4.22
 */
DTK_PUBLIC const GtkSvgLocation *gtk_svg_error_get_end(const GError *error);

/**
 * gtk_svg_error_get_input:
 * @error: an error in the #GTK_SVG_ERROR domain
 *
 * Returns context information about the input that caused the error.
 *
 * Returns: (nullable): the input identifier (for example `"svg"`)
 *
 * Since: 4.24
 */
DTK_PUBLIC const char *gtk_svg_error_get_input(const GError *error);

G_END_DECLS

#endif /* __GTK_SVG_H__ */
