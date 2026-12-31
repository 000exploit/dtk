/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Live integration test for the DTK Wayland transport.  Starts an isolated
 * headless sway compositor in a private XDG_RUNTIME_DIR, connects, creates an
 * xdg_toplevel, waits for configure, presents shm frames and waits for frame
 * callbacks and buffer releases.  Skips (exit 77) when sway is unavailable.
 */
#include "dtk-wayland.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		exit(1); \
	} \
} while (0)

typedef struct LiveState {
	DtwDisplay *display;
	DtwSurface *surface;
	bool configured;
	bool closed;
	bool want_paint;
	int configure_count;
	int presented;
	int frame_count;
	int release_count;
	int keymap_count;
	uint32_t keymap_size;
	int enter_outputs;
	int leave_outputs;
	int popup_configured;
	int popup_dones;
	int popup_repositioned;
	int preferred_scales;
	uint32_t preferred_scale;
	int source_sends;
	int source_send_ok;
	int selections;
	uint32_t width;
	uint32_t height;
	uint32_t last_states;
} LiveState;

static pid_t sway_pid = -1;
static char rt_dir[256];
static LiveState state;

static uint64_t now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static void cleanup_all(void)
{
	DIR *dir;
	struct dirent *de;

	if (sway_pid > 0) {
		int i, status;

		kill(sway_pid, SIGTERM);
		for (i = 0; i < 40; i++) {
			pid_t w = waitpid(sway_pid, &status, WNOHANG);

			if (w == sway_pid) {
				sway_pid = -1;
				break;
			}
			if (w < 0 && errno != EINTR)
				break;
			{
				struct timespec ts = { 0, 50000000 };

				nanosleep(&ts, NULL);
			}
		}
		if (sway_pid > 0) {
			kill(sway_pid, SIGKILL);
			waitpid(sway_pid, &status, 0);
			sway_pid = -1;
		}
	}
	if (rt_dir[0]) {
		dir = opendir(rt_dir);
		if (dir) {
			while ((de = readdir(dir)) != NULL) {
				char path[PATH_MAX];

				if (strcmp(de->d_name, ".") == 0 ||
				    strcmp(de->d_name, "..") == 0)
					continue;
				snprintf(path, sizeof(path), "%s/%s", rt_dir, de->d_name);
				unlink(path);
			}
			closedir(dir);
		}
		rmdir(rt_dir);
		rt_dir[0] = '\0';
	}
}

static int find_wayland_socket(const char *dir, char *name, size_t namelen)
{
	DIR *d = opendir(dir);
	struct dirent *de;
	int found = 0;

	if (!d)
		return -1;
	while ((de = readdir(d)) != NULL) {
		char path[PATH_MAX];
		struct stat st;

		if (strncmp(de->d_name, "wayland-", 8) != 0)
			continue;
		if (strstr(de->d_name, ".lock"))
			continue;
		snprintf(path, sizeof(path), "%s/%s", dir, de->d_name);
		if (stat(path, &st) == 0 && S_ISSOCK(st.st_mode)) {
			size_t len = strlen(de->d_name);

			if (len >= namelen)
				continue;
			memcpy(name, de->d_name, len + 1);
			found = 1;
			break;
		}
	}
	closedir(d);
	return found ? 0 : -1;
}

