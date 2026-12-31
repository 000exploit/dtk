/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * dtk-sysprof — lightweight Sysprof capture reader, merger and recorder.
 *
 * Built as an optional standalone tool (-Dsysprof-tool) using only the BSD
 * sysprof-capture-4 library plus GLib.  It does not link the GPL sysprof
 * application libraries and is not part of the DTK libraries.
 *
 * Supports captures produced by DTK (-Dsysprof=enabled|auto), sysprof-cli
 * and the upstream Sysprof application.  Modes:
 *   summary (default)  overview, top marks/spans, counters, frame summary
 *   --marks            per group/mark statistics with duration rollups
 *   --counters         counter definitions with last/min/max values
 *   --frames           frame timeline (frame advance/phases/GTK frame spans)
 *   --timeline         chronological mark/span listing
 *   --json             machine-readable summary and tables
 *   --html FILE        standalone HTML report
 *   --merge OUT        merge capture files into a new .syscap
 *   record OUT -- CMD  run CMD with DTK_SYSPROF_CAPTURE=OUT
 */
#include <glib.h>
#include <sysprof-capture.h>

#include <errno.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

typedef enum {
	MODE_SUMMARY,
	MODE_MARKS,
	MODE_COUNTERS,
	MODE_FRAMES,
	MODE_TIMELINE,
	MODE_JSON,
	MODE_HTML,
	MODE_MERGE,
	MODE_RECORD,
} ToolMode;

typedef struct {
	char *group;
	char *name;
	guint64 count;
	guint64 spans;
	gint64 total_ns;
	gint64 min_ns;
	gint64 max_ns;
} MarkStat;

typedef struct {
	guint32 id;
	char category[32];
	char name[32];
	char description[56];
	guint32 type;
	guint64 sets;
	gint64 value;
	gint64 min;
	gint64 max;
	gboolean seen;
} CounterStat;

typedef struct {
	gint64 frame;
	gint64 time_us;
	guint64 phases;
	gint64 phase_ns[7];
	gint64 layout_ns;
	gint64 paint_ns;
	gint64 snapshot_ns;
	gint64 render_ns;
	gint64 present_ns;
	guint64 damage_rects;
	guint64 damage_pixels;
	gint64 damage_full;
} FrameRecord;

typedef struct {
	gint64 time_ns;
	gint64 duration_ns;
	char *group;
	char *name;
	char *message;
} MarkEvent;

typedef struct {
	GHashTable *mark_stats; /* key "group/name" -> MarkStat* */
	GHashTable *counters;   /* GUINT_TO_POINTER(id) -> CounterStat* */
	GPtrArray *frames;      /* FrameRecord* */
	GArray *timeline;       /* MarkEvent (only in timeline mode) */
	guint64 frame_counts[32];
	guint64 total_marks;
	guint64 total_spans;
	guint64 total_counter_defs;
	guint64 total_counter_sets;
	guint64 total_samples;
	guint64 total_other;
	gint64 start_time;
	gint64 end_time;
	gboolean want_timeline;
	FrameRecord *current_frame;
} CaptureData;

typedef struct {
	ToolMode mode;
	char *html_path;
	char *merge_out;
	char *group_filter;
	char *name_filter;
	guint64 limit;
	gboolean limit_set;
	char **files;
	int n_files;
	char **cmd_argv;
	int n_cmd;
} Options;

static void usage(FILE *fp)
{
	fprintf(fp,
		"Usage: dtk-sysprof [OPTIONS] FILE...\n"
		"       dtk-sysprof --merge OUT.syscap FILE...\n"
		"       dtk-sysprof record [--force] OUT.syscap -- COMMAND [ARGS...]\n"
		"\n"
		"Options:\n"
		"  --summary          capture overview (default)\n"
		"  --marks            mark/span statistics\n"
		"  --counters         counter definitions and values\n"
		"  --frames           frame timeline from GDK/GTK marks\n"
		"  --timeline         chronological marks/spans\n"
		"  --json             JSON summary\n"
		"  --html FILE        write standalone HTML report\n"
		"  --merge OUT        merge input captures into OUT\n"
		"  --group GROUP      filter marks by group (file modes)\n"
		"  --name SUBSTR      filter marks by name substring\n"
		"  --limit N          limit rows/events\n"
		"  --force            overwrite capture in record/merge mode\n"
		"  -h, --help         show this help\n");
}

static gint64 parse_i64_after(const char *message, const char *prefix)
{
	const char *p = message ? strstr(message, prefix) : NULL;
	if (!p)
		return 0;
	p += strlen(prefix);
	return g_ascii_strtoll(p, NULL, 10);
}

static guint64 parse_u64_after(const char *message, const char *prefix)
{
	const char *p = message ? strstr(message, prefix) : NULL;
	if (!p)
		return 0;
	p += strlen(prefix);
	return g_ascii_strtoull(p, NULL, 10);
}

static MarkStat *get_mark_stat(CaptureData *data, const char *group, const char *name)
{
	char *key = g_strdup_printf("%s/%s", group, name);
	MarkStat *stat = g_hash_table_lookup(data->mark_stats, key);
	if (!stat) {
		stat = g_new0(MarkStat, 1);
		stat->group = g_strdup(group);
		stat->name = g_strdup(name);
		stat->min_ns = G_MAXINT64;
		g_hash_table_insert(data->mark_stats, key, stat);
	} else {
		g_free(key);
	}
	return stat;
}

