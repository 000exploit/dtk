/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Wayland GDK connection-loss/reconnect test with an in-process fake
 * compositor (no external Sway needed):
 *  - serves two or more sequential client connections on one AF_UNIX socket;
 *  - drives a real GtkWindow/GdkSurface through wl_shm + xdg-shell;
 *  - tears the connection from the application via the internal hook;
 *  - verifies disconnected state safety, state changes while disconnected,
 *    failed reconnect while the socket is unavailable, nonblocking reconnect,
 *    protocol object recreation (surface/toplevel/title/size/maximize/CSD/
 *    fractional scale/seat) and preserved GdkSurface/GtkWindow/widget identity;
 *  - drops again and verifies scheduled automatic reconnect.
 */
#include "gdk-private.h"
#include "gtk-private.h"
#include "dtk-wayland.h"
#include "dtw-wire.h"
#include <gtk/gtk.h>

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		exit(1); \
	} \
} while (0)

#define MAX_CONNS 8
#define MAX_TRACK 64

typedef struct {
	volatile int started;
	volatile int done;
	volatile int surface_created;
	volatile int toplevel_created;
	volatile int xdg_surface_created;
	volatile int configures_sent;
	volatile int commits;
	volatile int buffers_created;
	volatile int frames_done;
	volatile int releases_sent;
	volatile int title_sets;
	char last_title[128];
	volatile int app_id_sets;
	char last_app_id[64];
	volatile int maximize_calls;
	volatile int unmaximize_calls;
	volatile int fullscreen_calls;
	volatile int unfullscreen_calls;
	volatile int min_size_calls;
	volatile int max_size_calls;
	volatile int deco_get;
	volatile int deco_set;
	volatile uint32_t deco_mode;
	volatile int fractional_created;
	volatile int viewport_created;
	volatile int seat_bound;
	volatile int pointer_created;
	volatile int keyboard_created;
	volatile int geom_calls;
	volatile int geom_x, geom_y, geom_w, geom_h;
	volatile int buffer_w, buffer_h;
	volatile uint32_t buffer_format;
	volatile int bad_events;
} ConnInfo;

typedef struct {
	volatile int stop;
	volatile int pause_listen;
	volatile int close_active;
	volatile int inject_protocol_error;
	volatile int listening;
	volatile int connections;
	ConnInfo conns[MAX_CONNS];
} Shared;

static uint64_t now_ms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static void flush_conn(DtwConnection *conn, int fd)
{
	while (dtw_connection_flush(conn) == 1) {
		struct pollfd pfd = { .fd = fd, .events = POLLOUT };

		if (poll(&pfd, 1, 500) <= 0)
			break;
	}
}

static bool send_buf(DtwConnection *conn, int fd, DtwWireBuf *buf)
{
	if (dtw_connection_queue(conn, buf) < 0) {
		dtw_wire_buf_destroy(buf);
		return false;
	}
	flush_conn(conn, fd);
	dtw_wire_buf_destroy(buf);
	return true;
}

#define BEGIN(out, obj, op) do { \
	dtw_wire_buf_init(&(out)); \
	if (dtw_wire_begin(&(out), (obj), (op)) < 0) \
		return false; \
} while (0)
#define END(out) do { \
	if (dtw_wire_end(&(out)) < 0) \
		return false; \
} while (0)

typedef struct {
	uint32_t registry_id, compositor_id, shm_id, wm_base_id, deco_mgr_id;
	uint32_t viewporter_id, fractional_mgr_id, seat_id;
	uint32_t pointer_id, keyboard_id;
	uint32_t surface_id, xdg_surface_id, toplevel_id, decoration_id;
	uint32_t viewport_id, fractional_id;
	uint32_t pending_attach;
	uint32_t frame_callbacks[MAX_TRACK];
	int n_frame_callbacks;
	bool configured;
	bool maximized;
	bool fullscreen;
	uint32_t config_serial;
	uint32_t pools[MAX_TRACK];
	int n_pools;
} ServerConn;

static bool send_simple_event(DtwConnection *conn, int fd, uint32_t object_id,
			      uint16_t opcode, uint32_t value)
{
	DtwWireBuf out;

	BEGIN(out, object_id, opcode);
	dtw_wire_put_uint32(&out, value);
	END(out);
	return send_buf(conn, fd, &out);
}

static void conn_info_reset(ConnInfo *ci)
{
	/* Preserve nothing on first touch; parent only reads after start. */
	memset(ci, 0, sizeof(*ci));
}