static int start_headless_sway(char *socket_name, size_t socket_len)
{
	char tmp[] = "/tmp/dtk-wayland-test-XXXXXX";
	uint64_t deadline;
	int i;

	if (mkdtemp(tmp) == NULL) {
		fprintf(stderr, "mkdtemp failed: %s\n", strerror(errno));
		return -1;
	}
	snprintf(rt_dir, sizeof(rt_dir), "%s", tmp);
	chmod(rt_dir, 0700);

	sway_pid = fork();
	if (sway_pid < 0) {
		fprintf(stderr, "fork failed: %s\n", strerror(errno));
		return -1;
	}
	if (sway_pid == 0) {
		int devnull;

		setenv("XDG_RUNTIME_DIR", rt_dir, 1);
		setenv("WLR_BACKENDS", "headless", 1);
		setenv("WLR_RENDERER", "pixman", 1);
		setenv("WLR_LIBINPUT_NO_DEVICES", "1", 1);
		unsetenv("WAYLAND_DISPLAY");
		unsetenv("WAYLAND_SOCKET");
		devnull = open("/dev/null", O_RDWR);
		if (devnull >= 0) {
			dup2(devnull, STDIN_FILENO);
			dup2(devnull, STDOUT_FILENO);
			dup2(devnull, STDERR_FILENO);
			if (devnull > STDERR_FILENO)
				close(devnull);
		}
		execlp("sway", "sway", "-c", "/dev/null", NULL);
		_exit(127);
	}

	deadline = now_ms() + 5000;
	while (now_ms() < deadline) {
		int status;
		pid_t w;

		if (find_wayland_socket(rt_dir, socket_name, socket_len) == 0)
			return 0;
		w = waitpid(sway_pid, &status, WNOHANG);
		if (w == sway_pid) {
			sway_pid = -1;
			if (WIFEXITED(status) && WEXITSTATUS(status) == 127) {
				printf("SKIP: sway compositor is not installed\n");
				return 1;
			}
			fprintf(stderr, "sway exited early (status 0x%x)\n", status);
			return -1;
		}
		for (i = 0; i < 50; i++) {
			struct timespec ts = { 0, 1000000 };

			nanosleep(&ts, NULL);
		}
	}
	fprintf(stderr, "timed out waiting for sway Wayland socket\n");
	return -1;
}

static int pump(DtwDisplay *display, int timeout_ms)
{
	bool want_out = false;
	int pr, nready;
	struct pollfd pfd;

	if (dtw_display_flush(display) < 0) {
		if (errno != EAGAIN)
			return -1;
		want_out = true;
	}
	pr = dtw_display_prepare_read(display);
	if (pr < 0)
		return -1;
	if (pr == 1)
		return dtw_display_dispatch_pending(display) < 0 ? -1 : 1;

	pfd.fd = dtw_display_get_fd(display);
	pfd.events = POLLIN | (want_out ? POLLOUT : 0);
	pfd.revents = 0;
	nready = poll(&pfd, 1, timeout_ms);
	if (nready < 0) {
		dtw_display_cancel_read(display);
		if (errno == EINTR)
			return 1;
		return -1;
	}
	if (nready == 0) {
		dtw_display_cancel_read(display);
		return 0;
	}
	if (pfd.revents & POLLIN) {
		int count;

		if (dtw_display_read_events(display) < 0) {
			/* read_events consumed the prepare_read token */
			return -1;
		}
		count = dtw_display_dispatch_pending(display);
		return count < 0 ? -1 : count;
	}
	dtw_display_cancel_read(display);
	if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
		return -1;
	return 1; /* writable or spurious wake: let the caller loop */
}

/* --- callbacks ---------------------------------------------------- */

static void on_configure(void *ud, DtwSurface *surface, uint32_t width,
			 uint32_t height, uint32_t states)
{
	LiveState *st = ud;

	st->configured = true;
	st->want_paint = true;
	st->configure_count++;
	st->width = width;
	st->height = height;
	st->last_states = states;
	printf("live: configure #%d %ux%u states=0x%x\n",
	       st->configure_count, width, height, states);
	(void)surface;
}

static void on_close(void *ud, DtwSurface *surface)
{
	LiveState *st = ud;

	st->closed = true;
	(void)surface;
}

static void on_frame(void *ud, DtwSurface *surface, uint32_t time_ms)
{
	LiveState *st = ud;

	st->frame_count++;
	st->want_paint = true;
	(void)surface;
	(void)time_ms;
}

static void on_release(void *ud, DtwSurface *surface)
{
	LiveState *st = ud;

	st->release_count++;
	st->want_paint = true;
	(void)surface;
}

static void on_enter(void *ud, DtwSurface *surface, DtwOutput *output)
{
	LiveState *st = ud;

	st->enter_outputs++;
	(void)surface;
	(void)output;
}

static void on_leave(void *ud, DtwSurface *surface, DtwOutput *output)
{
	LiveState *st = ud;

	st->leave_outputs++;
	(void)surface;
	(void)output;
}

