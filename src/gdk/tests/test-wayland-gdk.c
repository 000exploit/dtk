/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Integration test for the DTK GDK Wayland backend.
 *
 * Starts an isolated headless sway compositor in a private runtime
 * directory, selects GDK_BACKEND=wayland, builds a small GTK window with a
 * label and a button, and verifies the full client path: connect, initial
 * xdg_surface configure, shm buffer present, frame callback/buffer release,
 * and clean window destruction.  Skips (exit 77) when sway is unavailable.
 */
#include "gdk-private.h"
#include <gtk/gtk.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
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

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			exit(1); \
		} \
	} while (0)

static pid_t sway_pid = -1;
static char rt_dir[256];

static uint64_t now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static void cleanup_all(void)
{
	if (sway_pid > 0) {
		int status;
		kill(sway_pid, SIGTERM);
		for (int i = 0; i < 40; i++) {
			pid_t w = waitpid(sway_pid, &status, WNOHANG);
			if (w == sway_pid) {
				sway_pid = -1;
				break;
			}
			if (w < 0 && errno != EINTR)
				break;
			struct timespec ts = { 0, 50000000 };
			nanosleep(&ts, NULL);
		}
		if (sway_pid > 0) {
			kill(sway_pid, SIGKILL);
			waitpid(sway_pid, &status, 0);
			sway_pid = -1;
		}
	}
	if (rt_dir[0]) {
		DIR *dir = opendir(rt_dir);
		struct dirent *de;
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
	if (!d)
		return -1;
	struct dirent *de;
	int found = 0;
	while ((de = readdir(d)) != NULL) {
		if (strncmp(de->d_name, "wayland-", 8) != 0)
			continue;
		if (strstr(de->d_name, ".lock"))
			continue;
		char path[PATH_MAX];
		struct stat st;
		snprintf(path, sizeof(path), "%s/%s", dir, de->d_name);
		if (stat(path, &st) == 0 && S_ISSOCK(st.st_mode)) {
			size_t len = strlen(de->d_name);
			if (len < namelen) {
				memcpy(name, de->d_name, len + 1);
				found = 1;
				break;
			}
		}
	}
	closedir(d);
	return found ? 0 : -1;
}

static void pump_wayland_until_presented(GdkSurface *surface, guint target,
					 int max_ms)
{
	uint64_t deadline = now_ms() + (uint64_t)max_ms;
	for (;;) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		guint p = 0;
		dtk_gdk_wayland_get_stats(surface, &p, NULL, NULL, NULL);
		if (p >= target)
			break;
		if (now_ms() >= deadline)
			break;
		struct timespec ts = { 0, 2000000 };
		nanosleep(&ts, NULL);
	}
}

static void pump_wayland_until_releases(GdkSurface *surface, guint target,
					int max_ms)
{
	uint64_t deadline = now_ms() + (uint64_t)max_ms;
	for (;;) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		guint r = 0;
		dtk_gdk_wayland_get_stats(surface, NULL, NULL, NULL, &r);
		if (r >= target)
			break;
		if (now_ms() >= deadline)
			break;
		struct timespec ts = { 0, 2000000 };
		nanosleep(&ts, NULL);
	}
}

static void drain_wayland_events(int rounds)
{
	for (int i = 0; i < rounds; i++) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		struct timespec ts = { 0, 2000000 };
		nanosleep(&ts, NULL);
	}
}

static DtkPaintSurface *snap_wayland_last(GdkSurface *surface)
{
	int w = gdk_surface_get_width(surface);
	int h = gdk_surface_get_height(surface);
	if (w <= 0 || h <= 0)
		return NULL;
	DtkPaintSurface *snap = dtk_paint_surface_new(w, h, DTK_PAINT_ARGB8888);
	if (!dtk_gdk_wayland_snapshot_last(surface, snap)) {
		dtk_paint_surface_free(snap);
		return NULL;
	}
	return snap;
}

static gboolean wayland_snaps_equal(const DtkPaintSurface *a, const DtkPaintSurface *b)
{
	if (!a || !b || a->width != b->width || a->height != b->height)
		return FALSE;
	for (int y = 0; y < a->height; y++) {
		if (memcmp(a->pixels + (gsize)y * a->stride,
			   b->pixels + (gsize)y * b->stride,
			   (gsize)a->width * 4) != 0)
			return FALSE;
	}
	return TRUE;
}

