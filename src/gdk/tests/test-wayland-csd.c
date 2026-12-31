/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Wayland GDK backend CSD integration test (headless sway, DTK_CSD=1):
 * client-side decoration buffer/surface size, set_window_geometry excluding
 * shadow margins, opaque-region rectangle updates, ARGB alpha buffer and
 * maximize/restore state transitions. Skips (exit 77) when sway is missing.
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

#define CHECK(cond) do { \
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
		if (strncmp(de->d_name, "wayland-", 8) != 0 ||
		    strstr(de->d_name, ".lock"))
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

static int start_headless_sway(char *socket_name, size_t socket_len)
{
	char tmp[] = "/tmp/dtk-wayland-csd-XXXXXX";
	if (mkdtemp(tmp) == NULL)
		return -1;
	snprintf(rt_dir, sizeof(rt_dir), "%s", tmp);
	chmod(rt_dir, 0700);
	char cfg_path[PATH_MAX];
	snprintf(cfg_path, sizeof(cfg_path), "%s/sway.conf", rt_dir);
	FILE *cfg = fopen(cfg_path, "w");
	if (cfg) {
		fprintf(cfg, "for_window [app_id=\"org.dtk.App\"] floating enable\n");
		fclose(cfg);
	}
	sway_pid = fork();
	if (sway_pid < 0)
		return -1;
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
		execlp("sway", "sway", "-c", cfg_path, NULL);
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
			return -1;
		}
		struct timespec ts = { 0, 1000000 };
		nanosleep(&ts, NULL);
	}
	return -1;
}

static void pump(int rounds_ms)
{
	uint64_t deadline = now_ms() + (uint64_t)rounds_ms;
	while (now_ms() < deadline) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		struct timespec ts = { 0, 2000000 };
		nanosleep(&ts, NULL);
	}
}

static int wait_presented(GdkSurface *surface, guint target, int timeout_ms)
{
	uint64_t deadline = now_ms() + (uint64_t)timeout_ms;
	while (now_ms() < deadline) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		guint p = 0;
		dtk_gdk_wayland_get_stats(surface, &p, NULL, NULL, NULL);
		if (p >= target)
			return 0;
		struct timespec ts = { 0, 5000000 };
		nanosleep(&ts, NULL);
	}
	return -1;
}

static guint32 snap_pixel(GdkSurface *surface, int x, int y)
{
	int w = gdk_surface_get_width(surface);
	int h = gdk_surface_get_height(surface);
	DtkPaintSurface *snap = dtk_paint_surface_new(w, h, DTK_PAINT_ARGB8888);
	if (!snap)
		return 0;
	if (!dtk_gdk_wayland_snapshot_last(surface, snap)) {
		dtk_paint_surface_free(snap);
		return 0;
	}
	guint32 p = 0;
	if (x >= 0 && y >= 0 && x < w && y < h) {
		const guint32 *row = (const guint32 *)(const void *)(snap->pixels +
								     (gsize)y * snap->stride);
		p = row[x];
	}
	dtk_paint_surface_free(snap);
	return p;
}

