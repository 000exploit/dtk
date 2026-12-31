/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GtkSourceView 5 compatibility subset built on DTK GtkTextView. */
#ifndef __GTK_SOURCE_H__
#define __GTK_SOURCE_H__

#include <gtk/gtk.h>

G_BEGIN_DECLS

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#define GTK_SOURCE_TYPE_LANGUAGE (gtk_source_language_get_type())
DTK_PUBLIC GType gtk_source_language_get_type(void);
G_DECLARE_FINAL_TYPE(GtkSourceLanguage, gtk_source_language, GTK_SOURCE, LANGUAGE, GObject)

#define GTK_SOURCE_TYPE_LANGUAGE_MANAGER (gtk_source_language_manager_get_type())
DTK_PUBLIC GType gtk_source_language_manager_get_type(void);
G_DECLARE_FINAL_TYPE(GtkSourceLanguageManager, gtk_source_language_manager, GTK_SOURCE, LANGUAGE_MANAGER, GObject)

#define GTK_SOURCE_TYPE_STYLE (gtk_source_style_get_type())
DTK_PUBLIC GType gtk_source_style_get_type(void);
G_DECLARE_FINAL_TYPE(GtkSourceStyle, gtk_source_style, GTK_SOURCE, STYLE, GObject)

#define GTK_SOURCE_TYPE_BUFFER (gtk_source_buffer_get_type())
DTK_PUBLIC GType gtk_source_buffer_get_type(void);
G_DECLARE_DERIVABLE_TYPE(GtkSourceBuffer, gtk_source_buffer, GTK_SOURCE, BUFFER, GtkTextBuffer)
struct _GtkSourceBufferClass {
	GtkTextBufferClass parent_class;
};

#define GTK_SOURCE_TYPE_VIEW (gtk_source_view_get_type())
DTK_PUBLIC GType gtk_source_view_get_type(void);
G_DECLARE_DERIVABLE_TYPE(GtkSourceView, gtk_source_view, GTK_SOURCE, VIEW, GtkTextView)
struct _GtkSourceViewClass {
	GtkTextViewClass parent_class;
};

#define GTK_SOURCE_TYPE_STYLE_SCHEME (gtk_source_style_scheme_get_type())
DTK_PUBLIC GType gtk_source_style_scheme_get_type(void);
G_DECLARE_FINAL_TYPE(GtkSourceStyleScheme, gtk_source_style_scheme, GTK_SOURCE, STYLE_SCHEME, GObject)

#define GTK_SOURCE_TYPE_STYLE_SCHEME_MANAGER (gtk_source_style_scheme_manager_get_type())
DTK_PUBLIC GType gtk_source_style_scheme_manager_get_type(void);
G_DECLARE_FINAL_TYPE(GtkSourceStyleSchemeManager, gtk_source_style_scheme_manager, GTK_SOURCE, STYLE_SCHEME_MANAGER, GObject)

#define GTK_SOURCE_TYPE_COMPLETION (gtk_source_completion_get_type())
DTK_PUBLIC GType gtk_source_completion_get_type(void);
G_DECLARE_FINAL_TYPE(GtkSourceCompletion, gtk_source_completion, GTK_SOURCE, COMPLETION, GObject)

#define GTK_SOURCE_TYPE_COMPLETION_CONTEXT (gtk_source_completion_context_get_type())
DTK_PUBLIC GType gtk_source_completion_context_get_type(void);
G_DECLARE_FINAL_TYPE(GtkSourceCompletionContext, gtk_source_completion_context, GTK_SOURCE, COMPLETION_CONTEXT, GObject)

#define GTK_SOURCE_TYPE_COMPLETION_CELL (gtk_source_completion_cell_get_type())
DTK_PUBLIC GType gtk_source_completion_cell_get_type(void);
G_DECLARE_FINAL_TYPE(GtkSourceCompletionCell, gtk_source_completion_cell, GTK_SOURCE, COMPLETION_CELL, GObject)

typedef enum {
	GTK_SOURCE_COMPLETION_COLUMN_ICON,
	GTK_SOURCE_COMPLETION_COLUMN_BEFORE,
	GTK_SOURCE_COMPLETION_COLUMN_TYPED_TEXT,
	GTK_SOURCE_COMPLETION_COLUMN_AFTER,
	GTK_SOURCE_COMPLETION_COLUMN_COMMENT,
	GTK_SOURCE_COMPLETION_COLUMN_DETAILS
} GtkSourceCompletionColumn;