static void update_mark_stats(CaptureData *data, const char *group, const char *name,
			      gint64 duration_ns)
{
	MarkStat *stat = get_mark_stat(data, group, name);
	stat->count++;
	if (duration_ns > 0) {
		stat->spans++;
		stat->total_ns += duration_ns;
		if (duration_ns < stat->min_ns)
			stat->min_ns = duration_ns;
		if (duration_ns > stat->max_ns)
			stat->max_ns = duration_ns;
	}
	if (strcmp(group, "GDK") == 0 && strcmp(name, "frame.advance") == 0)
		data->current_frame = NULL; /* mark handled separately */
}

static CounterStat *get_counter(CaptureData *data, guint32 id)
{
	CounterStat *c = g_hash_table_lookup(data->counters, GUINT_TO_POINTER(id));
	if (!c) {
		c = g_new0(CounterStat, 1);
		c->id = id;
		c->min = G_MAXINT64;
		c->max = G_MININT64;
		g_hash_table_insert(data->counters, GUINT_TO_POINTER(id), c);
	}
	return c;
}

static void record_counter_value(CounterStat *c, gint64 value, gboolean has_def)
{
	if (!c->seen) {
		c->min = value;
		c->max = value;
		c->seen = TRUE;
	} else {
		if (value < c->min)
			c->min = value;
		if (value > c->max)
			c->max = value;
	}
	c->value = value;
	if (!has_def)
		c->sets++;
}

static void note_mark(CaptureData *data, const SysprofCaptureMark *mark, gint64 msg_len)
{
	char group[sizeof(mark->group) + 1] = { 0 };
	char name[sizeof(mark->name) + 1] = { 0 };
	memcpy(group, mark->group, strnlen(mark->group, sizeof(mark->group)));
	memcpy(name, mark->name, strnlen(mark->name, sizeof(mark->name)));
	if (msg_len < 0)
		msg_len = 0;
	if (msg_len > 4096)
		msg_len = 4096;
	char *message = g_strndup(mark->message, (gsize)msg_len);

	data->total_marks++;
	if (mark->duration > 0)
		data->total_spans++;
	update_mark_stats(data, group, name, mark->duration);

	if (data->want_timeline) {
		MarkEvent ev = {
			.time_ns = mark->frame.time,
			.duration_ns = mark->duration,
			.group = g_strdup(group),
			.name = g_strdup(name),
			.message = g_strdup(message),
		};
		g_array_append_val(data->timeline, ev);
	}

	if (strcmp(group, "GDK") == 0 && strcmp(name, "frame.advance") == 0) {
		FrameRecord *fr = g_new0(FrameRecord, 1);
		fr->frame = parse_i64_after(message, "frame=");
		fr->time_us = parse_i64_after(message, "time_us=");
		const char *p = strstr(message, "phases=0x");
		fr->phases = p ? g_ascii_strtoull(p + 9, NULL, 16) : 0;
		g_ptr_array_add(data->frames, fr);
		data->current_frame = fr;
	} else if (data->current_frame) {
		FrameRecord *fr = data->current_frame;
		const char *phase_prefix = "frame.phase.";
		if (strcmp(group, "GDK") == 0 && strncmp(name, phase_prefix, strlen(phase_prefix)) == 0) {
			static const char *pnames[] = {
				"flush_events", "before_paint", "update", "layout",
				"paint", "resume_events", "after_paint",
			};
			const char *suffix = name + strlen(phase_prefix);
			for (guint i = 0; i < G_N_ELEMENTS(pnames); i++) {
				if (strcmp(suffix, pnames[i]) == 0)
					fr->phase_ns[i] += mark->duration;
			}
		} else if (strcmp(group, "GTK") == 0) {
			if (strcmp(name, "frame.layout") == 0)
				fr->layout_ns += mark->duration;
			else if (strcmp(name, "frame.paint") == 0)
				fr->paint_ns += mark->duration;
			else if (strcmp(name, "frame.snapshot") == 0)
				fr->snapshot_ns += mark->duration;
			else if (strcmp(name, "frame.render") == 0)
				fr->render_ns += mark->duration;
			else if (strcmp(name, "frame.present") == 0)
				fr->present_ns += mark->duration;
			else if (strcmp(name, "frame.damage") == 0) {
				fr->damage_rects += parse_u64_after(message, "rects=");
				fr->damage_pixels += parse_u64_after(message, "pixels=");
				fr->damage_full = parse_i64_after(message, "full=");
			}
		}
	}
	g_free(message);
}

