/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK VTE compatibility layer — VtePty pseudo-terminal object.
 */
#ifndef __VTE_PTY_H__
#define __VTE_PTY_H__

#if !defined(__VTE_VTE_H_INSIDE__) && !defined(VTE_COMPILATION)
#error "Only <vte/vte.h> can be included directly."
#endif

#include <gio/gio.h>
#include "vteenums.h"
#include "vtemacros.h"

G_BEGIN_DECLS

/**
 * SECTION:vtepty
 * @title: VtePty
 * @short_description: Pseudo-terminal allocation, sizing and child spawning
 *
 * #VtePty wraps a POSIX pseudo-terminal master descriptor and provides
 * asynchronous child spawning using DTK GIO's process helpers.
 */

/**
 * VTE_SPAWN_NO_PARENT_ENVV:
 *
 * Spawn flag: do not inherit the parent environment; only use the supplied
 * environment vector. This bit is outside the #GSpawnFlags range.
 */
#define VTE_SPAWN_NO_PARENT_ENVV (1 << 25)

/**
 * VTE_SPAWN_NO_SYSTEMD_SCOPE:
 *
 * Spawn flag: do not create a systemd user scope for the child. Accepted and
 * ignored by DTK (systemd integration is not built).
 */
#define VTE_SPAWN_NO_SYSTEMD_SCOPE (1 << 26)

/**
 * VTE_SPAWN_REQUIRE_SYSTEMD_SCOPE:
 *
 * Spawn flag: require a systemd user scope for the child. DTK reports
 * %G_IO_ERROR_NOT_SUPPORTED when this flag is used.
 */
#define VTE_SPAWN_REQUIRE_SYSTEMD_SCOPE (1 << 27)

/**
 * vte_pty_error_quark:
 *
 * Returns the #GQuark for the #VTE_PTY_ERROR domain.
 *
 * Returns: the error domain quark
 */
_VTE_PUBLIC GQuark vte_pty_error_quark(void) _VTE_CXX_NOEXCEPT;

/**
 * VTE_PTY_ERROR:
 *
 * Error domain for PTY errors (#VtePtyError codes).
 */
#define VTE_PTY_ERROR (vte_pty_error_quark())

/**
 * VTE_TYPE_PTY:
 *
 * Gets the #GType of #VtePty.
 */
#define VTE_TYPE_PTY (vte_pty_get_type())
/**
 * VTE_PTY:
 * @obj: an object
 *
 * Casts @obj to #VtePty.
 */
#define VTE_PTY(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), VTE_TYPE_PTY, VtePty))
/**
 * VTE_PTY_CLASS:
 * @klass: a class structure
 *
 * Casts @klass to #VtePtyClass.
 */
#define VTE_PTY_CLASS(klass) (G_TYPE_CHECK_CLASS_CAST((klass), VTE_TYPE_PTY, VtePtyClass))
/**
 * VTE_IS_PTY:
 * @obj: an object
 *
 * Checks whether @obj is a #VtePty.
 */
#define VTE_IS_PTY(obj) (G_TYPE_CHECK_INSTANCE_TYPE((obj), VTE_TYPE_PTY))
/**
 * VTE_IS_PTY_CLASS:
 * @klass: a class structure
 *
 * Checks whether @klass is a #VtePtyClass.
 */
#define VTE_IS_PTY_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE((klass), VTE_TYPE_PTY))
/**
 * VTE_PTY_GET_CLASS:
 * @obj: a #VtePty
 *
 * Gets the class structure of @obj.
 */
#define VTE_PTY_GET_CLASS(obj) (G_TYPE_INSTANCE_GET_CLASS((obj), VTE_TYPE_PTY, VtePtyClass))

/**
 * VtePty:
 *
 * GObject wrapper around a PTY master file descriptor and spawn flags.
 */
typedef struct _VtePty VtePty;
/**
 * VtePtyClass:
 *
 * Class structure for #VtePty. Currently contains only the parent class.
 */