static void on_keymap(void *ud, uint32_t format, int fd, uint32_t size)
{
	LiveState *st = ud;
	char header[4] = { 0, 0, 0, 0 };

	st->keymap_count++;
	st->keymap_size = size;
	/* The descriptor is owned by the library and closed after this call. */
	if (pread(fd, header, sizeof(header), 0) != (ssize_t)sizeof(header)) {
		/* only checking that the fd is readable */
	}
	(void)format;
}

static void on_popup_configure(void *ud, DtwSurface *surface, int32_t x, int32_t y,
			       uint32_t width, uint32_t height)
{
	LiveState *st = ud;

	st->popup_configured++;
	printf("live: popup configure #%d x=%d y=%d %ux%u\n", st->popup_configured, x, y,
	       width, height);
	(void)surface;
}

static void on_popup_done(void *ud, DtwSurface *surface)
{
	LiveState *st = ud;

	st->popup_dones++;
	(void)surface;
}

static void on_popup_repositioned(void *ud, DtwSurface *surface, uint32_t token)
{
	LiveState *st = ud;

	st->popup_repositioned++;
	(void)surface;
	(void)token;
}

static void on_preferred_scale(void *ud, DtwSurface *surface, uint32_t scale120)
{
	LiveState *st = ud;

	st->preferred_scales++;
	st->preferred_scale = scale120;
	(void)surface;
}

static void on_data_source_send(void *ud, uint32_t source_id, const char *mime_type, int fd)
{
	LiveState *st = ud;
	const char *payload = "live-clipboard";
	ssize_t n;

	(void)source_id;
	(void)mime_type;
	st->source_sends++;
	n = write(fd, payload, strlen(payload));
	if (n == (ssize_t)strlen(payload))
		st->source_send_ok++;
}

static void on_data_selection(void *ud, uint32_t offer_id)
{
	LiveState *st = ud;

	st->selections++;
	(void)offer_id;
}

static void fill_drawable(DtwDrawable *d, uint32_t frame)
{
	uint32_t x, y;

	for (y = 0; y < d->height; y++) {
		for (x = 0; x < d->width; x++) {
			uint32_t r = (x * 255u / d->width + frame * 17u) & 0xffu;
			uint32_t g = (y * 255u / d->height) & 0xffu;
			uint32_t b = ((x + y) * 255u / (d->width + d->height) + 64u) & 0xffu;
			uint32_t px = 0xff000000u | (r << 16) | (g << 8) | b;

			memcpy(d->data + (size_t)y * d->stride + (size_t)x * 4u, &px, 4);
		}
	}
}

