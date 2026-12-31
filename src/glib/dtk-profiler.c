/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Internal Sysprof capture backend for DTK.
 *
 * Uses only the BSD-2-Clause-Patent sysprof-capture-4 static library (never
 * the GPL sysprof application libraries).  The writer is created lazily on
 * the first mark when the environment asks for profiling:
 *
 *   SYSPROF_TRACE_FD       set by `sysprof-cli --use-trace-fd`
 *   DTK_SYSPROF_CAPTURE    standalone capture file path (DTK extension)
 *
 * DTK_SYSPROF=0 forces the profiler off; DTK_SYSPROF=1 forces the active
 * path (with a writer only if one of the capture targets above is set).
 * Timestamps and durations use the monotonic sysprof clock (nanoseconds).
 */
#include "dtk-profiler.h"

#include <pthread.h>
#include <sched.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sysprof-capture.h>

DTK_PUBLIC int dtk_profiler_state = -1;

static pthread_once_t profiler_once = PTHREAD_ONCE_INIT;
static pthread_mutex_t profiler_lock = PTHREAD_MUTEX_INITIALIZER;
static SysprofCaptureWriter *profiler_writer;
static int profiler_pid;

#define DTK_PROFILER_MAX_COUNTERS 64

typedef struct {
	unsigned int id;
	int64_t value;
} DtkProfilerCounterSlot;

static DtkProfilerCounterSlot profiler_counters[DTK_PROFILER_MAX_COUNTERS];

static void profiler_init(void)
{
	const char *force = getenv("DTK_SYSPROF");
	const char *capture = getenv("DTK_SYSPROF_CAPTURE");
	const char *trace_fd = getenv("SYSPROF_TRACE_FD");
	int active = 0;

	sysprof_clock_init();

	if (force && strcmp(force, "0") == 0)
		goto done;

	if (capture && !*capture)
		capture = NULL;
	if (trace_fd && !*trace_fd)
		trace_fd = NULL;

	if (capture) {
		profiler_writer = sysprof_capture_writer_new(capture, 0);
	} else if (trace_fd) {
		profiler_writer = sysprof_capture_writer_new_from_env(0);
	}

	if (profiler_writer) {
		profiler_pid = (int)getpid();
		active = 1;
	} else if (force && strcmp(force, "1") == 0) {
		/* Exercise the active code path without a destination. */
		profiler_pid = (int)getpid();
		active = 1;
	}

done:
	__atomic_store_n(&dtk_profiler_state, active ? 1 : 0, __ATOMIC_RELEASE);
}

int dtk_profiler_is_active(void)
{
	int state = __atomic_load_n(&dtk_profiler_state, __ATOMIC_ACQUIRE);

	if (state < 0) {
		pthread_once(&profiler_once, profiler_init);
		state = __atomic_load_n(&dtk_profiler_state, __ATOMIC_ACQUIRE);
	}
	return state == 1;
}

static int profiler_cpu(void)
{
	int cpu = sched_getcpu();

	return cpu < 0 ? 0 : cpu;
}

static void profiler_emit(int64_t time_ns, int64_t duration_ns, const char *group,
			  const char *mark, const char *message)
{
	SysprofCaptureWriter *writer;
	uint64_t duration;

	if (!dtk_profiler_is_active() || !group || !mark)
		return;

	duration = duration_ns > 0 ? (uint64_t)duration_ns : 0;
	pthread_mutex_lock(&profiler_lock);
	writer = profiler_writer;
	if (writer) {
		if (!message)
			message = "";
		sysprof_capture_writer_add_mark(writer, time_ns, profiler_cpu(),
						profiler_pid, duration, group, mark,
						message);
	}
	pthread_mutex_unlock(&profiler_lock);
}

void dtk_profiler_scope_begin(DtkProfilerScope *scope, const char *group, const char *mark,
			      const char *message)
{
	if (!scope)
		return;
	scope->active = 0;
	if (!dtk_profiler_is_active())
		return;
	scope->begin_ns = sysprof_clock_get_current_time();
	scope->group = group;
	scope->mark = mark;
	scope->message = message;
	scope->message_buf[0] = '\0';
	scope->active = 1;
}

