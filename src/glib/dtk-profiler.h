/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Internal Sysprof capture wrapper for DTK.
 *
 * This header is private and is not installed.  When DTK is built without
 * -Dsysprof=enabled|auto (default: disabled), every macro is a no-op and no
 * profiler symbols, strings or dependencies are emitted.  When built with
 * sysprof-capture-4, marks and spans are only emitted while the profiler is
 * active (SYSPROF_TRACE_FD from `sysprof-cli --use-trace-fd` or
 * DTK_SYSPROF_CAPTURE=/path.syscap).  DTK_SYSPROF=0/1 overrides the runtime
 * check.  The single capture writer lives in libglib; the cross-library
 * entry points below use default visibility with a private dtk_profiler_
 * prefix so libgio/libgdk/libgsk/libgtk can emit marks without duplicating
 * the writer, while the sysprof-capture archive symbols stay hidden.
 */
#ifndef DTK_PROFILER_H
#define DTK_PROFILER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef DTK_PUBLIC
#define DTK_PUBLIC __attribute__((__visibility__("default")))
#endif

#ifdef DTK_ENABLE_SYSPROF

typedef struct DtkProfilerScope {
	int64_t begin_ns;
	const char *group;
	const char *mark;
	const char *message;
	char message_buf[96];
	int active;
} DtkProfilerScope;

/* -1 = not initialized yet, 0 = inactive, 1 = active. */
extern DTK_PUBLIC int dtk_profiler_state;

DTK_PUBLIC int dtk_profiler_is_active(void);
DTK_PUBLIC void dtk_profiler_scope_begin(DtkProfilerScope *scope, const char *group,
					 const char *mark, const char *message);
DTK_PUBLIC void dtk_profiler_scope_beginf(DtkProfilerScope *scope, const char *group,
					  const char *mark, const char *message_format, ...)
	__attribute__((__format__(__printf__, 4, 5)));
DTK_PUBLIC void dtk_profiler_scope_end(DtkProfilerScope *scope);
DTK_PUBLIC void dtk_profiler_scope_cleanup(DtkProfilerScope *scope);
DTK_PUBLIC void dtk_profiler_mark(const char *group, const char *mark, const char *message);
DTK_PUBLIC void dtk_profiler_markf(const char *group, const char *mark,
				   const char *message_format, ...)
	__attribute__((__format__(__printf__, 3, 4)));
DTK_PUBLIC void dtk_profiler_mark_duration(const char *group, const char *mark,
					   int64_t duration_ns, const char *message);
DTK_PUBLIC void dtk_profiler_mark_durationf(const char *group, const char *mark,
					    int64_t duration_ns,
					    const char *message_format, ...)
	__attribute__((__format__(__printf__, 4, 5)));
DTK_PUBLIC unsigned int dtk_profiler_counter_define(const char *category, const char *name,
						    const char *description);
DTK_PUBLIC unsigned int dtk_profiler_counter_ensure(unsigned int *slot,
						    const char *category, const char *name,
						    const char *description);
DTK_PUBLIC void dtk_profiler_counter_add(unsigned int id, int64_t delta);
DTK_PUBLIC void dtk_profiler_counter_set(unsigned int id, int64_t value);

static inline int dtk_profiler_is_active_fast(void)
{
	int state = __atomic_load_n(&dtk_profiler_state, __ATOMIC_RELAXED);
	if (state == 1)
		return 1;
	if (state == 0)
		return 0;
	return dtk_profiler_is_active();
}
#define DTK_PROFILER_IS_ACTIVE() dtk_profiler_is_active_fast()

#define DTK_PROFILER_CAT_(a, b) a##b
#define DTK_PROFILER_CAT(a, b) DTK_PROFILER_CAT_(a, b)

#define DTK_PROFILER_SCOPE_DECL(scope) DtkProfilerScope scope
#define DTK_PROFILER_SCOPE_BEGIN(scope, group_, mark_, message_) \
	do { \
		if (DTK_PROFILER_IS_ACTIVE()) \
			dtk_profiler_scope_begin(&(scope), group_, mark_, message_); \
	} while (0)