static gboolean parse_capture(const char *path, CaptureData *data)
{
	SysprofCaptureReader *reader = sysprof_capture_reader_new(path);
	if (!reader) {
		fprintf(stderr, "dtk-sysprof: cannot open capture '%s': %s\n", path,
			g_strerror(errno));
		return FALSE;
	}
	data->start_time = sysprof_capture_reader_get_start_time(reader);
	data->end_time = sysprof_capture_reader_get_end_time(reader);

	SysprofCaptureFrameType type;
	while (sysprof_capture_reader_peek_type(reader, &type)) {
		if ((guint)type < G_N_ELEMENTS(data->frame_counts))
			data->frame_counts[type]++;
		switch (type) {
		case SYSPROF_CAPTURE_FRAME_MARK: {
			const SysprofCaptureMark *mark = sysprof_capture_reader_read_mark(reader);
			if (!mark)
				goto out;
			gint64 msg_len = (gint64)mark->frame.len -
					 (gint64)(G_STRUCT_OFFSET(SysprofCaptureMark, message));
			note_mark(data, mark, msg_len);
			break;
		}
		case SYSPROF_CAPTURE_FRAME_CTRDEF: {
			const SysprofCaptureCounterDefine *def =
				sysprof_capture_reader_read_counter_define(reader);
			if (!def)
				goto out;
			data->total_counter_defs++;
			for (uint32_t i = 0; i < def->n_counters; i++) {
				const SysprofCaptureCounter *src = &def->counters[i];
				guint32 id = src->id;
				if (!id)
					continue;
				CounterStat *c = get_counter(data, id);
				memcpy(c->category, src->category, sizeof(c->category));
				c->category[sizeof(c->category) - 1] = 0;
				memcpy(c->name, src->name, sizeof(c->name));
				c->name[sizeof(c->name) - 1] = 0;
				memcpy(c->description, src->description, sizeof(c->description));
				c->description[sizeof(c->description) - 1] = 0;
				c->type = src->type;
				gint64 v = src->type == SYSPROF_CAPTURE_COUNTER_INT64 ?
						   src->value.v64 : 0;
				record_counter_value(c, v, TRUE);
			}
			break;
		}
		case SYSPROF_CAPTURE_FRAME_CTRSET: {
			const SysprofCaptureCounterSet *set =
				sysprof_capture_reader_read_counter_set(reader);
			if (!set)
				goto out;
			data->total_counter_sets++;
			for (uint32_t i = 0; i < set->n_values; i++) {
				for (guint j = 0; j < 8; j++) {
					guint32 id = set->values[i].ids[j];
					if (!id)
						continue;
					CounterStat *c = get_counter(data, id);
					record_counter_value(c, set->values[i].values[j].v64,
							     FALSE);
				}
			}
			break;
		}
		case SYSPROF_CAPTURE_FRAME_SAMPLE:
			if (!sysprof_capture_reader_read_sample(reader))
				goto out;
			data->total_samples++;
			break;
		default:
			if (!sysprof_capture_reader_skip(reader))
				goto out;
			if (type != SYSPROF_CAPTURE_FRAME_TIMESTAMP &&
			    type != SYSPROF_CAPTURE_FRAME_PROCESS &&
			    type != SYSPROF_CAPTURE_FRAME_MAP &&
			    type != SYSPROF_CAPTURE_FRAME_EXIT &&
			    type != SYSPROF_CAPTURE_FRAME_FORK &&
			    type != SYSPROF_CAPTURE_FRAME_LOG &&
			    type != SYSPROF_CAPTURE_FRAME_METADATA)
				data->total_other++;
			break;
		}
	}
out:
	sysprof_capture_reader_unref(reader);
	return TRUE;
}

static CaptureData *capture_data_new(gboolean want_timeline)
{
	CaptureData *data = g_new0(CaptureData, 1);
	data->mark_stats = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
						 g_free);
	data->counters = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL,
					       g_free);
	data->frames = g_ptr_array_new_with_free_func(g_free);
	data->timeline = g_array_new(FALSE, FALSE, sizeof(MarkEvent));
	data->want_timeline = want_timeline;
	return data;
}

static void mark_event_clear(gpointer p)
{
	MarkEvent *ev = p;
	g_free(ev->group);
	g_free(ev->name);
	g_free(ev->message);
}

static void capture_data_free(CaptureData *data)
{
	g_hash_table_destroy(data->mark_stats);
	g_hash_table_destroy(data->counters);
	g_ptr_array_free(data->frames, TRUE);
	for (guint i = 0; i < data->timeline->len; i++)
		mark_event_clear(&g_array_index(data->timeline, MarkEvent, i));
	g_array_free(data->timeline, TRUE);
	g_free(data);
}

static int mark_stat_cmp_desc(gconstpointer a, gconstpointer b)
{
	const MarkStat *ma = *(MarkStat * const *)a;
	const MarkStat *mb = *(MarkStat * const *)b;
	if (ma->total_ns != mb->total_ns)
		return ma->total_ns < mb->total_ns ? 1 : -1;
	if (ma->count != mb->count)
		return ma->count < mb->count ? 1 : -1;
	return g_strcmp0(ma->group, mb->group) ?: g_strcmp0(ma->name, mb->name);
}

static GPtrArray *sorted_mark_stats(CaptureData *data)
{
	GPtrArray *arr = g_ptr_array_new();
	GHashTableIter iter;
	gpointer key, value;
	g_hash_table_iter_init(&iter, data->mark_stats);
	while (g_hash_table_iter_next(&iter, &key, &value))
		g_ptr_array_add(arr, value);
	g_ptr_array_sort(arr, mark_stat_cmp_desc);
	return arr;
}

static int counter_cmp(gconstpointer a, gconstpointer b)
{
	const CounterStat *ca = *(CounterStat * const *)a;
	const CounterStat *cb = *(CounterStat * const *)b;
	int r = g_strcmp0(ca->category, cb->category);
	if (r)
		return r;
	return g_strcmp0(ca->name, cb->name);
}

static GPtrArray *sorted_counters(CaptureData *data)
{
	GPtrArray *arr = g_ptr_array_new();
	GHashTableIter iter;
	gpointer key, value;
	g_hash_table_iter_init(&iter, data->counters);
	while (g_hash_table_iter_next(&iter, &key, &value))
		g_ptr_array_add(arr, value);
	g_ptr_array_sort(arr, counter_cmp);
	return arr;
}

static gboolean mark_matches(const Options *opt, const char *group, const char *name)
{
	if (opt->group_filter && strcmp(opt->group_filter, group) != 0)
		return FALSE;
	if (opt->name_filter && !strstr(name, opt->name_filter))
		return FALSE;
	return TRUE;
}