static bool send_configure(DtwConnection *conn, int fd, ServerConn *sc, ConnInfo *ci)
{
	DtwWireBuf out;
	/* xdg_toplevel.configure states are enum entries (4=activated,
	 * 1=maximized, 2=fullscreen), not a bitmask. */
	uint32_t states[3];
	size_t nstates = 0;

	states[nstates++] = 4; /* activated */
	if (sc->maximized)
		states[nstates++] = 1;
	if (sc->fullscreen)
		states[nstates++] = 2;
	BEGIN(out, sc->toplevel_id, 0);
	dtw_wire_put_int32(&out, 0);
	dtw_wire_put_int32(&out, 0);
	dtw_wire_put_array(&out, states, nstates * sizeof(uint32_t));
	END(out);
	if (!send_buf(conn, fd, &out))
		return false;
	BEGIN(out, sc->xdg_surface_id, 0);
	dtw_wire_put_uint32(&out, ++sc->config_serial);
	END(out);
	if (!send_buf(conn, fd, &out))
		return false;
	ci->configures_sent++;
	return true;
}

static int server_run_connection(int cfd, Shared *sh, int idx)
{
	char err[160];
	DtwConnection *conn = dtw_connection_new_from_fd(cfd, err, sizeof(err));
	ServerConn sc;
	ConnInfo *ci = &sh->conns[idx];

	if (!conn) {
		close(cfd);
		return 10;
	}
	memset(&sc, 0, sizeof(sc));
	conn_info_reset(ci);
	ci->started = 1;
	while (!sh->stop) {
		if (sh->close_active) {
			sh->close_active = 0;
			break;
		}
		if (sh->inject_protocol_error) {
			DtwWireBuf out;

			sh->inject_protocol_error = 0;
			BEGIN(out, 1, 0); /* wl_display.error */
			dtw_wire_put_uint32(&out, 1);
			dtw_wire_put_uint32(&out, 0);
			dtw_wire_put_string(&out, "injected protocol error");
			END(out);
			if (!send_buf(conn, cfd, &out))
				ci->bad_events++;
		}
		struct pollfd pfd = { .fd = cfd, .events = POLLIN };
		int pr = poll(&pfd, 1, 50);

		if (pr < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (pr == 0)
			continue;
		int rr = dtw_connection_read(conn);

		if (rr < 0 && !dtw_connection_has_event(conn))
			break;
		for (;;) {
			DtwEvent ev;
			DtwWireReader r;

			if (dtw_connection_poll_event(conn, &ev) != 1)
				break;
			dtw_reader_init(&r, ev.args, ev.nwords);
			if (ev.object_id == 1 && ev.opcode == 0) {
				uint32_t cb = dtw_reader_uint(&r);

				if (!send_simple_event(conn, cfd, cb, 0, 0))
					ci->bad_events++;
			} else if (ev.object_id == 1 && ev.opcode == 1) {
				static const struct {
					uint32_t name;
					const char *iface;
					uint32_t version;
				} globals[] = {
					{ 1, "wl_compositor", 4 },
					{ 2, "wl_shm", 2 },
					{ 3, "xdg_wm_base", 3 },
					{ 4, "zxdg_decoration_manager_v1", 1 },
					{ 5, "wp_viewporter", 1 },
					{ 6, "wp_fractional_scale_manager_v1", 1 },
					{ 7, "wl_seat", 8 },
				};

				sc.registry_id = dtw_reader_uint(&r);
				for (size_t i = 0; i < sizeof(globals) / sizeof(globals[0]); i++) {
					DtwWireBuf out;

					BEGIN(out, sc.registry_id, 0);
					dtw_wire_put_uint32(&out, globals[i].name);
					dtw_wire_put_string(&out, globals[i].iface);
					dtw_wire_put_uint32(&out, globals[i].version);
					END(out);
					if (!send_buf(conn, cfd, &out))
						ci->bad_events++;
				}
			} else if (sc.registry_id && ev.object_id == sc.registry_id &&
				   ev.opcode == 0) {
				const char *iface;
				uint32_t new_id;

				(void)dtw_reader_uint(&r);
				iface = dtw_reader_string(&r);
				(void)dtw_reader_uint(&r);
				new_id = dtw_reader_uint(&r);
				if (!iface) {
					ci->bad_events++;
				} else if (strcmp(iface, "wl_compositor") == 0) {
					sc.compositor_id = new_id;
				} else if (strcmp(iface, "wl_shm") == 0) {
					sc.shm_id = new_id;
					if (!send_simple_event(conn, cfd, new_id, 0,
							       DTW_FORMAT_XRGB8888))
						ci->bad_events++;
					if (!send_simple_event(conn, cfd, new_id, 0,
							       DTW_FORMAT_ARGB8888))
						ci->bad_events++;
				} else if (strcmp(iface, "xdg_wm_base") == 0) {
					sc.wm_base_id = new_id;
				} else if (strcmp(iface, "zxdg_decoration_manager_v1") == 0) {
					sc.deco_mgr_id = new_id;
				} else if (strcmp(iface, "wp_viewporter") == 0) {
					sc.viewporter_id = new_id;
				} else if (strcmp(iface, "wp_fractional_scale_manager_v1") == 0) {
					sc.fractional_mgr_id = new_id;
				} else if (strcmp(iface, "wl_seat") == 0) {
					DtwWireBuf out;

					sc.seat_id = new_id;
					ci->seat_bound = 1;
					BEGIN(out, new_id, 0); /* capabilities */
					dtw_wire_put_uint32(&out, 3); /* pointer|keyboard */
					END(out);
					if (!send_buf(conn, cfd, &out))
						ci->bad_events++;
					BEGIN(out, new_id, 1); /* name */
					dtw_wire_put_string(&out, "seat0");
					END(out);
					if (!send_buf(conn, cfd, &out))
						ci->bad_events++;
				}
			} else if (sc.compositor_id && ev.object_id == sc.compositor_id &&
				   ev.opcode == 0) {
				sc.surface_id = dtw_reader_uint(&r);
				ci->surface_created++;
			} else if (sc.compositor_id && ev.object_id == sc.compositor_id &&
				   ev.opcode == 1) {
				(void)dtw_reader_uint(&r); /* region */
			} else if (sc.shm_id && ev.object_id == sc.shm_id && ev.opcode == 0) {
				uint32_t pool = dtw_reader_uint(&r);
				int pfd = dtw_connection_pop_fd(conn);

				if (pfd >= 0)
					close(pfd);
				if (sc.n_pools < MAX_TRACK)
					sc.pools[sc.n_pools++] = pool;
			} else if (ev.opcode == 0 && sc.n_pools > 0 &&
				   ev.object_id == sc.pools[sc.n_pools - 1]) {
				/* wl_shm_pool.create_buffer or destroy */
				if (ev.nwords >= 4) {
					uint32_t bid = dtw_reader_uint(&r);

					(void)bid;
					(void)dtw_reader_int(&r); /* offset */
					int32_t w = dtw_reader_int(&r);
					int32_t h = dtw_reader_int(&r);
					(void)dtw_reader_int(&r); /* stride */
					uint32_t fmt = dtw_reader_uint(&r);

					ci->buffers_created++;
					ci->buffer_w = w;
					ci->buffer_h = h;
					ci->buffer_format = fmt;
				}
			} else if (sc.wm_base_id && ev.object_id == sc.wm_base_id &&
				   ev.opcode == 2) {
				sc.xdg_surface_id = dtw_reader_uint(&r);
				(void)dtw_reader_uint(&r); /* surface */
				ci->xdg_surface_created++;
			} else if (sc.xdg_surface_id &&
				   ev.object_id == sc.xdg_surface_id) {
				if (ev.opcode == 1) {
					sc.toplevel_id = dtw_reader_uint(&r);
					ci->toplevel_created++;
				} else if (ev.opcode == 3) {
					ci->geom_calls++;
					ci->geom_x = dtw_reader_int(&r);
					ci->geom_y = dtw_reader_int(&r);
					ci->geom_w = dtw_reader_int(&r);
					ci->geom_h = dtw_reader_int(&r);
				}
			} else if (sc.toplevel_id && ev.object_id == sc.toplevel_id) {
				if (ev.opcode == 2) {
					const char *title = dtw_reader_string(&r);

					ci->title_sets++;
					snprintf(ci->last_title, sizeof(ci->last_title), "%s",
						 title ? title : "");
				} else if (ev.opcode == 3) {
					const char *app = dtw_reader_string(&r);

					ci->app_id_sets++;
					snprintf(ci->last_app_id, sizeof(ci->last_app_id), "%s",
						 app ? app : "");
				} else if (ev.opcode == 7) {
					ci->max_size_calls++;
				} else if (ev.opcode == 8) {
					ci->min_size_calls++;
				} else if (ev.opcode == 9) {
					sc.maximized = true;
					ci->maximize_calls++;
					(void)send_configure(conn, cfd, &sc, ci);
				} else if (ev.opcode == 10) {
					sc.maximized = false;
					ci->unmaximize_calls++;
					(void)send_configure(conn, cfd, &sc, ci);
				} else if (ev.opcode == 11) {
					sc.fullscreen = true;
					ci->fullscreen_calls++;
					(void)send_configure(conn, cfd, &sc, ci);
				} else if (ev.opcode == 12) {
					sc.fullscreen = false;
					ci->unfullscreen_calls++;
					(void)send_configure(conn, cfd, &sc, ci);
				}
			} else if (sc.surface_id && ev.object_id == sc.surface_id) {
				if (ev.opcode == 1) {
					sc.pending_attach = dtw_reader_uint(&r);
				} else if (ev.opcode == 3) {
					uint32_t cb = dtw_reader_uint(&r);

					if (sc.n_frame_callbacks < MAX_TRACK)
						sc.frame_callbacks[sc.n_frame_callbacks++] = cb;
				} else if (ev.opcode == 6) {
					if (sc.xdg_surface_id && sc.toplevel_id &&
					    !sc.configured) {
						sc.configured = true;
						if (!send_configure(conn, cfd, &sc, ci))
							ci->bad_events++;
					} else if (sc.pending_attach) {
						uint32_t buf = sc.pending_attach;
						DtwWireBuf out;

						sc.pending_attach = 0;
						ci->commits++;
						BEGIN(out, buf, 0); /* wl_buffer.release */
						END(out);
						if (!send_buf(conn, cfd, &out))
							ci->bad_events++;
						ci->releases_sent++;
						for (int i = 0; i < sc.n_frame_callbacks; i++) {
							BEGIN(out, sc.frame_callbacks[i], 0);
							dtw_wire_put_uint32(&out, 0);
							END(out);
							if (!send_buf(conn, cfd, &out))
								ci->bad_events++;
							ci->frames_done++;
						}
						sc.n_frame_callbacks = 0;
					}
				}
			} else if (sc.deco_mgr_id && ev.object_id == sc.deco_mgr_id &&
				   ev.opcode == 1) {
				sc.decoration_id = dtw_reader_uint(&r);
				(void)dtw_reader_uint(&r);
				ci->deco_get++;
			} else if (sc.decoration_id && ev.object_id == sc.decoration_id) {
				if (ev.opcode == 1) {
					uint32_t mode = dtw_reader_uint(&r);

					ci->deco_set++;
					ci->deco_mode = mode;
					(void)send_simple_event(conn, cfd, sc.decoration_id,
								0, mode);
				}
			} else if (sc.viewporter_id && ev.object_id == sc.viewporter_id &&
				   ev.opcode == 1) {
				sc.viewport_id = dtw_reader_uint(&r);
				(void)dtw_reader_uint(&r);
				ci->viewport_created++;
			} else if (sc.fractional_mgr_id &&
				   ev.object_id == sc.fractional_mgr_id && ev.opcode == 1) {
				sc.fractional_id = dtw_reader_uint(&r);
				(void)dtw_reader_uint(&r);
				ci->fractional_created++;
				(void)send_simple_event(conn, cfd, sc.fractional_id, 0, 120);
			} else if (sc.seat_id && ev.object_id == sc.seat_id) {
				if (ev.opcode == 0) {
					sc.pointer_id = dtw_reader_uint(&r);
					ci->pointer_created++;
				} else if (ev.opcode == 1) {
					sc.keyboard_id = dtw_reader_uint(&r);
					ci->keyboard_created++;
				}
			}
			dtw_event_destroy(&ev);
		}
	}
	dtw_connection_destroy(conn);
	ci->done = 1;
	return 0;
}

static int make_listener(const char *path)
{
	struct sockaddr_un addr;
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);

	if (fd < 0)
		return -1;
	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	if (strlen(path) >= sizeof(addr.sun_path)) {
		close(fd);
		return -1;
	}
	memcpy(addr.sun_path, path, strlen(path) + 1);
	unlink(path);
	if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0 ||
	    listen(fd, 8) < 0) {
		close(fd);
		return -1;
	}
	return fd;
}