void dtk_profiler_scope_beginf(DtkProfilerScope *scope, const char *group, const char *mark,
			       const char *message_format, ...)
{
	va_list args;

	if (!scope)
		return;
	scope->active = 0;
	if (!dtk_profiler_is_active())
		return;
	scope->begin_ns = sysprof_clock_get_current_time();
	scope->group = group;
	scope->mark = mark;
	if (message_format) {
		va_start(args, message_format);
		vsnprintf(scope->message_buf, sizeof(scope->message_buf), message_format,
			  args);
		va_end(args);
		scope->message = scope->message_buf;
	} else {
		scope->message_buf[0] = '\0';
		scope->message = message_format;
	}
	scope->active = 1;
}

void dtk_profiler_scope_end(DtkProfilerScope *scope)
{
	int64_t now_ns;
	int64_t duration_ns;

	if (!scope || !scope->active)
		return;
	scope->active = 0;
	now_ns = sysprof_clock_get_current_time();
	duration_ns = now_ns > scope->begin_ns ? now_ns - scope->begin_ns : 0;
	profiler_emit(scope->begin_ns, duration_ns, scope->group, scope->mark,
		      scope->message);
}

void dtk_profiler_scope_cleanup(DtkProfilerScope *scope)
{
	if (scope && scope->active)
		dtk_profiler_scope_end(scope);
}

void dtk_profiler_mark(const char *group, const char *mark, const char *message)
{
	if (!dtk_profiler_is_active())
		return;
	profiler_emit(sysprof_clock_get_current_time(), 0, group, mark, message);
}

void dtk_profiler_markf(const char *group, const char *mark, const char *message_format, ...)
{
	char buf[128];
	va_list args;
	int64_t now_ns;

	if (!dtk_profiler_is_active())
		return;
	if (message_format) {
		va_start(args, message_format);
		vsnprintf(buf, sizeof(buf), message_format, args);
		va_end(args);
	} else {
		buf[0] = '\0';
	}
	now_ns = sysprof_clock_get_current_time();
	profiler_emit(now_ns, 0, group, mark, buf);
}

void dtk_profiler_mark_duration(const char *group, const char *mark,
				int64_t duration_ns, const char *message)
{
	int64_t now_ns;
	int64_t duration;

	if (!dtk_profiler_is_active())
		return;
	now_ns = sysprof_clock_get_current_time();
	duration = duration_ns > 0 ? duration_ns : 0;
	profiler_emit(now_ns - duration, duration, group, mark, message);
}

void dtk_profiler_mark_durationf(const char *group, const char *mark,
				 int64_t duration_ns, const char *message_format, ...)
{
	char buf[160];
	va_list args;
	int64_t now_ns;
	int64_t duration;

	if (!dtk_profiler_is_active())
		return;
	if (message_format) {
		va_start(args, message_format);
		vsnprintf(buf, sizeof(buf), message_format, args);
		va_end(args);
	} else {
		buf[0] = '\0';
	}
	now_ns = sysprof_clock_get_current_time();
	duration = duration_ns > 0 ? duration_ns : 0;
	profiler_emit(now_ns - duration, duration, group, mark, buf);
}

static void copy_field(char *dst, size_t size, const char *src)
{
	size_t len;

	if (!size)
		return;
	if (!src)
		src = "";
	len = strnlen(src, size - 1);
	memcpy(dst, src, len);
	dst[len] = '\0';
}