int main(void)
{
	char socket_name[128];
	char errbuf[320];
	uint64_t deadline;
	int rc;

	atexit(cleanup_all);
	rc = start_headless_sway(socket_name, sizeof(socket_name));
	if (rc == 1)
		return 77; /* Meson skip */
	if (rc < 0) {
		cleanup_all();
		return 1;
	}
	printf("live: sway headless socket=%s in %s\n", socket_name, rt_dir);

	setenv("XDG_RUNTIME_DIR", rt_dir, 1);
	unsetenv("WAYLAND_DISPLAY");
	unsetenv("WAYLAND_SOCKET");

	memset(&state, 0, sizeof(state));
	deadline = now_ms() + 1500;
	for (;;) {
		state.display = dtw_display_connect(socket_name, errbuf, sizeof(errbuf));
		if (state.display)
			break;
		if (now_ms() >= deadline) {
			fprintf(stderr, "live: connect failed: %s\n", errbuf);
			cleanup_all();
			return 1;
		}
		{
			struct timespec ts = { 0, 50000000 };

			nanosleep(&ts, NULL);
		}
	}
	printf("live: connected socket=%s seat=%s caps=0x%x outputs=%zu\n",
	       dtw_display_get_socket_name(state.display),
	       dtw_display_get_seat_name(state.display) ?
	       dtw_display_get_seat_name(state.display) : "none",
	       dtw_display_get_seat_capabilities(state.display),
	       dtw_display_get_output_count(state.display));
	if (dtw_display_get_output_count(state.display) > 0) {
		DtwOutput *out = dtw_display_get_output(state.display, 0);

		printf("live: output 0: %dx%d scale=%d\n",
		       dtw_output_get_width(out), dtw_output_get_height(out),
		       dtw_output_get_scale(out));
		CHECK(dtw_output_get_width(out) > 0);
		CHECK(dtw_output_get_height(out) > 0);
		CHECK(dtw_output_get_scale(out) >= 1);
	}

	{
		DtwCallbacks cbs;
		DtwSurfaceConfig cfg;

		memset(&cbs, 0, sizeof(cbs));
		cbs.surface_configure = on_configure;
		cbs.surface_close = on_close;
		cbs.surface_frame = on_frame;
		cbs.surface_buffer_release = on_release;
		cbs.surface_enter = on_enter;
		cbs.surface_leave = on_leave;
		cbs.keyboard_keymap = on_keymap;
		cbs.popup_configure = on_popup_configure;
		cbs.popup_done = on_popup_done;
		cbs.popup_repositioned = on_popup_repositioned;
		cbs.surface_preferred_scale = on_preferred_scale;
		cbs.data_source_send = on_data_source_send;
		cbs.data_selection = on_data_selection;
		dtw_display_set_callbacks(state.display, &cbs, &state);

		memset(&cfg, 0, sizeof(cfg));
		cfg.title = "DTK Wayland Test";
		cfg.app_id = "org.dtk.Test";
		cfg.width = 320;
		cfg.height = 200;
		cfg.alpha = false;
		state.surface = dtw_surface_new(state.display, &cfg, errbuf, sizeof(errbuf));
		if (!state.surface) {
			fprintf(stderr, "live: surface_new failed: %s\n", errbuf);
			cleanup_all();
			return 1;
		}
	}

	/* Wait for the initial xdg_surface.configure. */
	deadline = now_ms() + 3000;
	while (!state.configured && !state.closed && now_ms() < deadline) {
		int left = (int)(deadline - now_ms());

		if (left > 50)
			left = 50;
		if (pump(state.display, left) < 0)
			break;
	}
	if (!state.configured) {
		fprintf(stderr, "live: no initial configure: %s\n",
			dtw_display_get_error_message(state.display) ?
			dtw_display_get_error_message(state.display) : "timeout");
		cleanup_all();
		return 1;
	}
	CHECK(dtw_surface_is_configured(state.surface));
	CHECK(state.configure_count >= 1);
	CHECK(dtw_surface_get_width(state.surface) > 0);
	CHECK(dtw_surface_get_height(state.surface) > 0);
	printf("live: configured size=%ux%u\n",
	       dtw_surface_get_width(state.surface), dtw_surface_get_height(state.surface));

	/* Present frames until we observed frame callbacks and releases. */
	deadline = now_ms() + 4000;
	while ((state.presented < 3 || state.frame_count < 2 ||
		state.release_count < 1) && now_ms() < deadline &&
	       !state.closed) {
		int left = (int)(deadline - now_ms());

		if (left > 20)
			left = 20;
		if (pump(state.display, left) < 0) {
			fprintf(stderr, "live: dispatch error: %s\n",
				dtw_display_get_error_message(state.display) ?
				dtw_display_get_error_message(state.display) : "unknown");
			cleanup_all();
			return 1;
		}
		if (state.configured && state.want_paint && state.presented < 3) {
			DtwDrawable *drawable = dtw_surface_begin_paint(state.surface);

			if (drawable) {
				DtwRect damage[2];
				int rv;

				fill_drawable(drawable, (uint32_t)state.presented);
				damage[0].x = 0;
				damage[0].y = 0;
				damage[0].width = (int32_t)drawable->width;
				damage[0].height = (int32_t)(drawable->height / 2 + 1);
				damage[1].x = 0;
				damage[1].y = (int32_t)(drawable->height / 2);
				damage[1].width = (int32_t)drawable->width;
				damage[1].height = (int32_t)(drawable->height - damage[1].y);
				if (state.presented == 0)
					rv = dtw_surface_present(state.surface, NULL, 0);
				else
					rv = dtw_surface_present(state.surface, damage, 2);
				CHECK(rv == 0);
				state.presented++;
				state.want_paint = false;
				printf("live: presented frame %d (%ux%u)\n",
				       state.presented, drawable->width, drawable->height);
			} else {
				CHECK(errno == EAGAIN);
			}
		}
	}

	printf("live: presented=%d configure=%d frame=%d release=%d keymap=%d "
	       "enter=%d leave=%d\n",
	       state.presented, state.configure_count, state.frame_count,
	       state.release_count, state.keymap_count,
	       state.enter_outputs, state.leave_outputs);
	if (state.presented < 3 || state.frame_count < 2 || state.release_count < 1) {
		fprintf(stderr, "live: incomplete frame exchange (presented=%d frame=%d release=%d)\n",
			state.presented, state.frame_count, state.release_count);
		cleanup_all();
		return 1;
	}

	/* Extended protocol coverage: viewporter/fractional scale, decoration,
	 * cursor, clipboard source, subsurfaces and popups. */
	printf("live: viewporter=%d fractional=%d decoration=%d data_device=%d\n",
	       dtw_display_has_viewporter(state.display),
	       dtw_display_has_fractional_scale(state.display),
	       dtw_surface_has_decoration_manager(state.display),
	       dtw_display_has_data_device(state.display));
	if (dtw_display_has_viewporter(state.display)) {
		dtw_surface_set_viewport_destination(state.surface,
						     (int32_t)dtw_surface_get_width(state.surface),
						     (int32_t)dtw_surface_get_height(state.surface));
		CHECK(dtw_display_roundtrip(state.display) == 0);
	}
	if (dtw_display_has_fractional_scale(state.display)) {
		uint64_t pdeadline = now_ms() + 500;

		while (state.preferred_scales == 0 && now_ms() < pdeadline) {
			if (pump(state.display, 20) < 0)
				break;
		}
		printf("live: preferred_scale=%u events=%d\n", state.preferred_scale,
		       state.preferred_scales);
		if (state.preferred_scales > 0)
			CHECK(state.preferred_scale >= 120);
	}
	if (dtw_surface_has_decoration_manager(state.display)) {
		dtw_surface_set_decorated(state.surface, false);
		CHECK(dtw_display_roundtrip(state.display) == 0);
		dtw_surface_set_decorated(state.surface, true);
		CHECK(dtw_display_roundtrip(state.display) == 0);
		printf("live: decorated=%d\n", dtw_surface_get_decorated(state.surface));
	}
	{
		uint32_t pixels[16 * 16];

		for (int i = 0; i < 16 * 16; i++)
			pixels[i] = 0xff112233u;
		DtwCursorImage cursor = {
			.width = 16,
			.height = 16,
			.hotspot_x = 1,
			.hotspot_y = 2,
			.pixels = (const uint8_t *)pixels,
		};

		CHECK(dtw_display_set_cursor(state.display, &cursor));
		CHECK(dtw_display_set_cursor(state.display, NULL));
		CHECK(dtw_display_roundtrip(state.display) == 0);
		DtwCursorImage bad = { .width = 0, .height = 0, .pixels = NULL };

		CHECK(!dtw_display_set_cursor(state.display, &bad));
	}
	if (dtw_display_has_data_device(state.display)) {
		uint32_t src = dtw_display_create_data_source(state.display);

		CHECK(src != 0);
		dtw_data_source_offer(state.display, src, "text/plain;utf8");
		CHECK(dtw_display_set_selection(state.display, src,
						dtw_display_get_last_serial(state.display)) == 0);
		CHECK(dtw_display_roundtrip(state.display) == 0);
		dtw_data_source_destroy(state.display, src);
		CHECK(dtw_display_roundtrip(state.display) == 0);
	}
	{
		/* Subsurface attached to the toplevel. */
		DtwSurface *sub = dtw_surface_new_subsurface(
			state.display, state.surface, 64, 48, true, errbuf, sizeof(errbuf));

		CHECK(sub != NULL);
		CHECK(dtw_surface_is_subsurface(sub));
		dtw_subsurface_set_position(sub, 4, 6);
		dtw_subsurface_set_desync(sub);
		DtwDrawable *sd = dtw_surface_begin_paint(sub);

		CHECK(sd != NULL);
		fill_drawable(sd, 1);
		CHECK(dtw_surface_present(sub, NULL, 0) == 0);
		CHECK(dtw_display_roundtrip(state.display) == 0);
		dtw_subsurface_set_sync(sub);
		dtw_subsurface_place_above(sub, state.surface);
		dtw_surface_destroy(sub);
		CHECK(dtw_display_roundtrip(state.display) == 0);
	}
	{
		/* xdg_popup attached to the toplevel. */
		DtwPopupConfig pcfg;

		dtw_popup_config_init(&pcfg, 80, 60);
		pcfg.anchor_x = 10;
		pcfg.anchor_y = 10;
		pcfg.anchor_width = 2;
		pcfg.anchor_height = 2;
		pcfg.anchor = DTW_POPUP_TOP_LEFT;
		pcfg.gravity = DTW_POPUP_BOTTOM_RIGHT;
		pcfg.constraint_adjustment = DTW_POPUP_CONSTRAINT_FLIP_X |
					     DTW_POPUP_CONSTRAINT_FLIP_Y |
					     DTW_POPUP_CONSTRAINT_SLIDE_X |
					     DTW_POPUP_CONSTRAINT_SLIDE_Y;
		DtwSurface *pop = dtw_surface_new_popup(state.display, state.surface, &pcfg,
							errbuf, sizeof(errbuf));

		CHECK(pop != NULL);
		CHECK(dtw_surface_is_popup(pop));
		uint64_t popdeadline = now_ms() + 3000;

		while (!dtw_surface_is_configured(pop) && now_ms() < popdeadline) {
			if (pump(state.display, 20) < 0)
				break;
		}
		printf("live: popup configured=%d events=%d\n",
		       dtw_surface_is_configured(pop), state.popup_configured);
		CHECK(dtw_surface_is_configured(pop));
		CHECK(state.popup_configured >= 1);
		DtwDrawable *pd = dtw_surface_begin_paint(pop);

		CHECK(pd != NULL);
		fill_drawable(pd, 2);
		CHECK(dtw_surface_present(pop, NULL, 0) == 0);
		CHECK(dtw_display_roundtrip(state.display) == 0);
		/* Reposition with a new positioner (xdg_popup v3). */
		DtwPopupConfig rcfg = pcfg;

		rcfg.offset_x = 12;
		rcfg.offset_y = 8;
		CHECK(dtw_popup_reposition(pop, &rcfg, 77) == 0);
		uint64_t rdeadline = now_ms() + 1500;

		while (state.popup_repositioned < 1 && now_ms() < rdeadline) {
			if (pump(state.display, 20) < 0)
				break;
		}
		printf("live: popup repositioned=%d pos=%d,%d\n",
		       state.popup_repositioned, dtw_surface_get_popup_x(pop),
		       dtw_surface_get_popup_y(pop));
		CHECK(dtw_display_roundtrip(state.display) == 0);
		dtw_surface_destroy(pop);
		CHECK(dtw_display_roundtrip(state.display) == 0);
	}

	/* Interactive move/resize requests must serialize safely.  A stale
	 * serial is allowed to be ignored by the compositor, but the request
	 * itself must be accepted by the transport without breaking the
	 * connection. */
	CHECK(!dtw_surface_move(state.surface, 0));
	CHECK(!dtw_surface_resize(state.surface, 0, DTW_RESIZE_EDGE_BOTTOM_RIGHT));
	CHECK(!dtw_surface_resize(state.surface, 0x5eed1234u, DTW_RESIZE_EDGE_NONE));
	CHECK(dtw_surface_move(state.surface, 0x5eed1234u));
	CHECK(dtw_surface_resize(state.surface, 0x5eed1234u, DTW_RESIZE_EDGE_BOTTOM_RIGHT));
	CHECK(dtw_display_roundtrip(state.display) == 0);

	/* Exercise title update and clean teardown before disconnect. */
	dtw_surface_set_title(state.surface, "DTK Wayland Test (updated)");
	CHECK(dtw_display_roundtrip(state.display) == 0);
	dtw_surface_destroy(state.surface);
	state.surface = NULL;
	rc = dtw_display_roundtrip(state.display);
	if (rc < 0) {
		fprintf(stderr, "live: teardown roundtrip failed: %s\n",
			dtw_display_get_error_message(state.display) ?
			dtw_display_get_error_message(state.display) : "unknown");
		cleanup_all();
		return 1;
	}
	dtw_display_disconnect(state.display);
	state.display = NULL;
	cleanup_all();
	printf("live: OK (compositor exited cleanly)\n");
	return 0;
}