typedef struct _VtePtyClass VtePtyClass;

/**
 * vte_pty_get_type:
 *
 * Returns the #GType of #VtePty.
 *
 * Returns: the #GType
 */
_VTE_PUBLIC GType vte_pty_get_type(void);

/**
 * vte_pty_new_sync:
 * @flags: #VtePtyFlags controlling session setup
 * @cancellable: (nullable): optional #GCancellable, unused for allocation
 * @error: return location for a #GError, or %NULL
 *
 * Allocates a new PTY master/slave pair using POSIX `posix_openpt()`.
 *
 * Returns: (transfer full) (nullable): a new #VtePty, or %NULL on error
 */
_VTE_PUBLIC VtePty *vte_pty_new_sync(VtePtyFlags flags, GCancellable *cancellable,
				     GError **error) _VTE_CXX_NOEXCEPT;

/**
 * vte_pty_new_foreign_sync:
 * @fd: an existing PTY master file descriptor (consumed on success)
 * @cancellable: (nullable): optional #GCancellable, unused
 * @error: return location for a #GError, or %NULL
 *
 * Wraps an existing PTY master descriptor. The descriptor is configured
 * non-blocking and close-on-exec and is closed when the object is finalized.
 *
 * Returns: (transfer full) (nullable): a new #VtePty, or %NULL on error
 */
_VTE_PUBLIC VtePty *vte_pty_new_foreign_sync(int fd, GCancellable *cancellable,
					     GError **error) _VTE_CXX_NOEXCEPT;

/**
 * vte_pty_get_fd:
 * @pty: a #VtePty
 *
 * Returns the PTY master file descriptor, or -1 after it has been closed.
 *
 * Returns: the master fd
 */
_VTE_PUBLIC int vte_pty_get_fd(VtePty *pty) _VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_pty_child_setup:
 * @pty: a #VtePty
 *
 * Child-setup helper suitable as a #GSpawnChildSetupFunc (with @pty as
 * user data): starts a new session, opens the slave side of the PTY,
 * acquires it as controlling terminal and duplicates it to stdin/stdout/
 * stderr. Intended for use after fork() before exec().
 */
_VTE_PUBLIC void vte_pty_child_setup(VtePty *pty) _VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_pty_get_size:
 * @pty: a #VtePty
 * @rows: (out) (optional): return location for rows
 * @columns: (out) (optional): return location for columns
 * @error: return location for a #GError, or %NULL
 *
 * Reads the kernel window size of the PTY with TIOCGWINSZ.
 *
 * Returns: %TRUE on success
 */
_VTE_PUBLIC gboolean vte_pty_get_size(VtePty *pty, int *rows, int *columns,
				      GError **error) _VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_pty_set_size:
 * @pty: a #VtePty
 * @rows: desired rows
 * @columns: desired columns
 * @error: return location for a #GError, or %NULL
 *
 * Sets the kernel window size of the PTY with TIOCSWINSZ, which delivers
 * SIGWINCH to the foreground process group.
 *
 * Returns: %TRUE on success
 */
_VTE_PUBLIC gboolean vte_pty_set_size(VtePty *pty, int rows, int columns,
				      GError **error) _VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_pty_set_utf8:
 * @pty: a #VtePty
 * @utf8: whether the line discipline should use UTF-8 input processing
 * @error: return location for a #GError, or %NULL
 *
 * Toggles the termios IUTF8 flag on the PTY.
 *
 * Returns: %TRUE on success
 */
_VTE_PUBLIC gboolean vte_pty_set_utf8(VtePty *pty, gboolean utf8,
				      GError **error) _VTE_CXX_NOEXCEPT _VTE_GNUC_NONNULL(1);