typedef enum {
	GTK_SOURCE_COMPLETION_ACTIVATION_NONE,
	GTK_SOURCE_COMPLETION_ACTIVATION_INTERACTIVE,
	GTK_SOURCE_COMPLETION_ACTIVATION_USER_REQUESTED
} GtkSourceCompletionActivation;

#define GTK_SOURCE_TYPE_COMPLETION_PROPOSAL (gtk_source_completion_proposal_get_type())
DTK_PUBLIC GType gtk_source_completion_proposal_get_type(void);
G_DECLARE_INTERFACE(GtkSourceCompletionProposal, gtk_source_completion_proposal, GTK_SOURCE, COMPLETION_PROPOSAL, GObject)
struct _GtkSourceCompletionProposalInterface {
	GTypeInterface g_iface;

	char *(*get_typed_text)(GtkSourceCompletionProposal *self);
};

#define GTK_SOURCE_TYPE_COMPLETION_PROVIDER (gtk_source_completion_provider_get_type())
DTK_PUBLIC GType gtk_source_completion_provider_get_type(void);
G_DECLARE_INTERFACE(GtkSourceCompletionProvider, gtk_source_completion_provider, GTK_SOURCE, COMPLETION_PROVIDER, GObject)
struct _GtkSourceCompletionProviderInterface {
	GTypeInterface g_iface;

	char *(*get_title)(GtkSourceCompletionProvider *self);
	void (*populate_async)(GtkSourceCompletionProvider *self, GtkSourceCompletionContext *context,
			       GCancellable *cancellable, GAsyncReadyCallback callback,
			       gpointer user_data);
	GListModel *(*populate_finish)(GtkSourceCompletionProvider *self, GAsyncResult *result,
				       GError **error);
	GPtrArray *(*list_alternates)(GtkSourceCompletionProvider *self,
				      GtkSourceCompletionContext *context,
				      GtkSourceCompletionProposal *proposal);
	int (*get_priority)(GtkSourceCompletionProvider *self, GtkSourceCompletionContext *context);
	gboolean (*is_trigger)(GtkSourceCompletionProvider *self, GtkTextIter *iter, gunichar ch);
	gboolean (*key_activates)(GtkSourceCompletionProvider *self,
				  GtkSourceCompletionContext *context,
				  GtkSourceCompletionProposal *proposal, guint keyval,
				  GdkModifierType state);
	void (*display)(GtkSourceCompletionProvider *self, GtkSourceCompletionContext *context,
			GtkSourceCompletionProposal *proposal, GtkSourceCompletionCell *cell);
	void (*refilter)(GtkSourceCompletionProvider *self, GtkSourceCompletionContext *context,
			 GListModel *model);
	void (*activate)(GtkSourceCompletionProvider *self, GtkSourceCompletionContext *context,
			 GtkSourceCompletionProposal *proposal);
};

DTK_PUBLIC void gtk_source_init(void);

DTK_PUBLIC GtkSourceBuffer *gtk_source_buffer_new(GtkTextTagTable *table);
DTK_PUBLIC void gtk_source_buffer_set_style_scheme(GtkSourceBuffer *buffer,
						   GtkSourceStyleScheme *scheme);
DTK_PUBLIC GtkSourceStyleScheme *gtk_source_buffer_get_style_scheme(GtkSourceBuffer *buffer);
DTK_PUBLIC void gtk_source_buffer_set_highlight_syntax(GtkSourceBuffer *buffer, gboolean highlight);
DTK_PUBLIC gboolean gtk_source_buffer_get_highlight_syntax(GtkSourceBuffer *buffer);
DTK_PUBLIC GtkSourceBuffer *gtk_source_buffer_new_with_language(GtkSourceLanguage *language);
DTK_PUBLIC GtkSourceLanguage *gtk_source_buffer_get_language(GtkSourceBuffer *buffer);
DTK_PUBLIC void gtk_source_buffer_set_language(GtkSourceBuffer *buffer, GtkSourceLanguage *language);
DTK_PUBLIC gboolean gtk_source_buffer_get_highlight_matching_brackets(GtkSourceBuffer *buffer);
DTK_PUBLIC void gtk_source_buffer_set_highlight_matching_brackets(GtkSourceBuffer *buffer, gboolean highlight);
DTK_PUBLIC gboolean gtk_source_buffer_get_loading(GtkSourceBuffer *buffer);
DTK_PUBLIC void gtk_source_buffer_ensure_highlight(GtkSourceBuffer *buffer,
						    const GtkTextIter *start,
						    const GtkTextIter *end);