static void print_marks_text(CaptureData *data, const Options *opt, FILE *fp)
{
	GPtrArray *stats = sorted_mark_stats(data);
	guint printed = 0;
	fprintf(fp, "%-8s %-28s %8s %8s %11s %11s %11s %11s\n",
		"Group", "Mark", "Count", "Spans", "Total(us)", "Avg(us)", "Min(us)",
		"Max(us)");
	for (guint i = 0; i < stats->len; i++) {
		MarkStat *s = g_ptr_array_index(stats, i);
		if (!mark_matches(opt, s->group, s->name))
			continue;
		if (opt->limit_set && printed >= opt->limit)
			break;
		double avg = s->spans ? (double)s->total_ns / (double)s->spans / 1000.0 : 0.0;
		fprintf(fp, "%-8s %-28s %8" G_GUINT64_FORMAT " %8" G_GUINT64_FORMAT
			" %11.1f %11.2f %11.2f %11.2f\n",
			s->group, s->name, s->count, s->spans,
			(double)s->total_ns / 1000.0, avg,
			s->spans ? (double)s->min_ns / 1000.0 : 0.0,
			(double)s->max_ns / 1000.0);
		printed++;
	}
	g_ptr_array_free(stats, TRUE);
}

static void print_counters_text(CaptureData *data, const Options *opt, FILE *fp)
{
	GPtrArray *counters = sorted_counters(data);
	guint printed = 0;
	fprintf(fp, "%-10s %-26s %10s %14s %14s %14s %s\n",
		"Category", "Counter", "Sets", "Last", "Min", "Max", "Description");
	for (guint i = 0; i < counters->len; i++) {
		CounterStat *c = g_ptr_array_index(counters, i);
		if (opt->group_filter && g_ascii_strcasecmp(opt->group_filter, c->category) != 0)
			continue;
		if (opt->name_filter && !strstr(c->name, opt->name_filter))
			continue;
		if (opt->limit_set && printed >= opt->limit)
			break;
		fprintf(fp, "%-10s %-26s %10" G_GUINT64_FORMAT " %14" G_GINT64_FORMAT
			" %14" G_GINT64_FORMAT " %14" G_GINT64_FORMAT " %s\n",
			c->category, c->name, c->sets, c->value,
			c->seen ? c->min : 0, c->seen ? c->max : 0, c->description);
		printed++;
	}
	g_ptr_array_free(counters, TRUE);
}

static void frame_phase_sum(const FrameRecord *fr, gint64 *total_out, gint64 *max_out)
{
	gint64 total = 0, max = 0;
	for (guint i = 0; i < G_N_ELEMENTS(fr->phase_ns); i++) {
		total += fr->phase_ns[i];
		if (fr->phase_ns[i] > max)
			max = fr->phase_ns[i];
	}
	if (total_out)
		*total_out = total;
	if (max_out)
		*max_out = max;
}

static void print_frames_text(CaptureData *data, const Options *opt, FILE *fp)
{
	guint64 total_damage_px = 0, total_damage_rects = 0;
	gint64 total_dur = 0;
	guint printed = 0;
	fprintf(fp, "%7s %12s %8s %10s %10s %10s %10s %10s %10s %7s %10s %4s\n",
		"Frame", "Time(us)", "Phases", "Clock(us)", "Layout(us)", "Paint(us)",
		"Snap(us)", "Render(us)", "Present(us)", "Rects", "Pixels", "Full");
	for (guint i = 0; i < data->frames->len; i++) {
		FrameRecord *fr = g_ptr_array_index(data->frames, i);
		gint64 clock_ns = 0, max_phase = 0;
		frame_phase_sum(fr, &clock_ns, &max_phase);
		total_dur += clock_ns;
		total_damage_px += fr->damage_pixels;
		total_damage_rects += fr->damage_rects;
		if (opt->limit_set && printed >= opt->limit)
			continue;
		fprintf(fp, "%7" G_GINT64_FORMAT " %12" G_GINT64_FORMAT " 0x%06" G_GINT64_MODIFIER
			"x %10.2f %10.2f %10.2f %10.2f %10.2f %10.2f %7" G_GUINT64_FORMAT
			" %10" G_GUINT64_FORMAT " %4" G_GINT64_FORMAT "\n",
			fr->frame, fr->time_us, fr->phases,
			(double)clock_ns / 1000.0, (double)fr->layout_ns / 1000.0,
			(double)fr->paint_ns / 1000.0, (double)fr->snapshot_ns / 1000.0,
			(double)fr->render_ns / 1000.0, (double)fr->present_ns / 1000.0,
			fr->damage_rects, fr->damage_pixels, fr->damage_full);
		printed++;
	}
	fprintf(fp, "frames=%u total_clock_ms=%.2f avg_clock_us=%.2f damage_rects=%" G_GUINT64_FORMAT
		" damage_pixels=%" G_GUINT64_FORMAT "\n",
		data->frames->len, (double)total_dur / 1e6,
		data->frames->len ? (double)total_dur / 1000.0 / data->frames->len : 0.0,
		total_damage_rects, total_damage_px);
}

static int mark_event_cmp(gconstpointer a, gconstpointer b)
{
	const MarkEvent *ea = a;
	const MarkEvent *eb = b;
	if (ea->time_ns < eb->time_ns)
		return -1;
	if (ea->time_ns > eb->time_ns)
		return 1;
	return 0;
}

static void print_timeline_text(CaptureData *data, const Options *opt, FILE *fp)
{
	g_array_sort(data->timeline, mark_event_cmp);
	fprintf(fp, "%12s %10s %-8s %-28s %s\n", "Time(ms)", "Dur(us)", "Group", "Mark",
		"Message");
	guint printed = 0;
	for (guint i = 0; i < data->timeline->len; i++) {
		MarkEvent *ev = &g_array_index(data->timeline, MarkEvent, i);
		if (!mark_matches(opt, ev->group, ev->name))
			continue;
		if (opt->limit_set && printed >= opt->limit)
			break;
		double rel_ms = (double)(ev->time_ns - data->start_time) / 1e6;
		fprintf(fp, "%12.3f %10.1f %-8s %-28s %s\n", rel_ms,
			(double)ev->duration_ns / 1000.0, ev->group, ev->name,
			ev->message ? ev->message : "");
		printed++;
	}
}