unsigned int dtk_profiler_counter_define(const char *category, const char *name,
					 const char *description)
{
	SysprofCaptureCounter counter;
	DtkProfilerCounterSlot *slot = NULL;
	unsigned int id;
	unsigned int i;

	if (!dtk_profiler_is_active() || !category || !name)
		return 0;

	pthread_mutex_lock(&profiler_lock);
	if (!profiler_writer) {
		pthread_mutex_unlock(&profiler_lock);
		return 0;
	}
	id = sysprof_capture_writer_request_counter(profiler_writer, 1);
	if (id == 0) {
		pthread_mutex_unlock(&profiler_lock);
		return 0;
	}
	for (i = 0; i < DTK_PROFILER_MAX_COUNTERS; i++) {
		if (profiler_counters[i].id == 0) {
			slot = &profiler_counters[i];
			break;
		}
	}
	if (!slot) {
		pthread_mutex_unlock(&profiler_lock);
		return 0;
	}
	slot->id = id;
	slot->value = 0;
	memset(&counter, 0, sizeof(counter));
	copy_field(counter.category, sizeof(counter.category), category);
	copy_field(counter.name, sizeof(counter.name), name);
	copy_field(counter.description, sizeof(counter.description), description);
	counter.id = id & 0xffffffu;
	counter.type = SYSPROF_CAPTURE_COUNTER_INT64;
	counter.value.v64 = 0;
	sysprof_capture_writer_define_counters(profiler_writer,
					       sysprof_clock_get_current_time(),
					       profiler_cpu(), profiler_pid, &counter, 1);
	pthread_mutex_unlock(&profiler_lock);
	return id;
}

unsigned int dtk_profiler_counter_ensure(unsigned int *slot, const char *category,
					 const char *name, const char *description)
{
	unsigned int id;
	unsigned int expected = 0;

	if (!slot)
		return 0;
	id = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
	if (id)
		return id;
	if (!dtk_profiler_is_active())
		return 0;
	id = dtk_profiler_counter_define(category, name, description);
	if (!id)
		return 0;
	if (!__atomic_compare_exchange_n(slot, &expected, id, 0,
					 __ATOMIC_RELEASE, __ATOMIC_RELAXED))
		id = expected;
	return __atomic_load_n(slot, __ATOMIC_ACQUIRE);
}

static void profiler_counter_update(unsigned int id, int64_t value, int add)
{
	DtkProfilerCounterSlot *slot = NULL;
	SysprofCaptureCounterValue counter_value;
	unsigned int counter_id;
	unsigned int i;

	if (id == 0 || !dtk_profiler_is_active())
		return;

	pthread_mutex_lock(&profiler_lock);
	if (!profiler_writer) {
		pthread_mutex_unlock(&profiler_lock);
		return;
	}
	for (i = 0; i < DTK_PROFILER_MAX_COUNTERS; i++) {
		if (profiler_counters[i].id == id) {
			slot = &profiler_counters[i];
			break;
		}
	}
	if (!slot) {
		pthread_mutex_unlock(&profiler_lock);
		return;
	}
	if (add)
		slot->value += value;
	else
		slot->value = value;
	counter_value.v64 = slot->value;
	counter_id = slot->id;
	sysprof_capture_writer_set_counters(profiler_writer,
					    sysprof_clock_get_current_time(),
					    profiler_cpu(), profiler_pid, &counter_id,
					    &counter_value, 1);
	pthread_mutex_unlock(&profiler_lock);
}

void dtk_profiler_counter_add(unsigned int id, int64_t delta)
{
	profiler_counter_update(id, delta, 1);
}

void dtk_profiler_counter_set(unsigned int id, int64_t value)
{
	profiler_counter_update(id, value, 0);
}

__attribute__((destructor)) static void dtk_profiler_shutdown(void)
{
	if (__atomic_load_n(&dtk_profiler_state, __ATOMIC_ACQUIRE) != 1)
		return;
	pthread_mutex_lock(&profiler_lock);
	if (profiler_writer) {
		sysprof_capture_writer_flush(profiler_writer);
		sysprof_capture_writer_unref(profiler_writer);
		profiler_writer = NULL;
	}
	pthread_mutex_unlock(&profiler_lock);
	__atomic_store_n(&dtk_profiler_state, 0, __ATOMIC_RELEASE);
}