/**
 * vte_pty_spawn_async:
 * @pty: a #VtePty
 * @working_directory: (nullable): child working directory, or %NULL
 * @argv: (array zero-terminated=1): program and arguments
 * @envv: (nullable) (array zero-terminated=1): environment additions
 * @spawn_flags: #GSpawnFlags plus VTE_SPAWN_* bits
 * @child_setup: (nullable): extra child setup callback before exec
 * @child_setup_data: data for @child_setup
 * @child_setup_data_destroy: (nullable): destroy notify for @child_setup_data
 * @timeout: timeout in ms, -1 for default, or G_MAXINT
 * @cancellable: (nullable): optional #GCancellable
 * @callback: (nullable): completion callback
 * @user_data: data for @callback
 *
 * Spawns @argv attached to @pty. DTK implements this with
 * #GSubprocessLauncher (fd mapping, cwd, environment, child setup) inside a
 * #GTask; POSIX calls are limited to PTY allocation and session/TTY setup.
 * The "TERM" variable defaults to `xterm-256color` (overridable via @envv),
 * "COLORTERM=truecolor" and "VTE_VERSION" are always set.
 */
_VTE_PUBLIC void vte_pty_spawn_async(VtePty *pty, const char *working_directory,
				     char **argv, char **envv, GSpawnFlags spawn_flags,
				     GSpawnChildSetupFunc child_setup,
				     gpointer child_setup_data,
				     GDestroyNotify child_setup_data_destroy,
				     int timeout, GCancellable *cancellable,
				     GAsyncReadyCallback callback,
				     gpointer user_data) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 3);

/**
 * vte_pty_spawn_with_fds_async:
 * @pty: a #VtePty
 * @working_directory: (nullable): child working directory, or %NULL
 * @argv: (array zero-terminated=1): program and arguments
 * @envv: (nullable) (array zero-terminated=1): environment additions
 * @fds: (nullable) (array length=n_fds): file descriptors to pass (ownership taken)
 * @n_fds: number of entries in @fds
 * @map_fds: (nullable) (array length=n_map_fds): target fd numbers
 * @n_map_fds: number of entries in @map_fds
 * @spawn_flags: #GSpawnFlags plus VTE_SPAWN_* bits
 * @child_setup: (nullable): extra child setup callback before exec
 * @child_setup_data: data for @child_setup
 * @child_setup_data_destroy: (nullable): destroy notify for @child_setup_data
 * @timeout: timeout in ms, -1 for default, or G_MAXINT
 * @cancellable: (nullable): optional #GCancellable
 * @callback: (nullable): completion callback
 * @user_data: data for @callback
 *
 * Like vte_pty_spawn_async() but maps @fds into the child at @map_fds.
 * Target descriptors 0, 1 and 2 are reserved for the PTY and rejected.
 * Input descriptors must have FD_CLOEXEC set; DTK #GSubprocessLauncher clears
 * it on the mapped targets when installing them.
 */
_VTE_PUBLIC void vte_pty_spawn_with_fds_async(VtePty *pty,
					      const char *working_directory,
					      const char *const *argv,
					      const char *const *envv,
					      int const *fds, int n_fds,
					      int const *map_fds, int n_map_fds,
					      GSpawnFlags spawn_flags,
					      GSpawnChildSetupFunc child_setup,
					      gpointer child_setup_data,
					      GDestroyNotify child_setup_data_destroy,
					      int timeout, GCancellable *cancellable,
					      GAsyncReadyCallback callback,
					      gpointer user_data) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 3);

/**
 * vte_pty_spawn_finish:
 * @pty: a #VtePty
 * @result: a #GAsyncResult from the spawn callback
 * @child_pid: (out) (optional): return location for the child PID
 * @error: return location for a #GError, or %NULL
 *
 * Finishes a vte_pty_spawn_async() or vte_pty_spawn_with_fds_async() call.
 *
 * Returns: %TRUE on success, %FALSE on error
 */
_VTE_PUBLIC gboolean vte_pty_spawn_finish(VtePty *pty, GAsyncResult *result,
					  GPid *child_pid,
					  GError **error) _VTE_CXX_NOEXCEPT
	_VTE_GNUC_NONNULL(1, 2);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(VtePty, g_object_unref)

G_END_DECLS

#endif /* __VTE_PTY_H__ */