static void json_string(FILE *fp, const char *s)
{
	fputc('"', fp);
	for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p; p++) {
		switch (*p) {
		case '"': fputs("\\\"", fp); break;
		case '\\': fputs("\\\\", fp); break;
		case '\n': fputs("\\n", fp); break;
		case '\r': fputs("\\r", fp); break;
		case '\t': fputs("\\t", fp); break;
		default:
			if (*p < 0x20)
				fprintf(fp, "\\u%04x", *p);
			else
				fputc(*p, fp);
		}
	}
	fputc('"', fp);
}

static void print_json(FILE *fp, CaptureData *data, const Options *opt)
{
	GPtrArray *stats = sorted_mark_stats(data);
	GPtrArray *counters = sorted_counters(data);
	fprintf(fp, "{\n");
	fprintf(fp, "  \"duration_ns\": %" G_GINT64_FORMAT ",\n",
		data->end_time - data->start_time);
	fprintf(fp, "  \"marks\": %" G_GUINT64_FORMAT ",\n", data->total_marks);
	fprintf(fp, "  \"spans\": %" G_GUINT64_FORMAT ",\n", data->total_spans);
	fprintf(fp, "  \"samples\": %" G_GUINT64_FORMAT ",\n", data->total_samples);
	fprintf(fp, "  \"counter_defs\": %" G_GUINT64_FORMAT ",\n", data->total_counter_defs);
	fprintf(fp, "  \"counter_sets\": %" G_GUINT64_FORMAT ",\n", data->total_counter_sets);
	fprintf(fp, "  \"frames\": %u,\n", data->frames->len);
	fprintf(fp, "  \"mark_stats\": [\n");
	guint printed = 0;
	for (guint i = 0; i < stats->len; i++) {
		MarkStat *s = g_ptr_array_index(stats, i);
		if (!mark_matches(opt, s->group, s->name))
			continue;
		if (opt->limit_set && printed >= opt->limit)
			break;
		if (printed)
			fprintf(fp, ",\n");
		fprintf(fp, "    {\"group\": ");
		json_string(fp, s->group);
		fprintf(fp, ", \"name\": ");
		json_string(fp, s->name);
		fprintf(fp, ", \"count\": %" G_GUINT64_FORMAT ", \"spans\": %" G_GUINT64_FORMAT
			", \"total_ns\": %" G_GINT64_FORMAT ", \"min_ns\": %" G_GINT64_FORMAT
			", \"max_ns\": %" G_GINT64_FORMAT "}",
			s->count, s->spans, s->total_ns, s->spans ? s->min_ns : 0,
			s->max_ns);
		printed++;
	}
	fprintf(fp, "\n  ],\n  \"counters\": [\n");
	printed = 0;
	for (guint i = 0; i < counters->len; i++) {
		CounterStat *c = g_ptr_array_index(counters, i);
		if (opt->group_filter && g_ascii_strcasecmp(opt->group_filter, c->category) != 0)
			continue;
		if (opt->name_filter && !strstr(c->name, opt->name_filter))
			continue;
		if (opt->limit_set && printed >= opt->limit)
			break;
		if (printed)
			fprintf(fp, ",\n");
		fprintf(fp, "    {\"category\": ");
		json_string(fp, c->category);
		fprintf(fp, ", \"name\": ");
		json_string(fp, c->name);
		fprintf(fp, ", \"description\": ");
		json_string(fp, c->description);
		fprintf(fp, ", \"sets\": %" G_GUINT64_FORMAT ", \"value\": %" G_GINT64_FORMAT
			", \"min\": %" G_GINT64_FORMAT ", \"max\": %" G_GINT64_FORMAT "}",
			c->sets, c->value, c->seen ? c->min : 0, c->seen ? c->max : 0);
		printed++;
	}
	fprintf(fp, "\n  ],\n  \"frame_data\": [\n");
	printed = 0;
	for (guint i = 0; i < data->frames->len; i++) {
		FrameRecord *fr = g_ptr_array_index(data->frames, i);
		gint64 clock_ns = 0;
		frame_phase_sum(fr, &clock_ns, NULL);
		if (opt->limit_set && printed >= opt->limit)
			break;
		if (printed)
			fprintf(fp, ",\n");
		fprintf(fp, "    {\"frame\": %" G_GINT64_FORMAT ", \"time_us\": %" G_GINT64_FORMAT
			", \"phases\": %" G_GUINT64_FORMAT ", \"clock_ns\": %" G_GINT64_FORMAT
			", \"layout_ns\": %" G_GINT64_FORMAT ", \"paint_ns\": %" G_GINT64_FORMAT
			", \"snapshot_ns\": %" G_GINT64_FORMAT ", \"render_ns\": %" G_GINT64_FORMAT
			", \"present_ns\": %" G_GINT64_FORMAT ", \"damage_rects\": %" G_GUINT64_FORMAT
			", \"damage_pixels\": %" G_GUINT64_FORMAT "}",
			fr->frame, fr->time_us, fr->phases, clock_ns, fr->layout_ns,
			fr->paint_ns, fr->snapshot_ns, fr->render_ns, fr->present_ns,
			fr->damage_rects, fr->damage_pixels);
		printed++;
	}
	fprintf(fp, "\n  ]\n}\n");
	g_ptr_array_free(stats, TRUE);
	g_ptr_array_free(counters, TRUE);
}