/* Returns 0 on success, 1 when skipped (no sway), -1 on error. */
static int start_headless_sway(char *socket_name, size_t socket_len)
{
	char tmp[] = "/tmp/dtk-wayland-gdk-XXXXXX";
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
		setenv("XDG_RUNTIME_DIR", rt_dir, 1);
		setenv("WLR_BACKENDS", "headless", 1);
		setenv("WLR_RENDERER", "pixman", 1);
		setenv("WLR_LIBINPUT_NO_DEVICES", "1", 1);
		unsetenv("WAYLAND_DISPLAY");
		unsetenv("WAYLAND_SOCKET");
		int devnull = open("/dev/null", O_RDWR);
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

	uint64_t deadline = now_ms() + 5000;
	while (now_ms() < deadline) {
		int status;
		if (find_wayland_socket(rt_dir, socket_name, socket_len) == 0)
			return 0;
		pid_t w = waitpid(sway_pid, &status, WNOHANG);
		if (w == sway_pid) {
			sway_pid = -1;
			if (WIFEXITED(status) && WEXITSTATUS(status) == 127) {
				printf("SKIP: sway compositor is not installed\n");
				return 1;
			}
			fprintf(stderr, "sway exited early (status 0x%x)\n", status);
			return -1;
		}
		struct timespec ts = { 0, 1000000 };
		nanosleep(&ts, NULL);
	}
	fprintf(stderr, "timed out waiting for sway Wayland socket\n");
	return -1;
}

typedef struct {
	GMainLoop *loop;
	GtkWidget *window;
	GtkWidget *label;
	GtkWidget *button;
	guint presented;
	guint configures;
	guint frames;
	guint releases;
	int spin;
} TestState;

static int clicked;

static void on_clicked(GtkButton *button, gpointer data)
{
	(void)button;
	clicked++;
	gtk_label_set_text(GTK_LABEL(data), "Clicked");
}

static gboolean quit_loop_cb(gpointer data)
{
	g_main_loop_quit(data);
	return G_SOURCE_REMOVE;
}

static gboolean poll_stats(gpointer data)
{
	TestState *st = data;
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(st->window));
	if (!surface)
		return G_SOURCE_CONTINUE;
	dtk_gdk_wayland_get_stats(surface, &st->presented, &st->configures, &st->frames,
				  &st->releases);
	if (st->presented >= 2 && st->configures >= 1 && (st->frames >= 1 || st->releases >= 1))
		g_main_loop_quit(st->loop);
	else if (++st->spin > 400)
		g_main_loop_quit(st->loop);
	return G_SOURCE_CONTINUE;
}