DTK_PUBLIC gboolean gtk_source_buffer_iter_has_context_class(GtkSourceBuffer *buffer,
							      const GtkTextIter *iter,
							      const char *context_class);
DTK_PUBLIC char **gtk_source_buffer_get_context_classes_at_iter(GtkSourceBuffer *buffer,
								 const GtkTextIter *iter);
DTK_PUBLIC void gtk_source_buffer_set_implicit_trailing_newline(GtkSourceBuffer *buffer,
								gboolean implicit);
DTK_PUBLIC gboolean gtk_source_buffer_get_implicit_trailing_newline(GtkSourceBuffer *buffer);

DTK_PUBLIC GtkWidget *gtk_source_view_new(void);
DTK_PUBLIC GtkWidget *gtk_source_view_new_with_buffer(GtkSourceBuffer *buffer);
DTK_PUBLIC GtkSourceCompletion *gtk_source_view_get_completion(GtkSourceView *view);
DTK_PUBLIC void gtk_source_view_set_show_line_numbers(GtkSourceView *view, gboolean show);
DTK_PUBLIC gboolean gtk_source_view_get_show_line_numbers(GtkSourceView *view);

DTK_PUBLIC GtkSourceCompletion *gtk_source_completion_get_for_view(GtkSourceView *view);
DTK_PUBLIC void gtk_source_completion_add_provider(GtkSourceCompletion *completion,
						   GtkSourceCompletionProvider *provider);
DTK_PUBLIC void gtk_source_completion_remove_provider(GtkSourceCompletion *completion,
						      GtkSourceCompletionProvider *provider);
DTK_PUBLIC void gtk_source_completion_block_interactive(GtkSourceCompletion *completion);
DTK_PUBLIC void gtk_source_completion_unblock_interactive(GtkSourceCompletion *completion);
DTK_PUBLIC void gtk_source_completion_show(GtkSourceCompletion *completion);
DTK_PUBLIC void gtk_source_completion_hide(GtkSourceCompletion *completion);
DTK_PUBLIC GtkSourceView *gtk_source_completion_get_view(GtkSourceCompletion *completion);
DTK_PUBLIC GtkSourceBuffer *gtk_source_completion_get_buffer(GtkSourceCompletion *completion);
DTK_PUBLIC guint gtk_source_completion_get_page_size(GtkSourceCompletion *completion);
DTK_PUBLIC void gtk_source_completion_set_page_size(GtkSourceCompletion *completion, guint page_size);

DTK_PUBLIC gboolean gtk_source_completion_context_get_bounds(GtkSourceCompletionContext *context,
							     GtkTextIter *begin, GtkTextIter *end);
DTK_PUBLIC char *gtk_source_completion_context_get_word(GtkSourceCompletionContext *context);
DTK_PUBLIC GtkSourceCompletion *gtk_source_completion_context_get_completion(
	GtkSourceCompletionContext *context);
DTK_PUBLIC GtkSourceBuffer *gtk_source_completion_context_get_buffer(
	GtkSourceCompletionContext *context);

DTK_PUBLIC GtkSourceCompletionColumn gtk_source_completion_cell_get_column(
	GtkSourceCompletionCell *cell);
DTK_PUBLIC void gtk_source_completion_cell_set_text(GtkSourceCompletionCell *cell,
						    const char *text);
DTK_PUBLIC const char *gtk_source_completion_cell_get_text(GtkSourceCompletionCell *cell);

DTK_PUBLIC GtkSourceStyleSchemeManager *gtk_source_style_scheme_manager_new(void);
DTK_PUBLIC GtkSourceStyleSchemeManager *gtk_source_style_scheme_manager_get_default(void);
DTK_PUBLIC GtkSourceStyleScheme *gtk_source_style_scheme_manager_get_scheme(
	GtkSourceStyleSchemeManager *manager, const char *scheme_id);
DTK_PUBLIC const char *const *gtk_source_style_scheme_manager_get_scheme_ids(
	GtkSourceStyleSchemeManager *manager);
