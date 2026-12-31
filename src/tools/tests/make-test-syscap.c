/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Writes a small deterministic .syscap for dtk-sysprof tool tests. */
#include <sysprof-capture.h>

#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
	if (argc != 2) {
		fprintf(stderr, "usage: %s OUT.syscap\n", argv[0]);
		return 2;
	}
	sysprof_clock_init();
	SysprofCaptureWriter *writer = sysprof_capture_writer_new(argv[1], 0);
	if (!writer) {
		fprintf(stderr, "make-test-syscap: cannot create %s\n", argv[1]);
		return 1;
	}
	int64_t now = sysprof_clock_get_current_time();
	unsigned int id = sysprof_capture_writer_request_counter(writer, 1);
	SysprofCaptureCounter counter;
	memset(&counter, 0, sizeof(counter));
	snprintf(counter.category, sizeof(counter.category), "Test");
	snprintf(counter.name, sizeof(counter.name), "synthetic_counter");
	snprintf(counter.description, sizeof(counter.description), "synthetic counter");
	counter.id = id & 0xffffffu;
	counter.type = SYSPROF_CAPTURE_COUNTER_INT64;
	counter.value.v64 = 5;
	sysprof_capture_writer_define_counters(writer, now, 0, 1234, &counter, 1);

	SysprofCaptureCounterValue val;
	val.v64 = 7;
	uint32_t cid = id;
	sysprof_capture_writer_set_counters(writer, now + 1000, 0, 1234, &cid, &val, 1);
	sysprof_capture_writer_add_mark(writer, now + 2000, 0, 1234, 1500000,
					"DTKTest", "synthetic.span", "hello span");
	sysprof_capture_writer_add_mark(writer, now + 3000, 0, 1234, 0,
					"DTKTest", "synthetic.point", "hello point");
	sysprof_capture_writer_flush(writer);
	sysprof_capture_writer_unref(writer);
	return 0;
}
