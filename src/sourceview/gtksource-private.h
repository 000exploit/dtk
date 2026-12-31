/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef GTK_SOURCE_PRIVATE_H
#define GTK_SOURCE_PRIVATE_H
#include <gtksourceview/gtksource.h>
#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>

G_BEGIN_DECLS

typedef struct _SvRegex SvRegex;
typedef struct _SvContextDefinition SvContextDefinition;
typedef struct _SvContextData SvContextData;
typedef struct _SvContext SvContext;

typedef enum {
	SV_REGEX_CASELESS = 1 << 0,
	SV_REGEX_EXTENDED = 1 << 1,
	SV_REGEX_DUPNAMES = 1 << 2
} SvRegexFlags;

typedef enum {
	SV_CONTEXT_EXTEND_PARENT = 1 << 0,
	SV_CONTEXT_END_PARENT = 1 << 1,
	SV_CONTEXT_END_AT_LINE_END = 1 << 2,
	SV_CONTEXT_FIRST_LINE_ONLY = 1 << 3,
	SV_CONTEXT_ONCE_ONLY = 1 << 4,
	SV_CONTEXT_STYLE_INSIDE = 1 << 5
} SvContextFlags;

typedef enum {
	SV_CONTEXT_IGNORE_STYLE = 1 << 0,
	SV_CONTEXT_OVERRIDE_STYLE = 1 << 1,
	SV_CONTEXT_REF_ORIGINAL = 1 << 2
} SvContextRefOptions;

typedef enum {
	SV_CONTEXT_TYPE_SIMPLE = 0,
	SV_CONTEXT_TYPE_CONTAINER = 1
} SvContextType;

typedef enum {
	SV_SUBPATTERN_DEFAULT = 0,
	SV_SUBPATTERN_START = 1,
	SV_SUBPATTERN_END = 2
} SvSubPatternWhere;

typedef struct {
	char *name;
	char *map_to;
} SvStyleInfo;

typedef struct {
	char *name;
	gboolean enabled;
} SvContextClass;

typedef struct {
	char *style;
	SvSubPatternWhere where;
	GSList *classes; /* SvContextClass* */
	guint index;
	gboolean is_named;
	int num;
	char *name;
} SvSubPatternDef;

typedef struct {
	union {
		char *id;
		SvContextDefinition *def;
	} u;
	char *style;
	gboolean is_ref_all;
	gboolean resolved;
	gboolean override_style;
	gboolean override_style_deep;
} SvDefinitionChild;

struct _SvContextDefinition {
	char *id;
	SvContextType type;
	SvRegex *match; /* simple */
	SvRegex *start; /* container */
	SvRegex *end;   /* container */
	char *default_style;
	GSList *children; /* SvDefinitionChild* */
	GSList *sub_patterns; /* SvSubPatternDef* */
	GSList *classes; /* SvContextClass* */
	SvRegex *reg_all;
	guint flags;
	guint ref_count;
};

struct _SvContextData {
	guint ref_count;
	GtkSourceLanguage *lang;
	GHashTable *definitions; /* id -> SvContextDefinition* */
	GHashTable *originals;   /* @id -> SvContextDefinition* */
};

struct _GtkSourceLanguage {
	GObject parent_instance;
	char *filename;
	char *id;
	char *name;
	char *section;
	gboolean hidden;
	GHashTable *properties; /* metadata */
	GHashTable *styles;     /* id -> SvStyleInfo* */
	GHashTable *style_aliases;
	SvContextData *ctx_data;
	gboolean ctx_parsed;
	gboolean ctx_parse_failed;
	GtkSourceLanguageManager *manager; /* weak */
};

typedef guint GtkSourceStyleMask;

/* style module internals */
GtkSourceStyleMask sv_style_get_mask(GtkSourceStyle *style);
const char *sv_style_get_foreground(GtkSourceStyle *style);
const char *sv_style_get_background(GtkSourceStyle *style);
const char *sv_style_get_line_background(GtkSourceStyle *style);
const char *sv_style_get_underline_color(GtkSourceStyle *style);
int sv_style_get_underline(GtkSourceStyle *style);
int sv_style_get_weight(GtkSourceStyle *style);
gboolean sv_style_get_bold(GtkSourceStyle *style);
gboolean sv_style_get_italic(GtkSourceStyle *style);
gboolean sv_style_get_strikethrough(GtkSourceStyle *style);

/* language module internals */
SvContextData *sv_language_get_context_data(GtkSourceLanguage *lang);
SvContextData *sv_context_data_ref(SvContextData *data);
void sv_context_data_unref(SvContextData *data);
SvStyleInfo *sv_style_info_new(const char *name, const char *map_to);
void sv_style_info_free(gpointer data);

/* regex module */
SvRegex *sv_regex_new(const char *pattern, guint flags, gboolean anchored, GError **error);
SvRegex *sv_regex_ref(SvRegex *regex);
void sv_regex_unref(SvRegex *regex);
gboolean sv_regex_is_resolved(SvRegex *regex);
gboolean sv_regex_has_start_ref(const char *pattern);
SvRegex *sv_regex_resolve(SvRegex *regex, SvRegex *start_regex, const char *matched_text);
const char *sv_regex_get_pattern(SvRegex *regex);
gboolean sv_regex_match(SvRegex *regex, const char *text, int byte_len, int byte_pos);
void sv_regex_fetch_pos_bytes(SvRegex *regex, int num, int *start_pos, int *end_pos);
void sv_regex_fetch_pos(SvRegex *regex, const char *text, int num, int *start_pos, int *end_pos);
void sv_regex_fetch_named_pos(SvRegex *regex, const char *text, const char *name, int *start_pos, int *end_pos);
char *sv_regex_fetch(SvRegex *regex, int num);

/* internal libgtk helper */
DTK_PUBLIC void dtk_text_buffer_remove_tags_in_range(GtkTextBuffer *buffer, GHashTable *tag_set,
						     int start, int end);
DTK_PUBLIC const char *dtk_text_buffer_peek_text(GtkTextBuffer *buffer, int *byte_len,
						  int *char_len);

/* engine/private buffer hooks */
typedef struct _SvHighlighter SvHighlighter;
SvHighlighter *sv_highlighter_new(GtkSourceBuffer *buffer);
void sv_highlighter_free(SvHighlighter *h);
void sv_highlighter_set_language(SvHighlighter *h, GtkSourceLanguage *language);
void sv_highlighter_set_style_scheme(SvHighlighter *h, GtkSourceStyleScheme *scheme);
void sv_highlighter_set_syntax_enabled(SvHighlighter *h, gboolean enabled);
void sv_highlighter_notify_change(SvHighlighter *h, int start_offset, int removed_chars,
				  int added_chars, int removed_newlines, int added_newlines);
void sv_highlighter_notify_full_change(SvHighlighter *h);
void sv_highlighter_update(SvHighlighter *h);
void sv_highlighter_ensure(SvHighlighter *h);
char **sv_highlighter_get_classes_at_iter(SvHighlighter *h, const GtkTextIter *iter);
gboolean sv_highlighter_take_updated_range(SvHighlighter *h, int *start_char, int *end_char);

G_END_DECLS
#endif