static int server_main(const char *path, Shared *sh)
{
	int lfd = -1;

	while (!sh->stop) {
		if (sh->pause_listen && lfd >= 0) {
			close(lfd);
			lfd = -1;
			unlink(path);
			sh->listening = 0;
		}
		if (!sh->pause_listen && lfd < 0) {
			lfd = make_listener(path);
			if (lfd >= 0)
				sh->listening = 1;
		}
		if (lfd < 0) {
			struct timespec ts = { 0, 5000000 };
			nanosleep(&ts, NULL);
			continue;
		}
		struct pollfd pfd = { .fd = lfd, .events = POLLIN };
		int pr = poll(&pfd, 1, 10);

		if (pr > 0 && (pfd.revents & POLLIN)) {
			int cfd = accept(lfd, NULL, NULL);

			if (cfd >= 0) {
				int idx = sh->connections;

				if (idx < MAX_CONNS)
					sh->connections = idx + 1;
				else
					idx = MAX_CONNS - 1;
				(void)server_run_connection(cfd, sh, idx);
			}
		}
	}
	if (lfd >= 0)
		close(lfd);
	unlink(path);
	sh->listening = 0;
	return 0;
}

static int wait_until(gboolean (*pred)(gpointer), gpointer data, int timeout_ms)
{
	uint64_t deadline = now_ms() + (uint64_t)timeout_ms;

	for (;;) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		if (pred(data))
			return 0;
		if (now_ms() >= deadline)
			return -1;
		struct timespec ts = { 0, 1000000 };
		nanosleep(&ts, NULL);
	}
}