DTK_PUBLIC void gtk_source_style_scheme_manager_force_rescan(
	GtkSourceStyleSchemeManager *manager);
DTK_PUBLIC const char *gtk_source_style_scheme_get_id(GtkSourceStyleScheme *scheme);
DTK_PUBLIC const char *gtk_source_style_scheme_get_name(GtkSourceStyleScheme *scheme);
DTK_PUBLIC const char *gtk_source_style_scheme_get_description(GtkSourceStyleScheme *scheme);
DTK_PUBLIC const char *const *gtk_source_style_scheme_get_authors(GtkSourceStyleScheme *scheme);
DTK_PUBLIC const char *gtk_source_style_scheme_get_filename(GtkSourceStyleScheme *scheme);
DTK_PUBLIC const char *gtk_source_style_scheme_get_metadata(GtkSourceStyleScheme *scheme,
							    const char *name);
DTK_PUBLIC GtkSourceStyle *gtk_source_style_scheme_get_style(GtkSourceStyleScheme *scheme,
							      const char *style_id);

DTK_PUBLIC GtkSourceStyle *gtk_source_style_copy(const GtkSourceStyle *style);
DTK_PUBLIC void gtk_source_style_apply(const GtkSourceStyle *style, GtkTextTag *tag);

DTK_PUBLIC void gtk_source_style_scheme_manager_set_search_path(
	GtkSourceStyleSchemeManager *manager, const char *const *path);
DTK_PUBLIC void gtk_source_style_scheme_manager_append_search_path(
	GtkSourceStyleSchemeManager *manager, const char *path);
DTK_PUBLIC void gtk_source_style_scheme_manager_prepend_search_path(
	GtkSourceStyleSchemeManager *manager, const char *path);
DTK_PUBLIC const char *const *gtk_source_style_scheme_manager_get_search_path(
	GtkSourceStyleSchemeManager *manager);

DTK_PUBLIC GtkSourceLanguageManager *gtk_source_language_manager_new(void);
DTK_PUBLIC GtkSourceLanguageManager *gtk_source_language_manager_get_default(void);
DTK_PUBLIC const char *const *gtk_source_language_manager_get_search_path(
	GtkSourceLanguageManager *manager);
DTK_PUBLIC void gtk_source_language_manager_set_search_path(
	GtkSourceLanguageManager *manager, const char *const *dirs);
DTK_PUBLIC void gtk_source_language_manager_append_search_path(
	GtkSourceLanguageManager *manager, const char *path);
DTK_PUBLIC void gtk_source_language_manager_prepend_search_path(
	GtkSourceLanguageManager *manager, const char *path);
DTK_PUBLIC const char *const *gtk_source_language_manager_get_language_ids(
	GtkSourceLanguageManager *manager);
DTK_PUBLIC GtkSourceLanguage *gtk_source_language_manager_get_language(
	GtkSourceLanguageManager *manager, const char *id);
DTK_PUBLIC GtkSourceLanguage *gtk_source_language_manager_guess_language(
	GtkSourceLanguageManager *manager, const char *filename, const char *content_type);
DTK_PUBLIC GtkSourceLanguage *gtk_source_language_manager_guess_language_from_content(
	GtkSourceLanguageManager *manager, const char *filename, const char *content);

DTK_PUBLIC const char *gtk_source_language_get_id(GtkSourceLanguage *language);
DTK_PUBLIC const char *gtk_source_language_get_name(GtkSourceLanguage *language);
DTK_PUBLIC const char *gtk_source_language_get_section(GtkSourceLanguage *language);
DTK_PUBLIC gboolean gtk_source_language_get_hidden(GtkSourceLanguage *language);
DTK_PUBLIC const char *gtk_source_language_get_metadata(GtkSourceLanguage *language,
							 const char *name);
DTK_PUBLIC char **gtk_source_language_get_mime_types(GtkSourceLanguage *language);
DTK_PUBLIC char **gtk_source_language_get_globs(GtkSourceLanguage *language);
DTK_PUBLIC char **gtk_source_language_get_style_ids(GtkSourceLanguage *language);
DTK_PUBLIC const char *gtk_source_language_get_style_name(GtkSourceLanguage *language,
							   const char *style_id);
DTK_PUBLIC const char *gtk_source_language_get_style_fallback(GtkSourceLanguage *language,
							       const char *style_id);

G_END_DECLS

#endif /* __GTK_SOURCE_H__ */