int main(void)
{
	atexit(cleanup_all);
	char socket_name[64];
	int started = start_headless_sway(socket_name, sizeof(socket_name));
	if (started == 1)
		return 77;
	if (started != 0)
		return 1;

	setenv("XDG_RUNTIME_DIR", rt_dir, 1);
	setenv("WAYLAND_DISPLAY", socket_name, 1);
	unsetenv("WAYLAND_SOCKET");
	setenv("GDK_BACKEND", "wayland", 1);
	unsetenv("DTK_GDK_BACKEND");

	gtk_init();
	GdkDisplay *display = gdk_display_get_default();
	CHECK(display != NULL);
	CHECK(g_strcmp0(gdk_display_get_name(display), "wayland") == 0);

	TestState st = { 0 };
	st.window = gtk_window_new();
	gtk_window_set_title(GTK_WINDOW(st.window), "DTK Wayland");
	gtk_window_set_default_size(GTK_WINDOW(st.window), 320, 200);

	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
	st.label = gtk_label_new("Hello Wayland");
	st.button = gtk_button_new_with_label("Click");
	gtk_box_append(GTK_BOX(box), st.label);
	gtk_box_append(GTK_BOX(box), st.button);
	gtk_window_set_child(GTK_WINDOW(st.window), box);
	g_signal_connect(st.button, "clicked", G_CALLBACK(on_clicked), st.label);

	gtk_window_present(GTK_WINDOW(st.window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(st.window));
	CHECK(surface != NULL);
	CHECK(gdk_surface_get_mapped(surface));

	st.loop = g_main_loop_new(NULL, FALSE);
	guint poll_id = g_timeout_add(20, poll_stats, &st);
	guint quit_id = g_timeout_add(5000, quit_loop_cb, st.loop);
	g_main_loop_run(st.loop);
	g_source_remove(quit_id);
	g_source_remove(poll_id);
	dtk_gdk_wayland_get_stats(surface, &st.presented, &st.configures, &st.frames,
				  &st.releases);
	fprintf(stderr, "wayland-gdk: presented=%u configures=%u frames=%u releases=%u\n",
		st.presented, st.configures, st.frames, st.releases);
	CHECK(st.configures >= 1);
	CHECK(st.presented >= 2);
	CHECK(st.frames >= 1 || st.releases >= 1);
	CHECK(clicked == 0);

	/* Queue another frame after the first configure/present cycle and make
	 * sure the surface keeps committing; this checks frame-driven retry
	 * rather than only the initial map. */
	gtk_label_set_text(GTK_LABEL(st.label), "Updated");
	gtk_widget_queue_draw(st.button);
	guint before = st.presented;
	for (int i = 0; i < 80 && st.presented < before + 1; i++) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		dtk_gdk_wayland_get_stats(surface, &st.presented, &st.configures,
					  &st.frames, &st.releases);
		struct timespec ts = { 0, 10000000 };
		nanosleep(&ts, NULL);
	}
	dtk_gdk_wayland_get_stats(surface, &st.presented, &st.configures, &st.frames,
				  &st.releases);
	fprintf(stderr, "wayland-gdk: after update presented=%u configures=%u frames=%u releases=%u\n",
		st.presented, st.configures, st.frames, st.releases);
	CHECK(st.presented >= before + 1);

	/* Direct presentation: GSK renders straight into wl_shm buffers.
	 * Verify the direct path ran, then pipeline three consecutive frames
	 * without dispatching the compositor socket: frame 2 must synchronize
	 * the recycled second buffer from the complete frame 1, and frame 3
	 * hits EAGAIN (both buffers busy), falls back to the owned target and
	 * defers its present until a buffer release/frame callback.  The final
	 * presented pixels must match a forced full repaint exactly. */
	guint d_frames = 0, d_partial = 0, d_full = 0, sync_copies = 0, fallback = 0;
	guint64 sync_pixels = 0;
	dtk_gdk_wayland_get_direct_stats(surface, &d_frames, &d_partial, &d_full,
					 &sync_copies, &sync_pixels, &fallback);
	fprintf(stderr,
		"wayland-gdk: direct frames=%u partial=%u full=%u sync_copies=%u "
		"sync_pixels=%llu fallback=%u\n",
		d_frames, d_partial, d_full, sync_copies,
		(unsigned long long)sync_pixels, fallback);
	CHECK(d_frames >= 1);

	drain_wayland_events(25);
	guint p0 = 0, r_start = 0;
	dtk_gdk_wayland_get_stats(surface, &p0, NULL, NULL, &r_start);
	guint sync_before = sync_copies, fallback_before = fallback;
	guint d_before = d_frames;

	/* Frame 1: direct partial render into the free wl_shm buffer. */
	gtk_label_set_text(GTK_LABEL(st.label), "Update1");
	dtk_gdk_display_advance_frames(display);
	dtk_gdk_wayland_get_stats(surface, &st.presented, NULL, NULL, NULL);
	CHECK(st.presented >= p0 + 1);
	/* Wait for the other buffer to be released so frame 2 recycles the
	 * stale double-buffer twin and must synchronize previous damage. */
	pump_wayland_until_releases(surface, r_start + 1, 2000);

	/* Frame 2: alternating buffer, direct partial render with sync copy. */
	gboolean prelight =
		(gtk_widget_get_state_flags(st.button) & GTK_STATE_FLAG_PRELIGHT) != 0;
	gtk_widget_set_state_flags(st.button, GTK_STATE_FLAG_PRELIGHT, prelight);
	dtk_gdk_display_advance_frames(display);
	dtk_gdk_wayland_get_stats(surface, &st.presented, NULL, NULL, NULL);
	CHECK(st.presented >= p0 + 2);

	/* Frame 3: both buffers are now in flight -> acquire EAGAIN -> fallback
	 * renders into the owned target and defers present until a release. */
	gtk_label_set_text(GTK_LABEL(st.label), "Update2");
	dtk_gdk_display_advance_frames(display);
	pump_wayland_until_presented(surface, p0 + 3, 3000);
	dtk_gdk_wayland_get_stats(surface, &st.presented, NULL, NULL, NULL);
	CHECK(st.presented >= p0 + 3);

	dtk_gdk_wayland_get_direct_stats(surface, &d_frames, &d_partial, &d_full,
					 &sync_copies, &sync_pixels, &fallback);
	fprintf(stderr,
		"wayland-gdk: pipeline direct=%u (+%u) sync_copies=%u (+%u) "
		"fallback=%u (+%u)\n",
		d_frames, d_frames - d_before, sync_copies, sync_copies - sync_before,
		fallback, fallback - fallback_before);
	CHECK(d_frames >= d_before + 2);
	CHECK(sync_copies >= sync_before + 1);
	CHECK(fallback >= fallback_before + 1);

	DtkPaintSurface *pipe_snap = snap_wayland_last(surface);
	CHECK(pipe_snap != NULL);
	guint before_full = 0;
	dtk_gdk_wayland_get_stats(surface, &before_full, NULL, NULL, NULL);
	gtk_widget_queue_draw(st.window);
	dtk_gdk_display_advance_frames(display);
	dtk_gdk_wayland_get_stats(surface, &st.presented, NULL, NULL, NULL);
	if (st.presented < before_full + 1)
		pump_wayland_until_presented(surface, before_full + 1, 3000);
	DtkPaintSurface *full_snap = snap_wayland_last(surface);
	CHECK(full_snap != NULL);
	if (pipe_snap && full_snap) {
		CHECK(pipe_snap->width == full_snap->width &&
		      pipe_snap->height == full_snap->height);
		CHECK(wayland_snaps_equal(pipe_snap, full_snap));
		if (!wayland_snaps_equal(pipe_snap, full_snap))
			fprintf(stderr, "wayland-gdk: incremental vs full mismatch\n");
	}
	if (pipe_snap)
		dtk_paint_surface_free(pipe_snap);
	if (full_snap)
		dtk_paint_surface_free(full_snap);

	/* Cursor API on the Wayland surface (stored and applied on next enter). */
	GdkCursor *cur = gdk_cursor_new_from_name("pointer", NULL);

	CHECK(cur != NULL);
	gdk_surface_set_cursor(surface, cur);
	CHECK(gdk_surface_get_cursor(surface) == cur);
	g_object_unref(cur);
	CHECK(gdk_surface_get_cursor(surface) != NULL);
	gdk_surface_set_cursor(surface, NULL);
	CHECK(gdk_surface_get_cursor(surface) == NULL);

	/* xdg-decoration mode switching on the mapped toplevel. */
	gdk_toplevel_set_decorated(GDK_TOPLEVEL(surface), FALSE);
	gdk_display_flush(display);
	gdk_toplevel_set_decorated(GDK_TOPLEVEL(surface), TRUE);
	gdk_display_flush(display);

	/* Without an active input serial interactive move/resize requests are
	 * safe no-ops and must not disturb the compositor connection. */
	gdk_toplevel_begin_move(GDK_TOPLEVEL(surface), NULL, 1, 20, 20, 0);
	gdk_toplevel_begin_resize(GDK_TOPLEVEL(surface), GDK_SURFACE_EDGE_SOUTH_EAST,
				  NULL, 1, 20, 20, 0);
	gdk_display_flush(display);

	/* Wayland clipboard text source. */
	GdkClipboard *clipboard = gdk_display_get_clipboard(display);

	CHECK(clipboard != NULL);
	CHECK(gdk_clipboard_set_text(clipboard, "wayland clipboard"));
	char *clip_text = gdk_clipboard_get_text(clipboard);

	CHECK(clip_text != NULL && strcmp(clip_text, "wayland clipboard") == 0);
	g_free(clip_text);

	/* xdg_popup attached to the window surface. */
	GdkSurface *popup = gdk_surface_new_popup(surface, TRUE);

	CHECK(popup != NULL);
	CHECK(gdk_popup_get_parent(GDK_POPUP(popup)) == surface);
	GdkRectangle anchor = GDK_RECTANGLE_INIT(12, 14, 16, 18);
	GdkPopupLayout *pl = gdk_popup_layout_new(&anchor, GDK_GRAVITY_NORTH_WEST,
						  GDK_GRAVITY_SOUTH_EAST);

	gdk_popup_layout_set_offset(pl, 2, 3);
	CHECK(gdk_popup_present(GDK_POPUP(popup), 120, 80, pl));
	for (int i = 0; i < 120; i++) {
		guint pp = 0, pc = 0, pf = 0, pr = 0;

		while (g_main_context_iteration(NULL, FALSE))
			;
		dtk_gdk_wayland_get_stats(popup, &pp, &pc, &pf, &pr);
		if (pc >= 1)
			break;
		struct timespec ts = { 0, 5000000 };
		nanosleep(&ts, NULL);
	}
	guint pop_presented = 0, pop_configures = 0, pop_frames = 0, pop_releases = 0;

	dtk_gdk_wayland_get_stats(popup, &pop_presented, &pop_configures, &pop_frames,
				  &pop_releases);
	fprintf(stderr, "wayland-gdk: popup configures=%u presented=%u size=%dx%d pos=%d,%d\n",
		pop_configures, pop_presented, gdk_surface_get_width(popup),
		gdk_surface_get_height(popup), gdk_popup_get_position_x(GDK_POPUP(popup)),
		gdk_popup_get_position_y(GDK_POPUP(popup)));
	CHECK(pop_configures >= 1);
	CHECK(gdk_surface_get_width(popup) == 120 && gdk_surface_get_height(popup) == 80);
	gdk_popup_layout_unref(pl);
	gdk_surface_destroy(popup);
	g_object_unref(popup);

	gtk_window_destroy(GTK_WINDOW(st.window));
	g_main_loop_unref(st.loop);
	return 0;
}