#define DTK_PROFILER_SCOPE_BEGINF(scope, group_, mark_, ...) \
	do { \
		if (DTK_PROFILER_IS_ACTIVE()) \
			dtk_profiler_scope_beginf(&(scope), group_, mark_, __VA_ARGS__); \
	} while (0)
#define DTK_PROFILER_SCOPE_END(scope) \
	do { \
		if (DTK_PROFILER_IS_ACTIVE()) \
			dtk_profiler_scope_end(&(scope)); \
	} while (0)

#define DTK_PROFILER_SCOPE_IMPL(group_, mark_, message_, var) \
	DtkProfilerScope var \
		__attribute__((cleanup(dtk_profiler_scope_cleanup), unused)) = { 0 }; \
	DTK_PROFILER_SCOPE_BEGIN(var, group_, mark_, message_)
#define DTK_PROFILER_SCOPE(group_, mark_, message_) \
	DTK_PROFILER_SCOPE_IMPL(group_, mark_, message_, \
				DTK_PROFILER_CAT(dtk_profiler_scope_, __LINE__))

#define DTK_PROFILER_MARK(group_, mark_, message_) \
	do { \
		if (DTK_PROFILER_IS_ACTIVE()) \
			dtk_profiler_mark(group_, mark_, message_); \
	} while (0)
#define DTK_PROFILER_MARKF(group_, mark_, ...) \
	do { \
		if (DTK_PROFILER_IS_ACTIVE()) \
			dtk_profiler_markf(group_, mark_, __VA_ARGS__); \
	} while (0)

#define DTK_PROFILER_COUNTER_DECL(name) static unsigned int name
#define DTK_PROFILER_COUNTER_ENSURE(name, category_, counter_name_, description_) \
	do { \
		if (DTK_PROFILER_IS_ACTIVE()) \
			(void)dtk_profiler_counter_ensure(&(name), category_, \
							  counter_name_, description_); \
	} while (0)
#define DTK_PROFILER_COUNTER_ADD(name, delta_) \
	do { \
		unsigned int dtk_profiler_counter_id_ = \
			__atomic_load_n(&(name), __ATOMIC_ACQUIRE); \
		if (dtk_profiler_counter_id_ && DTK_PROFILER_IS_ACTIVE()) \
			dtk_profiler_counter_add(dtk_profiler_counter_id_, (delta_)); \
	} while (0)
#define DTK_PROFILER_COUNTER_SET(name, value_) \
	do { \
		unsigned int dtk_profiler_counter_id_ = \
			__atomic_load_n(&(name), __ATOMIC_ACQUIRE); \
		if (dtk_profiler_counter_id_ && DTK_PROFILER_IS_ACTIVE()) \
			dtk_profiler_counter_set(dtk_profiler_counter_id_, (value_)); \
	} while (0)

#else /* !DTK_ENABLE_SYSPROF */

#define DTK_PROFILER_IS_ACTIVE() (0)
#define DTK_PROFILER_SCOPE_DECL(scope) int scope __attribute__((unused))
#define DTK_PROFILER_SCOPE_BEGIN(scope, group_, mark_, message_) \
	do { } while (0)
#define DTK_PROFILER_SCOPE_BEGINF(scope, group_, mark_, ...) \
	do { } while (0)
#define DTK_PROFILER_SCOPE_END(scope) do { } while (0)
#define DTK_PROFILER_SCOPE(group_, mark_, message_) do { } while (0)
#define DTK_PROFILER_MARK(group_, mark_, message_) do { } while (0)
#define DTK_PROFILER_MARKF(group_, mark_, ...) do { } while (0)
#define DTK_PROFILER_COUNTER_DECL(name) /* nothing */
#define DTK_PROFILER_COUNTER_ENSURE(name, category_, counter_name_, description_) \
	do { } while (0)
#define DTK_PROFILER_COUNTER_ADD(name, delta_) do { } while (0)
#define DTK_PROFILER_COUNTER_SET(name, value_) do { } while (0)

#endif /* DTK_ENABLE_SYSPROF */

#ifdef __cplusplus
}
#endif

#endif /* DTK_PROFILER_H */