static void html_escape(FILE *fp, const char *s)
{
	for (const char *p = s ? s : ""; *p; p++) {
		switch (*p) {
		case '<': fputs("&lt;", fp); break;
		case '>': fputs("&gt;", fp); break;
		case '&': fputs("&amp;", fp); break;
		case '"': fputs("&quot;", fp); break;
		default: fputc(*p, fp); break;
		}
	}
}

static gboolean write_html(const char *path, CaptureData *data, const Options *opt)
{
	FILE *fp = fopen(path, "w");
	if (!fp) {
		fprintf(stderr, "dtk-sysprof: cannot write '%s': %s\n", path, g_strerror(errno));
		return FALSE;
	}
	GPtrArray *stats = sorted_mark_stats(data);
	GPtrArray *counters = sorted_counters(data);
	fprintf(fp,
		"<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
		"<title>DTK Sysprof report</title><style>"
		"body{font:13px system-ui,sans-serif;margin:24px;color:#222}"
		"h1{font-size:20px}h2{font-size:16px;margin-top:24px}"
		"table{border-collapse:collapse;width:100%%;margin-top:8px}"
		"th,td{border:1px solid #ccc;padding:3px 6px;text-align:right;white-space:nowrap}"
		"th{background:#eee}td.l,th.l{text-align:left}td.m{font-family:monospace;text-align:left}"
		".num{color:#555}</style></head><body>\n");
	fprintf(fp, "<h1>DTK Sysprof report</h1>\n");
	fprintf(fp, "<p class=\"num\">duration %.2f ms &middot; %" G_GUINT64_FORMAT
		" marks (%" G_GUINT64_FORMAT " spans) &middot; %" G_GUINT64_FORMAT
		" samples &middot; %" G_GUINT64_FORMAT " counter sets &middot; %u frames</p>\n",
		(double)(data->end_time - data->start_time) / 1e6, data->total_marks,
		data->total_spans, data->total_samples, data->total_counter_sets,
		data->frames->len);
	fprintf(fp, "<h2>Marks and spans</h2><table><tr><th class=\"l\">Group</th>"
		"<th class=\"l\">Mark</th><th>Count</th><th>Spans</th><th>Total &micro;s</th>"
		"<th>Avg &micro;s</th><th>Min &micro;s</th><th>Max &micro;s</th></tr>\n");
	guint printed = 0;
	for (guint i = 0; i < stats->len; i++) {
		MarkStat *s = g_ptr_array_index(stats, i);
		if (!mark_matches(opt, s->group, s->name))
			continue;
		if (opt->limit_set && printed >= opt->limit)
			break;
		fprintf(fp, "<tr><td class=\"l\">");
		html_escape(fp, s->group);
		fprintf(fp, "</td><td class=\"l\">");
		html_escape(fp, s->name);
		double avg = s->spans ? (double)s->total_ns / (double)s->spans / 1000.0 : 0.0;
		fprintf(fp, "</td><td>%" G_GUINT64_FORMAT "</td><td>%" G_GUINT64_FORMAT
			"</td><td>%.1f</td><td>%.2f</td><td>%.2f</td><td>%.2f</td></tr>\n",
			s->count, s->spans, (double)s->total_ns / 1000.0, avg,
			s->spans ? (double)s->min_ns / 1000.0 : 0.0,
			(double)s->max_ns / 1000.0);
		printed++;
	}
	fprintf(fp, "</table><h2>Counters</h2><table><tr><th class=\"l\">Category</th>"
		"<th class=\"l\">Counter</th><th>Sets</th><th>Last</th><th>Min</th>"
		"<th>Max</th><th class=\"l\">Description</th></tr>\n");
	printed = 0;
	for (guint i = 0; i < counters->len; i++) {
		CounterStat *c = g_ptr_array_index(counters, i);
		if (opt->group_filter && g_ascii_strcasecmp(opt->group_filter, c->category) != 0)
			continue;
		if (opt->name_filter && !strstr(c->name, opt->name_filter))
			continue;
		if (opt->limit_set && printed >= opt->limit)
			break;
		fprintf(fp, "<tr><td class=\"l\">");
		html_escape(fp, c->category);
		fprintf(fp, "</td><td class=\"l\">");
		html_escape(fp, c->name);
		fprintf(fp, "</td><td>%" G_GUINT64_FORMAT "</td><td>%" G_GINT64_FORMAT
			"</td><td>%" G_GINT64_FORMAT "</td><td>%" G_GINT64_FORMAT
			"</td><td class=\"l\">", c->sets, c->value, c->seen ? c->min : 0,
			c->seen ? c->max : 0);
		html_escape(fp, c->description);
		fprintf(fp, "</td></tr>\n");
		printed++;
	}
	fprintf(fp, "</table><h2>Frames</h2><table><tr><th>Frame</th><th>Time &micro;s</th>"
		"<th>Phases</th><th>Clock &micro;s</th><th>Layout &micro;s</th>"
		"<th>Paint &micro;s</th><th>Snapshot &micro;s</th><th>Render &micro;s</th>"
		"<th>Present &micro;s</th><th>Damage rects</th><th>Damage pixels</th>"
		"<th>Full</th></tr>\n");
	printed = 0;
	for (guint i = 0; i < data->frames->len; i++) {
		FrameRecord *fr = g_ptr_array_index(data->frames, i);
		gint64 clock_ns = 0;
		frame_phase_sum(fr, &clock_ns, NULL);
		if (opt->limit_set && printed >= opt->limit)
			break;
		fprintf(fp, "<tr><td>%" G_GINT64_FORMAT "</td><td>%" G_GINT64_FORMAT
			"</td><td>0x%" G_GINT64_MODIFIER "x</td><td>%.2f</td><td>%.2f</td>"
			"<td>%.2f</td><td>%.2f</td><td>%.2f</td><td>%.2f</td>"
			"<td>%" G_GUINT64_FORMAT "</td><td>%" G_GUINT64_FORMAT
			"</td><td>%" G_GINT64_FORMAT "</td></tr>\n",
			fr->frame, fr->time_us, fr->phases, (double)clock_ns / 1000.0,
			(double)fr->layout_ns / 1000.0, (double)fr->paint_ns / 1000.0,
			(double)fr->snapshot_ns / 1000.0, (double)fr->render_ns / 1000.0,
			(double)fr->present_ns / 1000.0, fr->damage_rects,
			fr->damage_pixels, fr->damage_full);
		printed++;
	}
	fprintf(fp, "</table></body></html>\n");
	fclose(fp);
	g_ptr_array_free(stats, TRUE);
	g_ptr_array_free(counters, TRUE);
	return TRUE;
}