static void pump_ms(int ms)
{
	uint64_t deadline = now_ms() + (uint64_t)ms;

	while (now_ms() < deadline) {
		while (g_main_context_iteration(NULL, FALSE))
			;
		struct timespec ts = { 0, 2000000 };
		nanosleep(&ts, NULL);
	}
}

typedef struct {
	GdkDisplay *display;
	Shared *sh;
	int idx_min;
} WaitCtx;

static gboolean pred_initial_ready(gpointer data)
{
	WaitCtx *ctx = data;

	if (!dtk_gdk_wayland_connection_is_connected(ctx->display))
		return FALSE;
	for (int i = 0; i < ctx->sh->connections && i < MAX_CONNS; i++) {
		ConnInfo *ci = &ctx->sh->conns[i];

		if (ci->surface_created > 0 && ci->commits > 0 &&
		    ci->configures_sent > 0 && ci->last_title[0])
			return TRUE;
	}
	return FALSE;
}

static gboolean pred_conn_ready(gpointer data)
{
	WaitCtx *ctx = data;

	if (!dtk_gdk_wayland_connection_is_connected(ctx->display))
		return FALSE;
	if (ctx->sh->connections <= ctx->idx_min)
		return FALSE;
	ConnInfo *ci = &ctx->sh->conns[ctx->idx_min];

	return ci->surface_created > 0 && ci->toplevel_created > 0 &&
	       ci->configures_sent > 0 && ci->commits > 0;
}