static int wait_surface_size(GdkSurface *surface, int target_w, int target_h, int timeout_ms)
{
	uint64_t deadline = now_ms() + (uint64_t)timeout_ms;
	while (now_ms() < deadline) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		if ((target_w < 0 || gdk_surface_get_width(surface) == target_w) &&
		    (target_h < 0 || gdk_surface_get_height(surface) == target_h))
			return 0;
		struct timespec ts = { 0, 5000000 };
		nanosleep(&ts, NULL);
	}
	return -1;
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
	setenv("DTK_CSD", "1", 1); /* force client-side decoration negotiation */
	setenv("GSK_RENDERER", "cpu", 1);

	gtk_init();
	GdkDisplay *display = gdk_display_get_default();
	CHECK(display != NULL);
	CHECK(g_strcmp0(gdk_display_get_name(display), "wayland") == 0);

	GtkWidget *window = gtk_window_new();
	gtk_window_set_title(GTK_WINDOW(window), "DTK Wayland CSD");
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 200);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	GtkWidget *label = gtk_label_new("CSD window");
	gtk_box_append(GTK_BOX(box), label);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	CHECK(surface != NULL);
	CHECK(wait_presented(surface, 2, 5000) == 0);
	CHECK(wait_surface_size(surface, 370, 250, 3000) == 0);
	CHECK(gdk_surface_get_width(surface) == 370);
	CHECK(gdk_surface_get_height(surface) == 250);
	double tx = -1, ty = -1;
	gtk_native_get_surface_transform(GTK_NATIVE(window), &tx, &ty);
	CHECK(tx == 25.0 && ty == 25.0);
	CHECK(!dtk_gdk_surface_is_server_decorated(surface));

	gboolean geom_sent = FALSE, alpha = FALSE;
	int gx = 0, gy = 0, gw = 0, gh = 0;
	guint opaque_updates = 0, opaque_rects = 0;
	dtk_gdk_wayland_get_csd_stats(surface, &geom_sent, &gx, &gy, &gw, &gh,
				      &opaque_updates, &opaque_rects, &alpha);
	CHECK(geom_sent && gx == 25 && gy == 25 && gw == 320 && gh == 200);
	CHECK(opaque_updates >= 1 && opaque_rects == 3);
	CHECK(alpha);

	/* wl_shm ARGB snapshot: transparent shadow margin/corner, opaque body. */
	guint32 corner = snap_pixel(surface, 0, 0);
	guint32 shadow = snap_pixel(surface, 12, 125);
	guint32 body = snap_pixel(surface, 185, 125);
	fprintf(stderr, "wayland-csd: corner=%08x shadow=%08x body=%08x geom=%d,%d %dx%d opaque=%u updates=%u alpha=%d\n",
		corner, shadow, body, gx, gy, gw, gh, opaque_rects, opaque_updates, alpha);
	CHECK((corner >> 24) == 0);
	CHECK((shadow >> 24) > 0 && (shadow >> 24) < 255);
	CHECK((body >> 24) == 255);

	/* Let any pending map/float configures settle before maximizing. */
	pump(400);
	/* Fullscreen: compositor configure drives content-only layout (no margins). */
	gtk_window_fullscreen(GTK_WINDOW(window));
	guint max_w = 0, max_h = 0;
	for (int i = 0; i < 400; i++) {
		pump(10);
		dtk_gdk_wayland_get_csd_stats(surface, &geom_sent, &gx, &gy, &gw, &gh,
					      &opaque_updates, &opaque_rects, &alpha);
		if (gtk_window_is_fullscreen(GTK_WINDOW(window)) && geom_sent &&
		    gx == 0 && gy == 0 && opaque_rects == 1 &&
		    gw == gdk_surface_get_width(surface) &&
		    gh == gdk_surface_get_height(surface)) {
			max_w = (guint)gw;
			max_h = (guint)gh;
			break;
		}
	}
	CHECK(max_w > 0 && max_h > 0);
	CHECK(max_w > 370 && max_h > 250);
	guint32 max_corner = snap_pixel(surface, 0, 0);
	CHECK((max_corner >> 24) == 255);

	/* Restore: margins come back and geometry excludes them again. */
	gtk_window_unfullscreen(GTK_WINDOW(window));
	int restored = 0;
	for (int i = 0; i < 400; i++) {
		pump(10);
		dtk_gdk_wayland_get_csd_stats(surface, &geom_sent, &gx, &gy, &gw, &gh,
					      &opaque_updates, &opaque_rects, &alpha);
		int sw = gdk_surface_get_width(surface);
		int sh = gdk_surface_get_height(surface);
		if (!gtk_window_is_fullscreen(GTK_WINDOW(window)) && geom_sent &&
		    gx == 25 && gy == 25 && gw == sw - 50 && gh == sh - 50 &&
		    opaque_rects == 3) {
			restored = 1;
			break;
		}
	}
	CHECK(restored);
	guint32 restore_corner = snap_pixel(surface, 0, 0);
	CHECK((restore_corner >> 24) == 0);

	gtk_window_destroy(GTK_WINDOW(window));
	return 0;
}