static void print_summary(CaptureData *data, const Options *opt, FILE *fp)
{
	fprintf(fp, "Capture summary\n");
	fprintf(fp, "  duration: %.3f ms\n", (double)(data->end_time - data->start_time) / 1e6);
	fprintf(fp, "  marks: %" G_GUINT64_FORMAT " (spans %" G_GUINT64_FORMAT
		"), samples: %" G_GUINT64_FORMAT ", counter defs: %" G_GUINT64_FORMAT
		", counter sets: %" G_GUINT64_FORMAT ", frames: %u\n",
		data->total_marks, data->total_spans, data->total_samples,
		data->total_counter_defs, data->total_counter_sets, data->frames->len);
	Options top = *opt;
	if (!top.limit_set)
		top.limit = 20;
	fprintf(fp, "\nTop marks/spans (by total duration)\n");
	print_marks_text(data, &top, fp);
	fprintf(fp, "\nCounters\n");
	print_counters_text(data, &top, fp);
	if (data->frames->len) {
		fprintf(fp, "\nFrames\n");
		print_frames_text(data, &top, fp);
	}
}

static gboolean merge_captures(const Options *opt, gboolean force)
{
	if (opt->n_files < 1) {
		fprintf(stderr, "dtk-sysprof: --merge needs at least one input capture\n");
		return FALSE;
	}
	if (!force && access(opt->merge_out, F_OK) == 0) {
		fprintf(stderr, "dtk-sysprof: '%s' exists (use --force to overwrite)\n",
			opt->merge_out);
		return FALSE;
	}
	SysprofCaptureWriter *writer = sysprof_capture_writer_new(opt->merge_out, 0);
	if (!writer) {
		fprintf(stderr, "dtk-sysprof: cannot create '%s': %s\n", opt->merge_out,
			g_strerror(errno));
		return FALSE;
	}
	gboolean ok = TRUE;
	for (int i = 0; i < opt->n_files; i++) {
		SysprofCaptureReader *reader = sysprof_capture_reader_new(opt->files[i]);
		if (!reader) {
			fprintf(stderr, "dtk-sysprof: cannot open '%s': %s\n",
				opt->files[i], g_strerror(errno));
			ok = FALSE;
			break;
		}
		if (!sysprof_capture_writer_cat(writer, reader)) {
			fprintf(stderr, "dtk-sysprof: failed to merge '%s'\n",
				opt->files[i]);
			ok = FALSE;
		}
		sysprof_capture_reader_unref(reader);
		if (!ok)
			break;
	}
	if (ok)
		sysprof_capture_writer_flush(writer);
	sysprof_capture_writer_unref(writer);
	return ok;
}

static int record_command(Options *opt, gboolean force)
{
	const char *out = opt->merge_out;
	if (!out || opt->n_cmd == 0) {
		fprintf(stderr, "dtk-sysprof: record needs OUT.syscap and -- COMMAND\n");
		return 2;
	}
	if (!force && access(out, F_OK) == 0) {
		fprintf(stderr, "dtk-sysprof: '%s' exists (use --force to overwrite)\n", out);
		return 1;
	}
	unlink(out);
	fflush(NULL);
	pid_t pid = fork();
	if (pid < 0) {
		fprintf(stderr, "dtk-sysprof: fork failed: %s\n", g_strerror(errno));
		return 1;
	}
	if (pid == 0) {
		setenv("DTK_SYSPROF_CAPTURE", out, 1);
		unsetenv("DTK_SYSPROF");
		execvp(opt->cmd_argv[0], opt->cmd_argv);
		fprintf(stderr, "dtk-sysprof: cannot execute '%s': %s\n",
			opt->cmd_argv[0], g_strerror(errno));
		_exit(127);
	}
	int status = 0;
	while (waitpid(pid, &status, 0) < 0) {
		if (errno != EINTR) {
			fprintf(stderr, "dtk-sysprof: waitpid failed: %s\n", g_strerror(errno));
			return 1;
		}
	}
	if (access(out, R_OK) == 0) {
		struct stat st;
		if (stat(out, &st) == 0)
			fprintf(stderr, "dtk-sysprof: wrote %s (%" G_GINT64_FORMAT " bytes)\n",
				out, (gint64)st.st_size);
	} else {
		fprintf(stderr, "dtk-sysprof: no capture written by command (is it built with -Dsysprof=enabled?)\n");
	}
	if (WIFEXITED(status))
		return WEXITSTATUS(status);
	if (WIFSIGNALED(status))
		return 128 + WTERMSIG(status);
	return 1;
}