static gboolean pred_listening(gpointer data)
{
	WaitCtx *ctx = data;

	return ctx->sh->listening != 0;
}

static gboolean pred_not_listening(gpointer data)
{
	WaitCtx *ctx = data;

	return ctx->sh->listening == 0;
}

static gboolean pred_failed_attempt(gpointer data)
{
	WaitCtx *ctx = data;
	guint failed = 0;

	dtk_gdk_wayland_connection_get_stats(ctx->display, NULL, NULL, &failed, NULL);
	return failed >= (guint)ctx->idx_min;
}

static int find_ready_conn(Shared *sh, int after)
{
	for (int i = after; i < sh->connections && i < MAX_CONNS; i++) {
		ConnInfo *ci = &sh->conns[i];

		if (ci->surface_created > 0 && ci->commits > 0)
			return i;
	}
	return -1;
}

static int criticals;

static void log_handler(const gchar *log_domain, GLogLevelFlags level,
			const gchar *message, gpointer data)
{
	(void)log_domain;
	(void)message;
	(void)data;
	if (level & (G_LOG_LEVEL_CRITICAL | G_LOG_LEVEL_ERROR))
		criticals++;
}

static char rt_dir[700];
static pid_t server_pid = -1;
static Shared *shared;

static void cleanup_all(void)
{
	if (shared) {
		shared->stop = 1;
		if (server_pid > 0) {
			int status;
			for (int i = 0; i < 100; i++) {
				pid_t w = waitpid(server_pid, &status, WNOHANG);

				if (w == server_pid) {
					server_pid = -1;
					break;
				}
				if (w < 0 && errno != EINTR)
					break;
				struct timespec ts = { 0, 10000000 };
				nanosleep(&ts, NULL);
			}
			if (server_pid > 0) {
				kill(server_pid, SIGKILL);
				waitpid(server_pid, &status, 0);
				server_pid = -1;
			}
		}
		munmap(shared, sizeof(*shared));
		shared = NULL;
	}
	if (rt_dir[0]) {
		char path[800];

		snprintf(path, sizeof(path), "%s/wayland-reconnect", rt_dir);
		unlink(path);
		rmdir(rt_dir);
		rt_dir[0] = '\0';
	}
}

int main(void)
{
	criticals = 0;
	g_log_set_handler(NULL, G_LOG_LEVEL_CRITICAL | G_LOG_LEVEL_ERROR,
			  log_handler, NULL);
	atexit(cleanup_all);
	const char *tmp = g_get_tmp_dir();
	char tmpl[700];

	snprintf(tmpl, sizeof(tmpl), "%s/dtk-wlreconn-XXXXXX", tmp);
	if (!mkdtemp(tmpl)) {
		fprintf(stderr, "mkdtemp failed: %s\n", strerror(errno));
		return 1;
	}
	snprintf(rt_dir, sizeof(rt_dir), "%s", tmpl);
	chmod(rt_dir, 0700);
	char sock_path[800];
	const char *sock_name = "wayland-reconnect";

	snprintf(sock_path, sizeof(sock_path), "%s/%s", rt_dir, sock_name);
	shared = mmap(NULL, sizeof(*shared), PROT_READ | PROT_WRITE,
		      MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	CHECK(shared != MAP_FAILED);
	memset(shared, 0, sizeof(*shared));
	server_pid = fork();
	CHECK(server_pid >= 0);
	if (server_pid == 0) {
		int rc = server_main(sock_path, shared);

		_exit(rc);
	}
	WaitCtx listen_ctx = { .sh = shared };
	CHECK(wait_until(pred_listening, &listen_ctx, 3000) == 0);

	setenv("XDG_RUNTIME_DIR", rt_dir, 1);
	setenv("WAYLAND_DISPLAY", sock_name, 1);
	unsetenv("WAYLAND_SOCKET");
	setenv("GDK_BACKEND", "wayland", 1);
	unsetenv("DTK_GDK_BACKEND");
	setenv("DTK_CSD", "1", 1);
	setenv("GSK_RENDERER", "cpu", 1);

	gtk_init();
	GdkDisplay *display = gdk_display_get_default();
	CHECK(display != NULL);
	CHECK(g_strcmp0(gdk_display_get_name(display), "wayland") == 0);
	CHECK(dtk_gdk_wayland_connection_is_connected(display));

	GtkWidget *window = gtk_window_new();
	gtk_window_set_title(GTK_WINDOW(window), "Initial Title");
	gtk_window_set_default_size(GTK_WINDOW(window), 320, 200);
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
	GtkWidget *label = gtk_label_new("State preserved");
	gtk_box_append(GTK_BOX(box), label);
	gtk_window_set_child(GTK_WINDOW(window), box);
	gtk_window_present(GTK_WINDOW(window));
	GdkSurface *surface = gtk_window_get_surface(GTK_WINDOW(window));
	CHECK(surface != NULL);
	CHECK(gdk_surface_get_mapped(surface));
	DtkRendererSession *session =
		dtk_window_get_renderer_session(GTK_WINDOW(window));
	CHECK(session != NULL);
	CHECK(dtk_gdk_surface_get_renderer_session(surface) == session);
	CHECK(dtk_renderer_session_get_active_kind(session) ==
	      DTK_RENDERER_BACKEND_KIND_CPU);

	WaitCtx ctx = { .display = display, .sh = shared, .idx_min = 0 };
	CHECK(wait_until(pred_initial_ready, &ctx, 4000) == 0);
	int conn_idx = find_ready_conn(shared, 0);
	CHECK(conn_idx >= 0);
	ConnInfo *ci = &shared->conns[conn_idx];

	CHECK(strcmp(ci->last_title, "Initial Title") == 0);
	CHECK(strcmp(ci->last_app_id, "org.dtk.App") == 0);
	CHECK(ci->toplevel_created >= 1);
	CHECK(ci->fractional_created >= 1);
	CHECK(ci->viewport_created >= 1);
	CHECK(ci->seat_bound >= 1);
	CHECK(ci->pointer_created >= 1);
	CHECK(ci->keyboard_created >= 1);
	CHECK(ci->deco_set >= 1 && ci->deco_mode == DTW_DECORATION_CLIENT_SIDE);
	CHECK(gdk_surface_get_width(surface) == 370);
	CHECK(gdk_surface_get_height(surface) == 250);
	guint baseline_presented = 0, baseline_configures = 0;

	dtk_gdk_wayland_get_stats(surface, &baseline_presented, &baseline_configures,
				  NULL, NULL);
	CHECK(baseline_presented >= 1);
	DtkRendererStats session_stats;
	dtk_renderer_session_get_stats(session, &session_stats);
	CHECK(session_stats.frames_presented >= 1);
	CHECK(session_stats.cpu_frames == session_stats.frames_presented);
	CHECK(session_stats.full_frames >= 1);
	CHECK(session_stats.gpu_frames == 0);
	CHECK(session_stats.connection_losses == 0);
	CHECK(session_stats.connection_restores == 0);

	/* Application tears its own connection while staying alive. */
	guint disconnects = 0, connects = 0, failed = 0;
	guint64 epoch_before = 0;

	dtk_gdk_wayland_connection_get_stats(display, &disconnects, &connects, &failed,
					     &epoch_before);
	dtk_gdk_wayland_connection_drop(display, FALSE);
	CHECK(!dtk_gdk_wayland_connection_is_connected(display));
	guint64 epoch_after = 0;

	dtk_gdk_wayland_connection_get_stats(display, &disconnects, &connects, &failed,
					     &epoch_after);
	CHECK(disconnects == 1);
	CHECK(epoch_after > epoch_before);
	CHECK(gtk_window_get_surface(GTK_WINDOW(window)) == surface);
	CHECK(gdk_surface_get_mapped(surface));
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "State preserved") == 0);
	dtk_renderer_session_get_stats(session, &session_stats);
	CHECK(session_stats.connection_losses == 1);
	CHECK(session_stats.connection_restores == 0);
	CHECK(dtk_renderer_session_get_state(session) == DTK_RENDERER_STATE_DISCONNECTED);
	CHECK(dtk_renderer_session_needs_full_redraw(session));
	guint64 frames_while_lost = session_stats.frames_presented;

	/* Mutate desired state while disconnected; presentation must be a safe
	 * no-op and the widget tree/surfaces remain alive. */
	gtk_window_set_title(GTK_WINDOW(window), "Reconnected Title");
	gtk_window_set_default_size(GTK_WINDOW(window), 400, 260);
	gtk_label_set_text(GTK_LABEL(label), "State preserved");
	gtk_widget_queue_draw(window);
	pump_ms(50);
	CHECK(!dtk_gdk_wayland_connection_is_connected(display));
	CHECK(gtk_window_get_surface(GTK_WINDOW(window)) == surface);
	dtk_renderer_session_get_stats(session, &session_stats);
	CHECK(session_stats.frames_presented == frames_while_lost);
	CHECK(session_stats.connection_losses == 1);
	CHECK(dtk_renderer_session_get_state(session) == DTK_RENDERER_STATE_DISCONNECTED);
	CHECK(dtk_renderer_session_needs_full_redraw(session));

	/* Failed reconnect while the compositor socket is unavailable: stay
	 * disconnected without crashing and retry later. */
	shared->pause_listen = 1;
	WaitCtx sh_ctx = { .sh = shared };
	CHECK(wait_until(pred_not_listening, &sh_ctx, 3000) == 0);
	guint failed_before = 0;

	dtk_gdk_wayland_connection_get_stats(display, NULL, NULL, &failed_before, NULL);
	CHECK(!dtk_gdk_wayland_connection_reconnect(display) ||
	      dtk_gdk_wayland_connection_is_connecting(display));
	ctx.idx_min = (int)failed_before + 1;
	CHECK(wait_until(pred_failed_attempt, &ctx, 2000) == 0);
	CHECK(!dtk_gdk_wayland_connection_is_connected(display));
	CHECK(!dtk_gdk_wayland_connection_is_connecting(display));
	CHECK(gtk_window_get_surface(GTK_WINDOW(window)) == surface);
	CHECK(dtk_renderer_session_get_state(session) == DTK_RENDERER_STATE_DISCONNECTED);
	dtk_renderer_session_get_stats(session, &session_stats);
	CHECK(session_stats.connection_losses == 1);
	CHECK(session_stats.connection_restores == 0);

	/* Bring the socket back and reconnect immediately (nonblocking). */
	shared->pause_listen = 0;
	CHECK(wait_until(pred_listening, &sh_ctx, 3000) == 0);
	CHECK(dtk_gdk_wayland_connection_reconnect(display));
	int next_idx = conn_idx + 1;

	ctx.idx_min = next_idx;
	CHECK(wait_until(pred_conn_ready, &ctx, 5000) == 0);
	ci = &shared->conns[next_idx];
	CHECK(dtk_gdk_wayland_connection_is_connected(display));
	CHECK(strcmp(ci->last_title, "Reconnected Title") == 0);
	CHECK(strcmp(ci->last_app_id, "org.dtk.App") == 0);
	CHECK(ci->surface_created >= 1);
	CHECK(ci->xdg_surface_created >= 1);
	CHECK(ci->toplevel_created >= 1);
	CHECK(ci->deco_set >= 1 && ci->deco_mode == DTW_DECORATION_CLIENT_SIDE);
	CHECK(ci->fractional_created >= 1);
	CHECK(ci->viewport_created >= 1);
	CHECK(ci->seat_bound >= 1);
	CHECK(ci->pointer_created >= 1);
	CHECK(ci->keyboard_created >= 1);
	CHECK(ci->geom_calls >= 1 && ci->geom_x == 25 && ci->geom_y == 25 &&
	      ci->geom_w == 400 && ci->geom_h == 260);
	CHECK(ci->buffer_w == 450 && ci->buffer_h == 310);
	CHECK(gdk_surface_get_width(surface) == 450);
	CHECK(gdk_surface_get_height(surface) == 310);
	CHECK(gtk_window_get_surface(GTK_WINDOW(window)) == surface);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "State preserved") == 0);
	guint presented_now = 0, configures_now = 0;

	dtk_gdk_wayland_get_stats(surface, &presented_now, &configures_now, NULL, NULL);
	CHECK(presented_now > baseline_presented);
	CHECK(configures_now > baseline_configures);
	CHECK(criticals == 0);
	dtk_renderer_session_get_stats(session, &session_stats);
	CHECK(session_stats.connection_losses == 1);
	CHECK(session_stats.connection_restores == 1);
	CHECK(session_stats.frames_presented > frames_while_lost);
	CHECK(session_stats.full_frames >= 2);
	CHECK(dtk_renderer_session_get_state(session) == DTK_RENDERER_STATE_CPU_FALLBACK);
	CHECK(dtk_renderer_session_get_active_kind(session) ==
	      DTK_RENDERER_BACKEND_KIND_CPU);
	CHECK(!dtk_renderer_session_needs_full_redraw(session));
	CHECK(gtk_window_get_surface(GTK_WINDOW(window)) == surface);

	/* Normal rendering resumes on the restored connection. */
	gtk_label_set_text(GTK_LABEL(label), "After reconnect");
	gtk_widget_queue_draw(window);
	CHECK(dtk_gdk_wayland_connection_is_connected(display));
	{
		uint64_t deadline = now_ms() + 2000;

		while (ci->commits < 2 && now_ms() < deadline) {
			while (g_main_context_iteration(NULL, FALSE))
				;
			struct timespec ts = { 0, 1000000 };
			nanosleep(&ts, NULL);
		}
	}
	CHECK(ci->commits >= 2);

	/* Request maximize while connected, then drop and rely on scheduled
	 * automatic reconnect; the maximize request must be replayed. */
	gtk_window_maximize(GTK_WINDOW(window));
	CHECK(dtk_gdk_wayland_connection_is_connected(display));
	{
		uint64_t deadline = now_ms() + 2000;

		while (ci->maximize_calls < 1 && now_ms() < deadline) {
			while (g_main_context_iteration(NULL, FALSE))
				;
			struct timespec ts = { 0, 1000000 };
			nanosleep(&ts, NULL);
		}
		CHECK(ci->maximize_calls >= 1);
	}
	int prev_idx = next_idx;

	dtk_gdk_wayland_connection_drop(display, TRUE);
	CHECK(!dtk_gdk_wayland_connection_is_connected(display));
	next_idx = prev_idx + 1;
	ctx.idx_min = next_idx;
	CHECK(wait_until(pred_conn_ready, &ctx, 5000) == 0);
	CHECK(dtk_gdk_wayland_connection_is_connected(display));
	ci = &shared->conns[next_idx];
	CHECK(strcmp(ci->last_title, "Reconnected Title") == 0);
	CHECK(strcmp(ci->last_app_id, "org.dtk.App") == 0);
	CHECK(ci->toplevel_created >= 1);
	CHECK(ci->maximize_calls >= 1);
	CHECK(ci->deco_set >= 1 && ci->deco_mode == DTW_DECORATION_CLIENT_SIDE);
	CHECK(ci->geom_calls >= 1 && ci->geom_x == 0 && ci->geom_y == 0 &&
	      ci->geom_w == 450 && ci->geom_h == 310);
	CHECK(ci->buffer_w == 450 && ci->buffer_h == 310);
	CHECK(gdk_surface_get_width(surface) == 450);
	CHECK(gdk_surface_get_height(surface) == 310);
	CHECK(gtk_window_get_surface(GTK_WINDOW(window)) == surface);
	CHECK(g_strcmp0(gtk_label_get_text(GTK_LABEL(label)), "After reconnect") == 0);
	CHECK(criticals == 0);

	guint d = 0, c = 0;

	dtk_gdk_wayland_connection_get_stats(display, &d, &c, NULL, NULL);
	CHECK(d >= 2 && c >= 3);

	/* Compositor-side socket close (EOF) is detected by the connection
	 * source; the display automatically reconnects and restores state. */
	int eof_prev = next_idx;

	shared->close_active = 1;
	next_idx = eof_prev + 1;
	ctx.idx_min = next_idx;
	CHECK(wait_until(pred_conn_ready, &ctx, 5000) == 0);
	CHECK(dtk_gdk_wayland_connection_is_connected(display));
	ci = &shared->conns[next_idx];
	CHECK(strcmp(ci->last_title, "Reconnected Title") == 0);
	CHECK(ci->toplevel_created >= 1);
	CHECK(ci->maximize_calls >= 1);
	CHECK(gtk_window_get_surface(GTK_WINDOW(window)) == surface);
	CHECK(criticals == 0);

	/* Protocol errors reported by the compositor also tear down and
	 * reconnect through the same state machine. */
	int proto_prev = next_idx;

	shared->inject_protocol_error = 1;
	next_idx = proto_prev + 1;
	ctx.idx_min = next_idx;
	CHECK(wait_until(pred_conn_ready, &ctx, 5000) == 0);
	CHECK(dtk_gdk_wayland_connection_is_connected(display));
	ci = &shared->conns[next_idx];
	CHECK(strcmp(ci->last_title, "Reconnected Title") == 0);
	CHECK(ci->toplevel_created >= 1);
	CHECK(ci->maximize_calls >= 1);
	CHECK(gtk_window_get_surface(GTK_WINDOW(window)) == surface);
	CHECK(criticals == 0);

	dtk_gdk_wayland_connection_get_stats(display, &d, &c, NULL, NULL);
	CHECK(d >= 4 && c >= 5);
	dtk_renderer_session_get_stats(session, &session_stats);
	CHECK(session_stats.connection_losses >= 4);
	CHECK(session_stats.connection_restores >= 4);
	CHECK(dtk_renderer_session_get_state(session) == DTK_RENDERER_STATE_CPU_FALLBACK);
	CHECK(session_stats.fatal_failures == 0);
	CHECK(session_stats.cpu_frames == session_stats.frames_presented);

	gtk_window_destroy(GTK_WINDOW(window));
	gdk_display_close(display);
	shared->stop = 1;
	CHECK(criticals == 0);
	printf("test-wayland-reconnect: all checks passed (connections=%d disconnects=%u connects=%u)\n",
	       shared->connections, d, c);
	return 0;
}