static int parse_record_args(int argc, char **argv)
{
	Options opt = { .mode = MODE_RECORD };
	gboolean force = FALSE;
	const char *out = NULL;
	int i = 2;

	for (; i < argc; i++) {
		if (strcmp(argv[i], "--") == 0)
			break;
		if (strcmp(argv[i], "--force") == 0) {
			force = TRUE;
		} else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
			usage(stdout);
			return 0;
		} else if (strcmp(argv[i], "--") != 0 && argv[i][0] == '-' && argv[i][1]) {
			fprintf(stderr, "dtk-sysprof: unknown record option '%s'\n", argv[i]);
			return 2;
		} else if (!out) {
			out = argv[i];
		} else {
			fprintf(stderr, "dtk-sysprof: unexpected record argument '%s'\n", argv[i]);
			return 2;
		}
	}
	if (!out || i + 1 >= argc) {
		fprintf(stderr, "dtk-sysprof: record needs OUT.syscap -- COMMAND\n");
		return 2;
	}
	opt.merge_out = (char *)out;
	opt.cmd_argv = &argv[i + 1];
	opt.n_cmd = argc - i - 1;
	return record_command(&opt, force);
}

int main(int argc, char **argv)
{
	Options opt = { .mode = MODE_SUMMARY };
	gboolean force = FALSE;
	gboolean end_opts = FALSE;

	if (argc > 1 && strcmp(argv[1], "record") == 0)
		return parse_record_args(argc, argv);

	for (int i = 1; i < argc; i++) {
		const char *a = argv[i];
		if (!end_opts && strcmp(a, "--") == 0) {
			end_opts = TRUE;
			continue;
		}
		if (!end_opts && (strcmp(a, "-h") == 0 || strcmp(a, "--help") == 0)) {
			usage(stdout);
			return 0;
		} else if (!end_opts && strcmp(a, "--summary") == 0) {
			opt.mode = MODE_SUMMARY;
		} else if (!end_opts && strcmp(a, "--marks") == 0) {
			opt.mode = MODE_MARKS;
		} else if (!end_opts && strcmp(a, "--counters") == 0) {
			opt.mode = MODE_COUNTERS;
		} else if (!end_opts && strcmp(a, "--frames") == 0) {
			opt.mode = MODE_FRAMES;
		} else if (!end_opts && strcmp(a, "--timeline") == 0) {
			opt.mode = MODE_TIMELINE;
		} else if (!end_opts && strcmp(a, "--json") == 0) {
			opt.mode = MODE_JSON;
		} else if (!end_opts && strcmp(a, "--html") == 0) {
			opt.mode = MODE_HTML;
			if (i + 1 < argc && argv[i + 1][0] != '-')
				opt.html_path = argv[++i];
		} else if (!end_opts && strcmp(a, "--merge") == 0) {
			opt.mode = MODE_MERGE;
			if (i + 1 < argc && argv[i + 1][0] != '-')
				opt.merge_out = argv[++i];
		} else if (!end_opts && strcmp(a, "--group") == 0 && i + 1 < argc) {
			opt.group_filter = argv[++i];
		} else if (!end_opts && strcmp(a, "--name") == 0 && i + 1 < argc) {
			opt.name_filter = argv[++i];
		} else if (!end_opts && strcmp(a, "--limit") == 0 && i + 1 < argc) {
			opt.limit = g_ascii_strtoull(argv[++i], NULL, 10);
			opt.limit_set = TRUE;
		} else if (!end_opts && strcmp(a, "--force") == 0) {
			force = TRUE;
		} else if (!end_opts && strcmp(a, "--") != 0 && a[0] == '-' && a[1]) {
			fprintf(stderr, "dtk-sysprof: unknown option '%s'\n", a);
			usage(stderr);
			return 2;
		} else if (opt.mode == MODE_MERGE && !opt.merge_out) {
			opt.merge_out = argv[i];
		} else if (opt.mode == MODE_HTML && !opt.html_path) {
			opt.html_path = argv[i];
		} else {
			opt.files = g_renew(char *, opt.files, opt.n_files + 1);
			opt.files[opt.n_files++] = argv[i];
		}
	}

	if (opt.mode == MODE_MERGE) {
		gboolean ok = merge_captures(&opt, force);
		g_free(opt.files);
		return ok ? 0 : 1;
	}
	if (opt.n_files < 1) {
		usage(stderr);
		g_free(opt.files);
		return 2;
	}
	if (opt.mode == MODE_HTML && !opt.html_path) {
		fprintf(stderr, "dtk-sysprof: --html needs an output file\n");
		g_free(opt.files);
		return 2;
	}
	CaptureData *data = capture_data_new(opt.mode == MODE_TIMELINE);
	gboolean ok = TRUE;
	for (int i = 0; i < opt.n_files; i++) {
		if (!parse_capture(opt.files[i], data)) {
			ok = FALSE;
			break;
		}
	}
	if (ok) {
		switch (opt.mode) {
		case MODE_SUMMARY: print_summary(data, &opt, stdout); break;
		case MODE_MARKS: print_marks_text(data, &opt, stdout); break;
		case MODE_COUNTERS: print_counters_text(data, &opt, stdout); break;
		case MODE_FRAMES: print_frames_text(data, &opt, stdout); break;
		case MODE_TIMELINE: print_timeline_text(data, &opt, stdout); break;
		case MODE_JSON: print_json(stdout, data, &opt); break;
		case MODE_HTML:
			ok = write_html(opt.html_path, data, &opt);
			if (ok)
				fprintf(stderr, "dtk-sysprof: wrote %s\n", opt.html_path);
			break;
		default: break;
		}
	}
	capture_data_free(data);
	g_free(opt.files);
	return ok ? 0 : 1;
}
