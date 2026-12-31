/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GIO — compact subset of GIO: async tasks, cancellables, local
 * files, streams, directory enumeration and file info.
 *
 * APIs follow upstream GLib/GIO 2.90 names and signatures.  Only local
 * POSIX files are implemented; there is no D-Bus/portal dependency.
 */
#ifndef __DTK_GIO_H__
#define __DTK_GIO_H__

#include <glib.h>
#include <glib-object.h>
#include <gmodule.h>

G_BEGIN_DECLS

#define GIO_AVAILABLE_IN_ALL
#define GIO_AVAILABLE_IN_2_20
#define GIO_AVAILABLE_IN_2_30
#define GIO_AVAILABLE_IN_2_34
#define GIO_AVAILABLE_IN_2_36
#define GIO_AVAILABLE_IN_2_40
#define GIO_AVAILABLE_IN_2_44
#define GIO_AVAILABLE_IN_2_54
#define GIO_AVAILABLE_IN_2_60
#define GIO_AVAILABLE_IN_2_66
#define GIO_AVAILABLE_IN_2_74
#define GIO_AVAILABLE_IN_2_80
#define GIO_DEPRECATED_IN_2_62_FOR(f)
#define GIO_DEPRECATED_TYPE_IN_2_60
#define GIO_AVAILABLE_ENUMERATOR_IN_2_74
#define GIO_AVAILABLE_ENUMERATOR_IN_2_80
#define GIO_AVAILABLE_TYPE_IN_2_66
#ifndef G_GNUC_FLAG_ENUM
#define G_GNUC_FLAG_ENUM
#endif

/**
 * SECTION:gio
 * @title: GIO
 * @short_description: Local files, streams, actions, menus, applications and sockets
 *
 * DTK provides a compact subset of GIO 2.90: GIO errors, GTask/GCancellable/GAsyncResult, local POSIX GFile and GFileInfo, streams, GAction/GActionGroup/GActionMap, GMenuModel/GMenu/GMenuItem, GListModel/GListStore list models, GIcon/GFileIcon, GApplication and GApplicationCommandLine with local single-process semantics, in-memory streams, Unix/IPv4/IPv6 sockets, GSettings with XML/compiled schema loading and memory/keyfile backends, and an inotify-based GFileMonitor. GSubprocess/GSubprocessLauncher provide POSIX process spawning. There is no D-Bus, dconf, GAppInfo, portals, GIOChannel or proxy negotiation; an optional GnuTLS TLS backend is disabled by default (-Dtls=gnutls|auto).
 */
/**
 * SECTION:gio-errors
 * @title: GIO Errors
 * @short_description: GIO error domains and error codes
 *
 * GIOErrorEnum enumerates error conditions independent of the underlying POSIX errno values. g_io_error_from_errno() maps errno values to the closest GIO error code.
 */
/* --- errors --- */
/**
 * GIOErrorEnum:
 * @G_IO_ERROR_FAILED: A generic I/O error occurred.
 * @G_IO_ERROR_NOT_FOUND: The requested file or resource was not found.
 * @G_IO_ERROR_EXISTS: The file or resource already exists.
 * @G_IO_ERROR_IS_DIRECTORY: The path is a directory.
 * @G_IO_ERROR_NOT_DIRECTORY: The path is not a directory.
 * @G_IO_ERROR_NOT_EMPTY: The directory is not empty.
 * @G_IO_ERROR_NOT_REGULAR_FILE: The path is not a regular file.
 * @G_IO_ERROR_NOT_SYMBOLIC_LINK: The path is not a symbolic link.
 * @G_IO_ERROR_NOT_MOUNTABLE_FILE: The path is not a mountable file.
 * @G_IO_ERROR_FILENAME_TOO_LONG: The filename is too long.
 * @G_IO_ERROR_INVALID_FILENAME: The filename is invalid.
 * @G_IO_ERROR_TOO_MANY_LINKS: Too many hard links exist.
 * @G_IO_ERROR_NO_SPACE: No space left on the device.
 * @G_IO_ERROR_INVALID_ARGUMENT: An invalid argument was given.
 * @G_IO_ERROR_PERMISSION_DENIED: Permission was denied.
 * @G_IO_ERROR_NOT_SUPPORTED: The operation is not supported.
 * @G_IO_ERROR_NOT_MOUNTED: The location is not mounted.
 * @G_IO_ERROR_ALREADY_MOUNTED: The location is already mounted.
 * @G_IO_ERROR_CLOSED: The stream is closed.
 * @G_IO_ERROR_CANCELLED: The operation was cancelled.
 * @G_IO_ERROR_PENDING: The operation is already pending.
 * @G_IO_ERROR_READ_ONLY: The file is read-only.
 * @G_IO_ERROR_CANT_CREATE_BACKUP: A backup file could not be created.
 * @G_IO_ERROR_WRONG_ETAG: The entity tag did not match.
 * @G_IO_ERROR_TIMED_OUT: The operation timed out.
 * @G_IO_ERROR_WOULD_RECURSE: Recursion was detected.
 * @G_IO_ERROR_BUSY: The resource is busy.
 * @G_IO_ERROR_WOULD_BLOCK: The operation would block.
 * @G_IO_ERROR_HOST_NOT_FOUND: The host was not found.
 * @G_IO_ERROR_WOULD_MERGE: Merging would be required.
 * @G_IO_ERROR_FAILED_HANDLED: The error was handled internally.
 * @G_IO_ERROR_TOO_MANY_OPEN_FILES: Too many open files.
 * @G_IO_ERROR_NOT_INITIALIZED: The subsystem is not initialized.
 * @G_IO_ERROR_ADDRESS_IN_USE: The address is already in use.
 * @G_IO_ERROR_PARTIAL_INPUT: Incomplete input data.
 * @G_IO_ERROR_INVALID_DATA: Invalid data was encountered.
 * @G_IO_ERROR_DBUS_ERROR: A D-Bus error occurred.
 * @G_IO_ERROR_HOST_UNREACHABLE: The host is unreachable.
 * @G_IO_ERROR_NETWORK_UNREACHABLE: The network is unreachable.
 * @G_IO_ERROR_CONNECTION_REFUSED: The connection was refused.
 * @G_IO_ERROR_PROXY_FAILED: The proxy operation failed.
 * @G_IO_ERROR_PROXY_AUTH_FAILED: Proxy authentication failed.
 * @G_IO_ERROR_PROXY_NEED_AUTH: Proxy authentication is required.
 * @G_IO_ERROR_PROXY_NOT_ALLOWED: Proxy use is not allowed.
 * @G_IO_ERROR_BROKEN_PIPE: The connection pipe was broken.
 * @G_IO_ERROR_CONNECTION_CLOSED: Alias for %G_IO_ERROR_BROKEN_PIPE.
 * @G_IO_ERROR_NOT_CONNECTED: The socket is not connected.
 * @G_IO_ERROR_MESSAGE_TOO_LARGE: The message exceeds the maximum size.
 * @G_IO_ERROR_NO_SUCH_DEVICE: No such device.
 * @G_IO_ERROR_DESTINATION_UNSET: The destination was not set.
 *
 * Error codes returned by GIO operations.
 */
typedef enum {
	G_IO_ERROR_FAILED,
	G_IO_ERROR_NOT_FOUND,
	G_IO_ERROR_EXISTS,
	G_IO_ERROR_IS_DIRECTORY,
	G_IO_ERROR_NOT_DIRECTORY,
	G_IO_ERROR_NOT_EMPTY,
	G_IO_ERROR_NOT_REGULAR_FILE,
	G_IO_ERROR_NOT_SYMBOLIC_LINK,
	G_IO_ERROR_NOT_MOUNTABLE_FILE,
	G_IO_ERROR_FILENAME_TOO_LONG,
	G_IO_ERROR_INVALID_FILENAME,
	G_IO_ERROR_TOO_MANY_LINKS,
	G_IO_ERROR_NO_SPACE,
	G_IO_ERROR_INVALID_ARGUMENT,
	G_IO_ERROR_PERMISSION_DENIED,
	G_IO_ERROR_NOT_SUPPORTED,
	G_IO_ERROR_NOT_MOUNTED,
	G_IO_ERROR_ALREADY_MOUNTED,
	G_IO_ERROR_CLOSED,
	G_IO_ERROR_CANCELLED,
	G_IO_ERROR_PENDING,
	G_IO_ERROR_READ_ONLY,
	G_IO_ERROR_CANT_CREATE_BACKUP,
	G_IO_ERROR_WRONG_ETAG,
	G_IO_ERROR_TIMED_OUT,
	G_IO_ERROR_WOULD_RECURSE,
	G_IO_ERROR_BUSY,
	G_IO_ERROR_WOULD_BLOCK,
	G_IO_ERROR_HOST_NOT_FOUND,
	G_IO_ERROR_WOULD_MERGE,
	G_IO_ERROR_FAILED_HANDLED,
	G_IO_ERROR_TOO_MANY_OPEN_FILES,
	G_IO_ERROR_NOT_INITIALIZED,
	G_IO_ERROR_ADDRESS_IN_USE,
	G_IO_ERROR_PARTIAL_INPUT,
	G_IO_ERROR_INVALID_DATA,
	G_IO_ERROR_DBUS_ERROR,
	G_IO_ERROR_HOST_UNREACHABLE,
	G_IO_ERROR_NETWORK_UNREACHABLE,
	G_IO_ERROR_CONNECTION_REFUSED,
	G_IO_ERROR_PROXY_FAILED,
	G_IO_ERROR_PROXY_AUTH_FAILED,
	G_IO_ERROR_PROXY_NEED_AUTH,
	G_IO_ERROR_PROXY_NOT_ALLOWED,
	G_IO_ERROR_BROKEN_PIPE,
	G_IO_ERROR_CONNECTION_CLOSED = G_IO_ERROR_BROKEN_PIPE,
	G_IO_ERROR_NOT_CONNECTED,
	G_IO_ERROR_MESSAGE_TOO_LARGE,
	G_IO_ERROR_NO_SUCH_DEVICE,
	G_IO_ERROR_DESTINATION_UNSET
} GIOErrorEnum;

#ifndef DTK_GIO_SYSTEM_CORE
/**
 * GIOError:
 * @G_IO_ERROR_NONE: No error.
 * @G_IO_ERROR_AGAIN: Try again.
 * @G_IO_ERROR_INVAL: Invalid argument.
 * @G_IO_ERROR_UNKNOWN: Unknown error.
 *
 * Error codes returned by GIOChannel operations.
 */
typedef enum {
	G_IO_ERROR_NONE,
	G_IO_ERROR_AGAIN,
	G_IO_ERROR_INVAL,
	G_IO_ERROR_UNKNOWN
} GIOError;

/**
 * GIOChannelError:
 * @G_IO_CHANNEL_ERROR_FBIG: File too large.
 * @G_IO_CHANNEL_ERROR_INVAL: Invalid argument.
 * @G_IO_CHANNEL_ERROR_IO: I/O error.
 * @G_IO_CHANNEL_ERROR_ISDIR: Is a directory.
 * @G_IO_CHANNEL_ERROR_NOSPC: No space left on device.
 * @G_IO_CHANNEL_ERROR_NXIO: No such device or address.
 * @G_IO_CHANNEL_ERROR_OVERFLOW: Overflow.
 * @G_IO_CHANNEL_ERROR_PIPE: Broken pipe.
 * @G_IO_CHANNEL_ERROR_FAILED: Generic failure.
 *
 * Error codes returned by GIOChannel operations.
 */
typedef enum {
	G_IO_CHANNEL_ERROR_FBIG,
	G_IO_CHANNEL_ERROR_INVAL,
	G_IO_CHANNEL_ERROR_IO,
	G_IO_CHANNEL_ERROR_ISDIR,
	G_IO_CHANNEL_ERROR_NOSPC,
	G_IO_CHANNEL_ERROR_NXIO,
	G_IO_CHANNEL_ERROR_OVERFLOW,
	G_IO_CHANNEL_ERROR_PIPE,
	G_IO_CHANNEL_ERROR_FAILED
} GIOChannelError;
#endif


/**
 * G_IO_ERROR:
 *
 * Returns the quark for the GIO error domain.
 */
#define G_IO_ERROR (g_io_error_quark())
/**
 * g_io_error_quark:
 *
 * Returns the #GQuark for the GIO error domain.
 *
 * Returns: the #GQuark.
 */
_GLIB_EXTERN GQuark g_io_error_quark(void);
/**
 * g_io_error_from_errno:
 * @error: return location for a #GError, or %NULL.
 *
 * Maps an errno value to a #GIOErrorEnum code.
 *
 * Returns: the corresponding #GIOErrorEnum value.
 */
_GLIB_EXTERN GIOErrorEnum g_io_error_from_errno(gint error);

/**
 * SECTION:gio-async
 * @title: Asynchronous Primitives
 * @short_description: GCancellable, GAsyncResult and GTask
 *
 * Asynchronous operations use GCancellable for cancellation, GAsyncResult for completion results and GTask to deliver results and errors to callbacks in the GMainContext captured at task creation.
 */
/* --- async primitives --- */
typedef struct _GAsyncResult GAsyncResult;
typedef struct _GAsyncResultIface GAsyncResultIface;
typedef struct _GTask GTask;
typedef struct _GTaskClass GTaskClass;
typedef struct _GCancellable GCancellable;
typedef struct _GCancellableClass GCancellableClass;
/**
 * GAsyncReadyCallback:
 * @source_object: the source object, or %NULL.
 * @res: the #GAsyncResult.
 * @data: the data pointer.
 *
 * Specifies the type of a callback invoked when an asynchronous operation completes.
 */
typedef void (*GAsyncReadyCallback)(GObject *source_object, GAsyncResult *res,
				    gpointer data);

/**
 * G_IO_PRIORITY_DEFAULT:
 *
 * Default I/O priority for asynchronous operations.
 */
#define G_IO_PRIORITY_DEFAULT 0

/* GCancellable */
/**
 * G_TYPE_CANCELLABLE:
 *
 * The #GType identifier for #GCancellable.
 */
#define G_TYPE_CANCELLABLE (g_cancellable_get_type())
/**
 * G_CANCELLABLE:
 * @obj: the object pointer.
 *
 * Macro or constant for CANCELLABLE.
 */
#define G_CANCELLABLE(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_CANCELLABLE, GCancellable))
/**
 * G_IS_CANCELLABLE:
 * @obj: the object pointer.
 *
 * Checks whether the given pointer is a #GCancellable instance.
 */
#define G_IS_CANCELLABLE(obj) G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_CANCELLABLE)
/**
 * G_CANCELLABLE_CLASS:
 * @klass: the class structure.
 *
 * Casts the given pointer to #GCancellableClass.
 */
#define G_CANCELLABLE_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_CAST((klass), G_TYPE_CANCELLABLE, GCancellableClass))
/**
 * G_IS_CANCELLABLE_CLASS:
 * @klass: the class structure.
 *
 * Checks whether the given pointer is a #GCancellableClass. class.
 */
#define G_IS_CANCELLABLE_CLASS(klass) G_TYPE_CHECK_CLASS_TYPE((klass), G_TYPE_CANCELLABLE)
/**
 * G_CANCELLABLE_GET_CLASS:
 * @obj: the object pointer.
 *
 * Casts the given pointer to #GCancellableGetClass.
 */
#define G_CANCELLABLE_GET_CLASS(obj) \
	(G_TYPE_INSTANCE_GET_CLASS((obj), G_TYPE_CANCELLABLE, GCancellableClass))
/**
 * GCancellable:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GCancellable instance structure allows cancelling asynchronous operations.
 */
struct _GCancellable {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GCancellableClass:
 * @parent_class: the parent class structure
 *
 * The #GCancellableClass class structure.
 */
struct _GCancellableClass {
	GObjectClass parent_class;
};
/**
 * g_cancellable_get_type:
 *
 * Returns the #GType of #GCancellable.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_cancellable_get_type(void);
/**
 * g_cancellable_new:
 *
 * Creates a new #GCancellable.
 *
 * Returns: (transfer full): a newly allocated #GCancellable.
 */
_GLIB_EXTERN GCancellable *g_cancellable_new(void);
/**
 * g_cancellable_is_cancelled:
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 *
 * Checks whether @cancellable has been cancelled.
 *
 * Returns: `TRUE` if @cancellable has been cancelled.
 */
_GLIB_EXTERN gboolean g_cancellable_is_cancelled(GCancellable *cancellable);
/**
 * g_cancellable_set_error_if_cancelled:
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Sets a cancelled #GError on @error if @cancellable is cancelled.
 *
 * Returns: `TRUE` if a cancelled error was set.
 */
_GLIB_EXTERN gboolean g_cancellable_set_error_if_cancelled(GCancellable *cancellable,
							    GError **error);
/**
 * g_cancellable_cancel:
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 *
 * Cancels @cancellable and emits ::cancelled.
 */
_GLIB_EXTERN void g_cancellable_cancel(GCancellable *cancellable);
/**
 * g_cancellable_reset:
 * @cancellable: a #GCancellable, or %NULL.
 *
 * Resets @cancellable to the uncancelled state.
 */
_GLIB_EXTERN void g_cancellable_reset(GCancellable *cancellable);
/**
 * g_cancellable_connect:
 * @cancellable: a #GCancellable, or %NULL.
 * @callback: the callback function.
 * @data: (nullable): data passed to the callback.
 * @data_destroy: (nullable): destroy notifier for @data, or %NULL.
 *
 * Connects a callback to the ::cancelled signal of @cancellable.
 *
 * Returns: the handler ID.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gulong g_cancellable_connect(GCancellable *cancellable, GCallback callback,
					  gpointer data, GDestroyNotify data_destroy);
/**
 * g_cancellable_disconnect:
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @handler_id: the handler ID.
 *
 * Disconnects a callback from @cancellable.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_cancellable_disconnect(GCancellable *cancellable, gulong handler_id);
/**
 * g_cancellable_get_current:
 *
 * Returns the thread-local current #GCancellable.
 *
 * Returns: (transfer none nullable): a #GCancellable, or %NULL.
 */
_GLIB_EXTERN GCancellable *g_cancellable_get_current(void);
/**
 * g_cancellable_push_current:
 * @cancellable: a #GCancellable, or %NULL.
 *
 * Pushes @cancellable as the thread-local current cancellable.
 */
_GLIB_EXTERN void g_cancellable_push_current(GCancellable *cancellable);
/**
 * g_cancellable_pop_current:
 * @cancellable: a #GCancellable, or %NULL.
 *
 * Pops @cancellable from the thread-local cancellable stack.
 */
_GLIB_EXTERN void g_cancellable_pop_current(GCancellable *cancellable);

/* GAsyncResult */
/**
 * G_TYPE_ASYNC_RESULT:
 *
 * The #GType identifier for #GAsyncResult.
 */
#define G_TYPE_ASYNC_RESULT (g_async_result_get_type())
/**
 * G_ASYNC_RESULT:
 * @obj: the object pointer.
 *
 * Macro or constant for ASYNC RESULT.
 */
#define G_ASYNC_RESULT(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_ASYNC_RESULT, GAsyncResult))
/**
 * G_IS_ASYNC_RESULT:
 * @obj: the object pointer.
 *
 * Checks whether the given pointer is a #GAsyncResult instance.
 */
#define G_IS_ASYNC_RESULT(obj) G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_ASYNC_RESULT)
/**
 * G_ASYNC_RESULT_GET_IFACE:
 * @obj: the object pointer.
 *
 * Returns the #GAsyncResultIface of @obj.
 */
#define G_ASYNC_RESULT_GET_IFACE(obj) \
	(G_TYPE_INSTANCE_GET_INTERFACE((obj), G_TYPE_ASYNC_RESULT, GAsyncResultIface))
struct _GAsyncResultIface {
	GTypeInterface g_iface;
	gpointer (*get_user_data)(GAsyncResult *res);
	GObject *(*get_source_object)(GAsyncResult *res);
	gboolean (*is_tagged)(GAsyncResult *res, gpointer source_tag);
};
/**
 * g_async_result_get_type:
 *
 * Returns the #GType of #GAsyncResult.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_async_result_get_type(void);
/**
 * g_async_result_get_user_data:
 * @res: a #GAsyncResult.
 *
 * Returns the user data of @res.
 *
 * Returns: the requested pointer, or %NULL.
 */
_GLIB_EXTERN gpointer g_async_result_get_user_data(GAsyncResult *res);
/**
 * g_async_result_get_source_object:
 * @res: a #GAsyncResult.
 *
 * Returns a reference to the source object of @res.
 *
 * Returns: (transfer full nullable): a newly allocated #GObject, or %NULL.
 */
_GLIB_EXTERN GObject *g_async_result_get_source_object(GAsyncResult *res);
/**
 * g_async_result_is_tagged:
 * @res: a #GAsyncResult.
 * @source_tag: (nullable): an arbitrary tag identifying the source of the error.
 *
 * Checks whether @res carries @source_tag.
 *
 * Returns: `TRUE` if @res matches @source_tag.
 *
 * Since: 2.34
 */
_GLIB_EXTERN gboolean g_async_result_is_tagged(GAsyncResult *res, gpointer source_tag);
/**
 * g_async_result_legacy_propagate_error:
 * @res: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Propagates an error from @res to @error.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.34
 */
_GLIB_EXTERN gboolean g_async_result_legacy_propagate_error(GAsyncResult *res, GError **error);

/* GTask */
/**
 * G_TYPE_TASK:
 *
 * The #GType identifier for #GTask.
 */
#define G_TYPE_TASK (g_task_get_type())
/**
 * G_TASK:
 * @o: the object pointer.
 *
 * Macro or constant for TASK.
 */
#define G_TASK(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_TASK, GTask))
/**
 * G_TASK_CLASS:
 * @k: the class structure.
 *
 * Casts the given pointer to #GTaskClass.
 */
#define G_TASK_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_TASK, GTaskClass))
/**
 * G_IS_TASK:
 * @o: the object pointer.
 *
 * Checks whether the given pointer is a #GTask instance.
 */
#define G_IS_TASK(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_TASK)
/**
 * G_IS_TASK_CLASS:
 * @k: the class structure.
 *
 * Checks whether the given pointer is a #GTaskClass. class.
 */
#define G_IS_TASK_CLASS(k) G_TYPE_CHECK_CLASS_TYPE((k), G_TYPE_TASK)
/**
 * G_TASK_GET_CLASS:
 * @o: the object pointer.
 *
 * Casts the given pointer to #GTaskGetClass.
 */
#define G_TASK_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_TASK, GTaskClass))
/**
 * GTask:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GTask instance structure represents a single asynchronous operation.
 */
struct _GTask {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GTaskClass:
 * @parent_class: the parent class structure
 *
 * The #GTaskClass class structure.
 */
struct _GTaskClass {
	GObjectClass parent_class;
};
/**
 * GTaskThreadFunc:
 * @task: the #GTask.
 * @source_object: the source object, or %NULL.
 * @task_data: the task data set with g_task_set_task_data().
 * @cancellable: the #GCancellable, or %NULL.
 *
 * Specifies the type of a function executed in a worker thread by #GTask.
 */
typedef void (*GTaskThreadFunc)(GTask *task, gpointer source_object, gpointer task_data,
				GCancellable *cancellable);
/**
 * g_task_get_type:
 *
 * Returns the #GType of #GTask.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_task_get_type(void);
/**
 * g_task_new:
 * @source_object: (nullable): the source object for the async result, or %NULL.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @callback_data: (nullable): user data passed to @callback.
 *
 * Creates a new #GTask for an asynchronous operation.
 *
 * Returns: (transfer full): a newly allocated #GTask.
 *
 * Since: 2.36
 */
_GLIB_EXTERN GTask *g_task_new(gpointer source_object, GCancellable *cancellable,
			       GAsyncReadyCallback callback, gpointer callback_data);
/**
 * g_task_report_error:
 * @source_object: (nullable): the source object for the async result, or %NULL.
 * @callback: (nullable): the callback function.
 * @callback_data: (nullable): user data passed to @callback.
 * @source_tag: (nullable): an arbitrary tag identifying the source of the error.
 * @error: (transfer full): the #GError to report.
 *
 * Reports an error to an async callback via a temporary #GTask.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_task_report_error(gpointer source_object, GAsyncReadyCallback callback,
				      gpointer callback_data, gpointer source_tag,
				      GError *error);
/**
 * g_task_report_new_error:
 * @source_object: (nullable): the source object for the async result, or %NULL.
 * @callback: (nullable): the callback function.
 * @callback_data: (nullable): user data passed to @callback.
 * @source_tag: (nullable): an arbitrary tag identifying the source of the error.
 * @domain: a #GQuark error domain.
 * @code: an error code.
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Creates and reports a new error to an async callback.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_task_report_new_error(gpointer source_object, GAsyncReadyCallback callback,
					  gpointer callback_data, gpointer source_tag,
					  GQuark domain, gint code, const char *format, ...)
	G_GNUC_PRINTF(7, 8);
/**
 * g_task_set_task_data:
 * @task: a #GTask.
 * @task_data: (nullable): the task data.
 * @task_data_destroy: (nullable): a #GDestroyNotify.
 *
 * Sets task-specific data with an optional destroy notifier.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_task_set_task_data(GTask *task, gpointer task_data,
				       GDestroyNotify task_data_destroy);
/**
 * g_task_set_priority:
 * @task: a #GTask.
 * @priority: the priority of the source.
 *
 * Sets the priority of @task.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_task_set_priority(GTask *task, gint priority);
/**
 * g_task_set_check_cancellable:
 * @task: a #GTask.
 * @check_cancellable: a boolean flag.
 *
 * Sets whether @task checks cancellation before completing.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_task_set_check_cancellable(GTask *task, gboolean check_cancellable);
_GLIB_EXTERN gboolean g_task_set_return_on_cancel(GTask *task, gboolean return_on_cancel);
_GLIB_EXTERN gboolean g_task_get_return_on_cancel(GTask *task);
/**
 * g_task_set_source_tag:
 * @task: a #GTask.
 * @source_tag: (nullable): an arbitrary tag identifying the source of the error.
 *
 * Sets the source tag of @task.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_task_set_source_tag(GTask *task, gpointer source_tag);
/**
 * g_task_set_name:
 * @task: a #GTask.
 * @name: (nullable): a name.
 *
 * Sets the human-readable name of @task.
 *
 * Since: 2.60
 */
_GLIB_EXTERN void g_task_set_name(GTask *task, const gchar *name);
/**
 * g_task_set_static_name:
 * @task: a #GTask.
 * @name: (nullable): a name.
 *
 * Sets a static human-readable name for @task.
 *
 * Since: 2.76
 */
_GLIB_EXTERN void g_task_set_static_name(GTask *task, const gchar *name);
/**
 * g_task_get_source_object:
 * @task: a #GTask.
 *
 * Returns the source object of @task.
 *
 * Returns: the source object, or %NULL.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gpointer g_task_get_source_object(GTask *task);
/**
 * g_task_get_task_data:
 * @task: a #GTask.
 *
 * Returns the task data of @task.
 *
 * Returns: the task data, or %NULL.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gpointer g_task_get_task_data(GTask *task);
/**
 * g_task_get_priority:
 * @task: a #GTask.
 *
 * Returns the priority of @task.
 *
 * Returns: the task priority.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gint g_task_get_priority(GTask *task);
/**
 * g_task_get_context:
 * @task: a #GTask.
 *
 * Returns the #GMainContext of @task.
 *
 * Returns: (transfer none): a #GMainContext.
 *
 * Since: 2.36
 */
_GLIB_EXTERN GMainContext *g_task_get_context(GTask *task);
/**
 * g_task_get_cancellable:
 * @task: a #GTask.
 *
 * Returns the #GCancellable of @task.
 *
 * Returns: (transfer none nullable): a #GCancellable, or %NULL.
 *
 * Since: 2.36
 */
_GLIB_EXTERN GCancellable *g_task_get_cancellable(GTask *task);
/**
 * g_task_get_check_cancellable:
 * @task: a #GTask.
 *
 * Returns whether @task checks cancellation.
 *
 * Returns: `TRUE` if cancellation is checked.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gboolean g_task_get_check_cancellable(GTask *task);
/**
 * g_task_get_source_tag:
 * @task: a #GTask.
 *
 * Returns the source tag of @task.
 *
 * Returns: the source tag, or %NULL.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gpointer g_task_get_source_tag(GTask *task);
/**
 * g_task_get_name:
 * @task: a #GTask.
 *
 * Returns the name of @task.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 *
 * Since: 2.60
 */
_GLIB_EXTERN const gchar *g_task_get_name(GTask *task);
/**
 * g_task_is_valid:
 * @result: the result.
 * @source_object: (nullable): the source object for the async result, or %NULL.
 *
 * Checks whether @result is a valid #GTask for @source_object.
 *
 * Returns: `TRUE` if @result is a valid #GTask for @source_object.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gboolean g_task_is_valid(gpointer result, gpointer source_object);
/**
 * g_task_run_in_thread:
 * @task: a #GTask.
 * @task_func: the function to run in the worker thread.
 *
 * Runs @task_func in a worker thread.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_task_run_in_thread(GTask *task, GTaskThreadFunc task_func);
/**
 * g_task_run_in_thread_sync:
 * @task: a #GTask.
 * @task_func: the function to run in the worker thread.
 *
 * Runs @task_func in a worker thread and waits for completion.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_task_run_in_thread_sync(GTask *task, GTaskThreadFunc task_func);
/**
 * g_task_return_pointer:
 * @task: a #GTask.
 * @result: (nullable) (transfer full): the result.
 * @result_destroy: (nullable): a #GDestroyNotify.
 *
 * Completes @task with a pointer result.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_task_return_pointer(GTask *task, gpointer result,
					GDestroyNotify result_destroy);
/**
 * g_task_return_boolean:
 * @task: a #GTask.
 * @result: a boolean flag.
 *
 * Completes @task with a boolean result.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_task_return_boolean(GTask *task, gboolean result);
/**
 * g_task_return_int:
 * @task: a #GTask.
 * @result: the result.
 *
 * Completes @task with an integer result.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_task_return_int(GTask *task, gssize result);
/**
 * g_task_return_error:
 * @task: a #GTask.
 * @error: (transfer full): return location for a #GError, or %NULL.
 *
 * Completes @task with @error.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_task_return_error(GTask *task, GError *error);
/**
 * g_task_return_prefixed_error:
 * @task: a #GTask.
 * @error: (transfer full): the #GError to report.
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Completes @task with an error prefixed by a formatted message.
 *
 * Since: 2.80
 */
_GLIB_EXTERN void g_task_return_prefixed_error(GTask *task, GError *error,
					       const char *format, ...) G_GNUC_PRINTF(3, 4);
/**
 * g_task_return_new_error:
 * @task: a #GTask.
 * @domain: a #GQuark error domain.
 * @code: an error code.
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Completes @task with a newly created error.
 *
 * Since: 2.36
 */
_GLIB_EXTERN void g_task_return_new_error(GTask *task, GQuark domain, gint code,
					  const char *format, ...) G_GNUC_PRINTF(4, 5);
/**
 * g_task_return_new_error_literal:
 * @task: a #GTask.
 * @domain: a #GQuark error domain.
 * @code: an error code.
 * @message: the error message.
 *
 * Completes @task with a newly created error message.
 *
 * Since: 2.80
 */
_GLIB_EXTERN void g_task_return_new_error_literal(GTask *task, GQuark domain, gint code,
						  const char *message);
/**
 * g_task_return_error_if_cancelled:
 * @task: a #GTask.
 *
 * Completes @task with a cancelled error if cancelled.
 *
 * Returns: `TRUE` if a cancelled error was returned.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gboolean g_task_return_error_if_cancelled(GTask *task);
/**
 * g_task_propagate_pointer:
 * @task: a #GTask.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Propagates a pointer result from @task.
 *
 * Returns: the propagated pointer result, or %NULL.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gpointer g_task_propagate_pointer(GTask *task, GError **error);
/**
 * g_task_propagate_boolean:
 * @task: a #GTask.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Propagates a boolean result from @task.
 *
 * Returns: `TRUE` if the task completed successfully.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gboolean g_task_propagate_boolean(GTask *task, GError **error);
/**
 * g_task_propagate_int:
 * @task: a #GTask.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Propagates an integer result from @task.
 *
 * Returns: the propagated integer result, or -1 on error.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gssize g_task_propagate_int(GTask *task, GError **error);
/**
 * g_task_had_error:
 * @task: a #GTask.
 *
 * Checks whether @task completed with an error.
 *
 * Returns: `TRUE` if @task completed with an error.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gboolean g_task_had_error(GTask *task);
/**
 * g_task_get_completed:
 * @task: a #GTask.
 *
 * Checks whether @task has completed.
 *
 * Returns: `TRUE` if @task has completed.
 *
 * Since: 2.44
 */
_GLIB_EXTERN gboolean g_task_get_completed(GTask *task);

/**
 * SECTION:gio-file-info
 * @title: File Information
 * @short_description: File attributes and metadata
 *
 * GFileInfo stores standard file attributes plus a compact custom attribute table. Attribute masks and full upstream metadata are not implemented.
 */
/* --- file info and file types --- */
/**
 * GFileType:
 * @G_FILE_TYPE_UNKNOWN: The file type is unknown.
 * @G_FILE_TYPE_REGULAR: A regular file.
 * @G_FILE_TYPE_DIRECTORY: A directory.
 * @G_FILE_TYPE_SYMBOLIC_LINK: A symbolic link.
 * @G_FILE_TYPE_SPECIAL: A special file such as a device or FIFO.
 * @G_FILE_TYPE_SHORTCUT: A desktop shortcut.
 * @G_FILE_TYPE_MOUNTABLE: A mountable location.
 *
 * The type of a file as reported by #GFileInfo.
 */
typedef enum {
	G_FILE_TYPE_UNKNOWN = 0,
	G_FILE_TYPE_REGULAR,
	G_FILE_TYPE_DIRECTORY,
	G_FILE_TYPE_SYMBOLIC_LINK,
	G_FILE_TYPE_SPECIAL,
	G_FILE_TYPE_SHORTCUT,
	G_FILE_TYPE_MOUNTABLE
} GFileType;

/**
 * GFileQueryInfoFlags:
 * @G_FILE_QUERY_INFO_NONE: No flags are set.
 * @G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS: Do not follow symbolic links.
 *
 * Flags controlling how file information is queried.
 */
typedef enum {
	G_FILE_QUERY_INFO_NONE = 0,
	G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS = (1 << 0)
} GFileQueryInfoFlags;

/**
 * GFileCreateFlags:
 * @G_FILE_CREATE_NONE: No flags are set.
 * @G_FILE_CREATE_PRIVATE: Create the file with private permissions.
 * @G_FILE_CREATE_REPLACE_DESTINATION: Replace any existing destination.
 *
 * Flags controlling how a file is created.
 */
typedef enum {
	G_FILE_CREATE_NONE = 0,
	G_FILE_CREATE_PRIVATE = (1 << 0),
	G_FILE_CREATE_REPLACE_DESTINATION = (1 << 1)
} GFileCreateFlags;

/**
 * GFileCopyFlags:
 * @G_FILE_COPY_NONE: No flags are set.
 * @G_FILE_COPY_OVERWRITE: Overwrite an existing destination.
 * @G_FILE_COPY_BACKUP: Create a backup of the destination.
 * @G_FILE_COPY_NOFOLLOW_SYMLINKS: Do not follow symbolic links.
 * @G_FILE_COPY_ALL_METADATA: Copy all available metadata.
 * @G_FILE_COPY_NO_FALLBACK_FOR_MOVE: Do not fall back to copy and delete for moves.
 * @G_FILE_COPY_TARGET_DEFAULT_PERMS: Give the target default permissions.
 * @G_FILE_COPY_TARGET_DEFAULT_MODIFIED_TIME: Use the current time for the target modified time.
 *
 * Flags controlling how a file is copied or moved.
 */
typedef enum {
	G_FILE_COPY_NONE = 0,
	G_FILE_COPY_OVERWRITE = (1 << 0),
	G_FILE_COPY_BACKUP = (1 << 1),
	G_FILE_COPY_NOFOLLOW_SYMLINKS = (1 << 2),
	G_FILE_COPY_ALL_METADATA = (1 << 3),
	G_FILE_COPY_NO_FALLBACK_FOR_MOVE = (1 << 4),
	G_FILE_COPY_TARGET_DEFAULT_PERMS = (1 << 5),
	G_FILE_COPY_TARGET_DEFAULT_MODIFIED_TIME = (1 << 6)
} GFileCopyFlags;

/**
 * GFileAttributeType:
 * @G_FILE_ATTRIBUTE_TYPE_INVALID: The attribute has an invalid type.
 * @G_FILE_ATTRIBUTE_TYPE_STRING: A string value.
 * @G_FILE_ATTRIBUTE_TYPE_BYTE_STRING: A byte string value.
 * @G_FILE_ATTRIBUTE_TYPE_BOOLEAN: A boolean value.
 * @G_FILE_ATTRIBUTE_TYPE_UINT32: An unsigned 32-bit integer value.
 * @G_FILE_ATTRIBUTE_TYPE_INT32: A signed 32-bit integer value.
 * @G_FILE_ATTRIBUTE_TYPE_UINT64: An unsigned 64-bit integer value.
 * @G_FILE_ATTRIBUTE_TYPE_INT64: A signed 64-bit integer value.
 * @G_FILE_ATTRIBUTE_TYPE_OBJECT: A #GObject value.
 * @G_FILE_ATTRIBUTE_TYPE_STRINGV: A %NULL-terminated string array value.
 *
 * The data type of a #GFileInfo attribute.
 */
typedef enum {
	G_FILE_ATTRIBUTE_TYPE_INVALID = 0,
	G_FILE_ATTRIBUTE_TYPE_STRING,
	G_FILE_ATTRIBUTE_TYPE_BYTE_STRING,
	G_FILE_ATTRIBUTE_TYPE_BOOLEAN,
	G_FILE_ATTRIBUTE_TYPE_UINT32,
	G_FILE_ATTRIBUTE_TYPE_INT32,
	G_FILE_ATTRIBUTE_TYPE_UINT64,
	G_FILE_ATTRIBUTE_TYPE_INT64,
	G_FILE_ATTRIBUTE_TYPE_OBJECT,
	G_FILE_ATTRIBUTE_TYPE_STRINGV
} GFileAttributeType;

/**
 * GFileAttributeStatus:
 * @G_FILE_ATTRIBUTE_STATUS_UNSET: The attribute value has not been set.
 * @G_FILE_ATTRIBUTE_STATUS_SET: The attribute value is set.
 * @G_FILE_ATTRIBUTE_STATUS_ERROR_SETTING: Setting the attribute failed.
 *
 * The status of a #GFileInfo attribute.
 */
typedef enum {
	G_FILE_ATTRIBUTE_STATUS_UNSET = 0,
	G_FILE_ATTRIBUTE_STATUS_SET,
	G_FILE_ATTRIBUTE_STATUS_ERROR_SETTING
} GFileAttributeStatus;

/**
 * G_FILE_ATTRIBUTE_STANDARD_TYPE:
 *
 * File attribute name for STANDARD TYPE.
 */
#define G_FILE_ATTRIBUTE_STANDARD_TYPE "standard::type"
/**
 * G_FILE_ATTRIBUTE_STANDARD_IS_HIDDEN:
 *
 * File attribute name for STANDARD IS HIDDEN.
 */
#define G_FILE_ATTRIBUTE_STANDARD_IS_HIDDEN "standard::is-hidden"
/**
 * G_FILE_ATTRIBUTE_STANDARD_IS_BACKUP:
 *
 * File attribute name for STANDARD IS BACKUP.
 */
#define G_FILE_ATTRIBUTE_STANDARD_IS_BACKUP "standard::is-backup"
/**
 * G_FILE_ATTRIBUTE_STANDARD_IS_SYMLINK:
 *
 * File attribute name for STANDARD IS SYMLINK.
 */
#define G_FILE_ATTRIBUTE_STANDARD_IS_SYMLINK "standard::is-symlink"
/**
 * G_FILE_ATTRIBUTE_STANDARD_IS_VIRTUAL:
 *
 * File attribute name for STANDARD IS VIRTUAL.
 */
#define G_FILE_ATTRIBUTE_STANDARD_IS_VIRTUAL "standard::is-virtual"
/**
 * G_FILE_ATTRIBUTE_STANDARD_NAME:
 *
 * File attribute name for STANDARD NAME.
 */
#define G_FILE_ATTRIBUTE_STANDARD_NAME "standard::name"
/**
 * G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME:
 *
 * File attribute name for STANDARD DISPLAY NAME.
 */
#define G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME "standard::display-name"
/**
 * G_FILE_ATTRIBUTE_STANDARD_EDIT_NAME:
 *
 * File attribute name for STANDARD EDIT NAME.
 */
#define G_FILE_ATTRIBUTE_STANDARD_EDIT_NAME "standard::edit-name"
/**
 * G_FILE_ATTRIBUTE_STANDARD_COPY_NAME:
 *
 * File attribute name for STANDARD COPY NAME.
 */
#define G_FILE_ATTRIBUTE_STANDARD_COPY_NAME "standard::copy-name"
/**
 * G_FILE_ATTRIBUTE_STANDARD_DESCRIPTION:
 *
 * File attribute name for STANDARD DESCRIPTION.
 */
#define G_FILE_ATTRIBUTE_STANDARD_DESCRIPTION "standard::description"
/**
 * G_FILE_ATTRIBUTE_STANDARD_ICON:
 *
 * File attribute name for STANDARD ICON.
 */
#define G_FILE_ATTRIBUTE_STANDARD_ICON "standard::icon"
/**
 * G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE:
 *
 * File attribute name for STANDARD CONTENT TYPE.
 */
#define G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE "standard::content-type"
/**
 * G_FILE_ATTRIBUTE_STANDARD_SIZE:
 *
 * File attribute name for STANDARD SIZE.
 */
#define G_FILE_ATTRIBUTE_STANDARD_SIZE "standard::size"
/**
 * G_FILE_ATTRIBUTE_STANDARD_SYMLINK_TARGET:
 *
 * File attribute name for STANDARD SYMLINK TARGET.
 */
#define G_FILE_ATTRIBUTE_STANDARD_SYMLINK_TARGET "standard::symlink-target"
/**
 * G_FILE_ATTRIBUTE_STANDARD_ETAG:
 *
 * File attribute name for STANDARD ETAG.
 */
#define G_FILE_ATTRIBUTE_STANDARD_ETAG "standard::etag"

typedef struct _GFileInfo GFileInfo;
typedef struct _GFileInfoClass GFileInfoClass;
/**
 * G_TYPE_FILE_INFO:
 *
 * The #GType identifier for #GFileInfo.
 */
#define G_TYPE_FILE_INFO (g_file_info_get_type())
/**
 * G_FILE_INFO:
 * @obj: the object pointer.
 *
 * Macro or constant for FILE INFO.
 */
#define G_FILE_INFO(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_FILE_INFO, GFileInfo))
/**
 * G_IS_FILE_INFO:
 * @obj: the object pointer.
 *
 * Checks whether the given pointer is a #GFileInfo instance.
 */
#define G_IS_FILE_INFO(obj) G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_FILE_INFO)
/**
 * G_FILE_INFO_CLASS:
 * @klass: the class structure.
 *
 * Casts the given pointer to #GFileInfoClass.
 */
#define G_FILE_INFO_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_CAST((klass), G_TYPE_FILE_INFO, GFileInfoClass))
/**
 * G_FILE_INFO_GET_CLASS:
 * @obj: the object pointer.
 *
 * Casts the given pointer to #GFileInfoGetClass.
 */
#define G_FILE_INFO_GET_CLASS(obj) \
	(G_TYPE_INSTANCE_GET_CLASS((obj), G_TYPE_FILE_INFO, GFileInfoClass))
/**
 * GFileInfo:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GFileInfo instance structure holds file attributes.
 */
struct _GFileInfo {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GFileInfoClass:
 * @parent_class: the parent class structure
 *
 * The #GFileInfoClass class structure.
 */
struct _GFileInfoClass {
	GObjectClass parent_class;
};
/**
 * g_file_info_get_type:
 *
 * Returns the #GType of #GFileInfo.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_file_info_get_type(void);
/**
 * g_file_info_has_attribute:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 *
 * Checks whether @info contains @attribute.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_info_has_attribute(GFileInfo *info, const char *attribute);
/**
 * g_file_info_get_attribute_type:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 *
 * Returns the type of @attribute in @info.
 *
 * Returns: the #GFileAttributeType of @attribute.
 */
_GLIB_EXTERN GFileAttributeType g_file_info_get_attribute_type(GFileInfo *info,
							       const char *attribute);
/**
 * g_file_info_get_attribute_status:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 *
 * Returns the status of @attribute in @info.
 *
 * Returns: the #GFileAttributeStatus of @attribute.
 */
_GLIB_EXTERN GFileAttributeStatus g_file_info_get_attribute_status(GFileInfo *info,
								   const char *attribute);
/**
 * g_file_info_get_attribute_string:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 *
 * Returns the string value of @attribute.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 */
_GLIB_EXTERN const char *g_file_info_get_attribute_string(GFileInfo *info,
							  const char *attribute);
/**
 * g_file_info_get_attribute_boolean:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 *
 * Returns the boolean value of @attribute in @info.
 *
 * Returns: the boolean value of @attribute.
 */
_GLIB_EXTERN gboolean g_file_info_get_attribute_boolean(GFileInfo *info, const char *attribute);
/**
 * g_file_info_get_attribute_uint32:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 *
 * Returns the 32-bit unsigned integer value of @attribute.
 *
 * Returns: the uint32 value of @attribute.
 */
_GLIB_EXTERN guint32 g_file_info_get_attribute_uint32(GFileInfo *info, const char *attribute);
/**
 * g_file_info_get_attribute_uint64:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 *
 * Returns the 64-bit unsigned integer value of @attribute.
 *
 * Returns: the uint64 value of @attribute.
 */
_GLIB_EXTERN guint64 g_file_info_get_attribute_uint64(GFileInfo *info, const char *attribute);
/**
 * g_file_info_get_attribute_int32:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 *
 * Returns the 32-bit signed integer value of @attribute.
 *
 * Returns: the int32 value of @attribute.
 */
_GLIB_EXTERN gint32 g_file_info_get_attribute_int32(GFileInfo *info, const char *attribute);
/**
 * g_file_info_get_attribute_int64:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 *
 * Returns the 64-bit signed integer value of @attribute.
 *
 * Returns: the int64 value of @attribute.
 */
_GLIB_EXTERN gint64 g_file_info_get_attribute_int64(GFileInfo *info, const char *attribute);
/**
 * g_file_info_get_attribute_stringv:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 *
 * Returns the string-vector value of @attribute.
 *
 * Returns: (transfer none nullable): the string-vector value of @attribute, or %NULL.
 *
 * Since: 2.22
 */
_GLIB_EXTERN char **g_file_info_get_attribute_stringv(GFileInfo *info,
					      const char *attribute);
/**
 * g_file_info_get_attribute_as_string:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 *
 * Formats the value of @attribute as a string.
 *
 * Returns: (transfer full nullable): a newly allocated string representation of @attribute, or %NULL.
 */
_GLIB_EXTERN char *g_file_info_get_attribute_as_string(GFileInfo *info,
						       const char *attribute);
/**
 * g_file_info_new:
 *
 * Creates a new empty #GFileInfo.
 *
 * Returns: (transfer full): a newly allocated #GFileInfo.
 */
_GLIB_EXTERN GFileInfo *g_file_info_new(void);
/**
 * g_file_info_copy_into:
 * @src: a #GFileInfo.
 * @dest: a #GFileInfo.
 *
 * Copies all attributes from @src to @dest.
 */
_GLIB_EXTERN void g_file_info_copy_into(GFileInfo *src, GFileInfo *dest);
/**
 * g_file_info_remove_attribute:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 *
 * Removes @attribute from @info.
 */
_GLIB_EXTERN void g_file_info_remove_attribute(GFileInfo *info, const char *attribute);
/**
 * g_file_info_set_attribute_string:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 * @attr_value: a string.
 *
 * Sets string attribute @attribute of @info to @attr_value.
 */
_GLIB_EXTERN void g_file_info_set_attribute_string(GFileInfo *info, const char *attribute,
						   const char *attr_value);
/**
 * g_file_info_set_attribute_stringv:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 * @attr_value: a %NULL-terminated string array.
 *
 * Sets string-vector attribute @attribute of @info to @attr_value.
 */
_GLIB_EXTERN void g_file_info_set_attribute_stringv(GFileInfo *info, const char *attribute,
						    char **attr_value);
/**
 * g_file_info_set_attribute_uint32:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 * @attr_value: the attr value.
 *
 * Sets uint32 attribute @attribute of @info to @attr_value.
 */
_GLIB_EXTERN void g_file_info_set_attribute_uint32(GFileInfo *info, const char *attribute,
						   guint32 attr_value);
/**
 * g_file_info_set_attribute_int32:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 * @attr_value: the attr value.
 *
 * Sets int32 attribute @attribute of @info to @attr_value.
 */
_GLIB_EXTERN void g_file_info_set_attribute_int32(GFileInfo *info, const char *attribute,
						  gint32 attr_value);
/**
 * g_file_info_set_attribute_uint64:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 * @attr_value: the attr value.
 *
 * Sets uint64 attribute @attribute of @info to @attr_value.
 */
_GLIB_EXTERN void g_file_info_set_attribute_uint64(GFileInfo *info, const char *attribute,
						   guint64 attr_value);
/**
 * g_file_info_set_attribute_int64:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 * @attr_value: the attr value.
 *
 * Sets int64 attribute @attribute of @info to @attr_value.
 */
_GLIB_EXTERN void g_file_info_set_attribute_int64(GFileInfo *info, const char *attribute,
						  gint64 attr_value);
/**
 * g_file_info_set_attribute_boolean:
 * @info: a #GFileInfo.
 * @attribute: an attribute name.
 * @attr_value: a boolean flag.
 *
 * Sets boolean attribute @attribute of @info to @attr_value.
 */
_GLIB_EXTERN void g_file_info_set_attribute_boolean(GFileInfo *info, const char *attribute,
						    gboolean attr_value);
/**
 * g_file_info_set_name:
 * @info: a #GFileInfo.
 * @name: a name.
 *
 * Sets the file name in @info.
 */
_GLIB_EXTERN void g_file_info_set_name(GFileInfo *info, const char *name);
/**
 * g_file_info_set_display_name:
 * @info: a #GFileInfo.
 * @display_name: a string.
 *
 * Sets the display name in @info.
 */
_GLIB_EXTERN void g_file_info_set_display_name(GFileInfo *info, const char *display_name);
/**
 * g_file_info_set_edit_name:
 * @info: a #GFileInfo.
 * @edit_name: a string.
 *
 * Sets the edit name in @info.
 */
_GLIB_EXTERN void g_file_info_set_edit_name(GFileInfo *info, const char *edit_name);
/**
 * g_file_info_set_content_type:
 * @info: a #GFileInfo.
 * @content_type: a string.
 *
 * Sets the content type in @info.
 */
_GLIB_EXTERN void g_file_info_set_content_type(GFileInfo *info, const char *content_type);
/**
 * g_file_info_set_file_type:
 * @info: a #GFileInfo.
 * @type: a #GFileType.
 *
 * Sets the file type in @info.
 */
_GLIB_EXTERN void g_file_info_set_file_type(GFileInfo *info, GFileType type);
/**
 * g_file_info_set_size:
 * @info: a #GFileInfo.
 * @size: the size in bytes.
 *
 * Sets the file size in @info.
 */
_GLIB_EXTERN void g_file_info_set_size(GFileInfo *info, goffset size);
/**
 * g_file_info_set_is_hidden:
 * @info: a #GFileInfo.
 * @is_hidden: a boolean flag.
 *
 * Sets whether the file is hidden in @info.
 */
_GLIB_EXTERN void g_file_info_set_is_hidden(GFileInfo *info, gboolean is_hidden);
/**
 * g_file_info_set_is_backup:
 * @info: a #GFileInfo.
 * @is_backup: a boolean flag.
 *
 * Sets whether the file is a backup copy in @info.
 *
 * Since: 2.90
 */
_GLIB_EXTERN void g_file_info_set_is_backup(GFileInfo *info, gboolean is_backup);
/**
 * g_file_info_set_is_symlink:
 * @info: a #GFileInfo.
 * @is_symlink: a boolean flag.
 *
 * Sets whether the file is a symbolic link in @info.
 */
_GLIB_EXTERN void g_file_info_set_is_symlink(GFileInfo *info, gboolean is_symlink);
/**
 * g_file_info_set_symlink_target:
 * @info: a #GFileInfo.
 * @symlink_target: a string.
 *
 * Sets the symlink target in @info.
 */
_GLIB_EXTERN void g_file_info_set_symlink_target(GFileInfo *info, const char *symlink_target);
/**
 * g_file_info_list_attributes:
 * @info: a #GFileInfo.
 * @namespace: (nullable): the attribute namespace, or %NULL.
 *
 * Returns the attribute names in @namespace.
 *
 * Returns: (transfer full nullable): a newly allocated %NULL-terminated string array, or %NULL.
 */
_GLIB_EXTERN char **g_file_info_list_attributes(GFileInfo *info, const char *namespace);
/**
 * g_file_info_get_file_type:
 * @info: a #GFileInfo.
 *
 * Returns the file type stored in @info.
 *
 * Returns: the #GFileType of the file.
 */
_GLIB_EXTERN GFileType g_file_info_get_file_type(GFileInfo *info);
/**
 * g_file_info_get_is_hidden:
 * @info: a #GFileInfo.
 *
 * Returns whether the file is hidden.
 *
 * Returns: `TRUE` if the file is hidden.
 */
_GLIB_EXTERN gboolean g_file_info_get_is_hidden(GFileInfo *info);
/**
 * g_file_info_get_is_backup:
 * @info: a #GFileInfo.
 *
 * Returns whether the file is a backup copy.
 *
 * Returns: `TRUE` if the file is a backup copy.
 */
_GLIB_EXTERN gboolean g_file_info_get_is_backup(GFileInfo *info);
/**
 * g_file_info_get_is_symlink:
 * @info: a #GFileInfo.
 *
 * Returns whether the file is a symbolic link.
 *
 * Returns: `TRUE` if the file is a symbolic link.
 */
_GLIB_EXTERN gboolean g_file_info_get_is_symlink(GFileInfo *info);
/**
 * g_file_info_get_name:
 * @info: a #GFileInfo.
 *
 * Returns the file name from @info.
 *
 * Returns: (transfer none): a string.
 */
_GLIB_EXTERN const char *g_file_info_get_name(GFileInfo *info);
/**
 * g_file_info_get_display_name:
 * @info: a #GFileInfo.
 *
 * Returns the display name from @info.
 *
 * Returns: (transfer none): a string.
 */
_GLIB_EXTERN const char *g_file_info_get_display_name(GFileInfo *info);
/**
 * g_file_info_get_edit_name:
 * @info: a #GFileInfo.
 *
 * Returns the edit name from @info.
 *
 * Returns: (transfer none): a string.
 */
_GLIB_EXTERN const char *g_file_info_get_edit_name(GFileInfo *info);
/**
 * g_file_info_get_content_type:
 * @info: a #GFileInfo.
 *
 * Returns the content type from @info.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 */
_GLIB_EXTERN const char *g_file_info_get_content_type(GFileInfo *info);
/**
 * g_file_info_get_size:
 * @info: a #GFileInfo.
 *
 * Returns the file size from @info.
 *
 * Returns: the file size in bytes.
 */
_GLIB_EXTERN goffset g_file_info_get_size(GFileInfo *info);
/**
 * g_file_info_get_symlink_target:
 * @info: a #GFileInfo.
 *
 * Returns the symlink target from @info.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 */
_GLIB_EXTERN const char *g_file_info_get_symlink_target(GFileInfo *info);
/**
 * g_file_info_get_etag:
 * @info: a #GFileInfo.
 *
 * Returns the entity tag from @info.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 */
_GLIB_EXTERN const char *g_file_info_get_etag(GFileInfo *info);

/**
 * SECTION:gio-streams
 * @title: Streams
 * @short_description: Input and output streams
 *
 * GInputStream and GOutputStream provide synchronous stream operations over local file descriptors, memory buffers and other sources. Async convenience methods run on worker threads via GTask.
 */
/* --- streams --- */
typedef struct _GInputStream GInputStream;
typedef struct _GInputStreamClass GInputStreamClass;
typedef struct _GFileInputStream GFileInputStream;
typedef struct _GFileInputStreamClass GFileInputStreamClass;
typedef struct _GOutputStream GOutputStream;
typedef struct _GOutputStreamClass GOutputStreamClass;
typedef struct _GFileOutputStream GFileOutputStream;
typedef struct _GFileOutputStreamClass GFileOutputStreamClass;
/**
 * GFileIOStream:
 *
 * A bidirectional stream for a file (not implemented in DTK).
 */
typedef struct _GFileIOStream GFileIOStream;

/**
 * G_TYPE_INPUT_STREAM:
 *
 * The #GType identifier for #GInputStream.
 */
#define G_TYPE_INPUT_STREAM (g_input_stream_get_type())
/**
 * G_INPUT_STREAM:
 * @obj: the object pointer.
 *
 * Macro or constant for INPUT STREAM.
 */
#define G_INPUT_STREAM(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_INPUT_STREAM, GInputStream))
/**
 * G_IS_INPUT_STREAM:
 * @obj: the object pointer.
 *
 * Checks whether the given pointer is a #GInputStream instance.
 */
#define G_IS_INPUT_STREAM(obj) G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_INPUT_STREAM)
/**
 * G_INPUT_STREAM_CLASS:
 * @klass: the class structure.
 *
 * Casts the given pointer to #GInputStreamClass.
 */
#define G_INPUT_STREAM_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_CAST((klass), G_TYPE_INPUT_STREAM, GInputStreamClass))
/**
 * G_INPUT_STREAM_GET_CLASS:
 * @obj: the object pointer.
 *
 * Casts the given pointer to #GInputStreamGetClass.
 */
#define G_INPUT_STREAM_GET_CLASS(obj) \
	(G_TYPE_INSTANCE_GET_CLASS((obj), G_TYPE_INPUT_STREAM, GInputStreamClass))
/**
 * GInputStream:
 * @parent_instance: the parent instance structure
 *
 * The #GInputStream instance structure is the base for readable streams.
 */
struct _GInputStream {
	GObject parent_instance;
};
/**
 * GInputStreamClass:
 * @parent_class: the parent class structure
 * @read_fn: virtual method reading from the stream
 * @skip_fn: virtual method skipping bytes in the stream
 * @close_fn: virtual method closing the stream
 *
 * The #GInputStreamClass class structure with read, skip and close virtual methods.
 */
struct _GInputStreamClass {
	GObjectClass parent_class;
	gssize (*read_fn)(GInputStream *stream, void *buffer, gsize count,
			  GCancellable *cancellable, GError **error);
	gssize (*skip_fn)(GInputStream *stream, gsize count, GCancellable *cancellable,
			  GError **error);
	gboolean (*close_fn)(GInputStream *stream, GCancellable *cancellable, GError **error);
};

/**
 * G_TYPE_FILE_INPUT_STREAM:
 *
 * The #GType identifier for #GFileInputStream.
 */
#define G_TYPE_FILE_INPUT_STREAM (g_file_input_stream_get_type())
/**
 * G_FILE_INPUT_STREAM:
 * @obj: the object pointer.
 *
 * Macro or constant for FILE INPUT STREAM.
 */
#define G_FILE_INPUT_STREAM(obj) \
	(G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_FILE_INPUT_STREAM, GFileInputStream))
/**
 * G_IS_FILE_INPUT_STREAM:
 * @obj: the object pointer.
 *
 * Checks whether the given pointer is a #GFileInputStream instance.
 */
#define G_IS_FILE_INPUT_STREAM(obj) \
	G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_FILE_INPUT_STREAM)
/**
 * GFileInputStream:
 * @parent_instance: the parent instance structure
 * @fd: the file descriptor
 * @closed: whether the stream is closed
 *
 * The #GFileInputStream instance structure reads from a local file descriptor.
 */
struct _GFileInputStream {
	GInputStream parent_instance;
	gint fd;
	gboolean closed;
};
/**
 * GFileInputStreamClass:
 * @parent_class: the parent class structure
 *
 * The #GFileInputStreamClass class structure.
 */
struct _GFileInputStreamClass {
	GInputStreamClass parent_class;
};

/**
 * G_TYPE_OUTPUT_STREAM:
 *
 * The #GType identifier for #GOutputStream.
 */
#define G_TYPE_OUTPUT_STREAM (g_output_stream_get_type())
/**
 * G_OUTPUT_STREAM:
 * @obj: the object pointer.
 *
 * Macro or constant for OUTPUT STREAM.
 */
#define G_OUTPUT_STREAM(obj) \
	(G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_OUTPUT_STREAM, GOutputStream))
/**
 * G_IS_OUTPUT_STREAM:
 * @obj: the object pointer.
 *
 * Checks whether the given pointer is a #GOutputStream instance.
 */
#define G_IS_OUTPUT_STREAM(obj) G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_OUTPUT_STREAM)
/**
 * G_OUTPUT_STREAM_CLASS:
 * @klass: the class structure.
 *
 * Casts the given pointer to #GOutputStreamClass.
 */
#define G_OUTPUT_STREAM_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_CAST((klass), G_TYPE_OUTPUT_STREAM, GOutputStreamClass))
/**
 * G_OUTPUT_STREAM_GET_CLASS:
 * @obj: the object pointer.
 *
 * Casts the given pointer to #GOutputStreamGetClass.
 */
#define G_OUTPUT_STREAM_GET_CLASS(obj) \
	(G_TYPE_INSTANCE_GET_CLASS((obj), G_TYPE_OUTPUT_STREAM, GOutputStreamClass))
/**
 * GOutputStream:
 * @parent_instance: the parent instance structure
 *
 * The #GOutputStream instance structure is the base for writable streams.
 */
struct _GOutputStream {
	GObject parent_instance;
};
/**
 * GOutputStreamClass:
 * @parent_class: the parent class structure
 * @write_fn: virtual method writing to the stream
 * @flush_fn: virtual method flushing the stream
 * @close_fn: virtual method closing the stream
 *
 * The #GOutputStreamClass class structure with write, flush and close virtual methods.
 */
struct _GOutputStreamClass {
	GObjectClass parent_class;
	gssize (*write_fn)(GOutputStream *stream, const void *buffer, gsize count,
			   GCancellable *cancellable, GError **error);
	gboolean (*flush_fn)(GOutputStream *stream, GCancellable *cancellable, GError **error);
	gboolean (*close_fn)(GOutputStream *stream, GCancellable *cancellable, GError **error);
};

/**
 * G_TYPE_FILE_OUTPUT_STREAM:
 *
 * The #GType identifier for #GFileOutputStream.
 */
#define G_TYPE_FILE_OUTPUT_STREAM (g_file_output_stream_get_type())
/**
 * G_FILE_OUTPUT_STREAM:
 * @obj: the object pointer.
 *
 * Macro or constant for FILE OUTPUT STREAM.
 */
#define G_FILE_OUTPUT_STREAM(obj) \
	(G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_FILE_OUTPUT_STREAM, GFileOutputStream))
/**
 * G_IS_FILE_OUTPUT_STREAM:
 * @obj: the object pointer.
 *
 * Checks whether the given pointer is a #GFileOutputStream instance.
 */
#define G_IS_FILE_OUTPUT_STREAM(obj) \
	G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_FILE_OUTPUT_STREAM)
/**
 * GFileOutputStream:
 * @parent_instance: the parent instance structure
 * @fd: the file descriptor
 * @closed: whether the stream is closed
 *
 * The #GFileOutputStream instance structure writes to a local file descriptor.
 */
struct _GFileOutputStream {
	GOutputStream parent_instance;
	gint fd;
	gboolean closed;
};
/**
 * GFileOutputStreamClass:
 * @parent_class: the parent class structure
 *
 * The #GFileOutputStreamClass class structure.
 */
struct _GFileOutputStreamClass {
	GOutputStreamClass parent_class;
};

/**
 * g_input_stream_get_type:
 *
 * Returns the #GType of #GInputStream.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_input_stream_get_type(void);
/**
 * g_file_input_stream_get_type:
 *
 * Returns the #GType of #GFileInputStream.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_file_input_stream_get_type(void);
/**
 * g_output_stream_get_type:
 *
 * Returns the #GType of #GOutputStream.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_output_stream_get_type(void);
/**
 * g_file_output_stream_get_type:
 *
 * Returns the #GType of #GFileOutputStream.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_file_output_stream_get_type(void);
/**
 * g_input_stream_read:
 * @stream: a #GInputStream.
 * @buffer: (out) (array length=count) (transfer none): a buffer to store the data.
 * @count: the number of elements or bytes.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Reads up to @count bytes from @stream into @buffer.
 *
 * Returns: the number of bytes transferred, or -1 on error.
 */
_GLIB_EXTERN gssize g_input_stream_read(GInputStream *stream, void *buffer, gsize count,
					GCancellable *cancellable, GError **error);
/**
 * g_input_stream_read_all:
 * @stream: a #GInputStream.
 * @buffer: (out) (array length=count) (transfer none): a buffer to store the data.
 * @count: the number of elements or bytes.
 * @bytes_read: (out) (transfer full): return location for the number of bytes read, or %NULL.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Reads @count bytes from @stream into @buffer, looping as needed.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_input_stream_read_all(GInputStream *stream, void *buffer, gsize count,
					      gsize *bytes_read, GCancellable *cancellable,
					      GError **error);
/**
 * g_input_stream_read_bytes:
 * @stream: a #GInputStream.
 * @count: the number of elements or bytes.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Reads up to @count bytes from @stream into a #GBytes.
 *
 * Returns: (transfer full): a newly allocated #GBytes.
 *
 * Since: 2.34
 */
_GLIB_EXTERN GBytes *g_input_stream_read_bytes(GInputStream *stream, gsize count,
					       GCancellable *cancellable, GError **error);
/**
 * g_input_stream_skip:
 * @stream: a #GInputStream.
 * @count: the number of elements or bytes.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Skips up to @count bytes in @stream.
 *
 * Returns: the number of bytes transferred, or -1 on error.
 */
_GLIB_EXTERN gssize g_input_stream_skip(GInputStream *stream, gsize count,
					GCancellable *cancellable, GError **error);
/**
 * g_input_stream_close:
 * @stream: a #GInputStream.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Closes @stream.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_input_stream_close(GInputStream *stream, GCancellable *cancellable,
					   GError **error);
/**
 * g_input_stream_is_closed:
 * @stream: a #GInputStream.
 *
 * Checks whether @stream is closed.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_input_stream_is_closed(GInputStream *stream);
/**
 * g_output_stream_write:
 * @stream: a #GOutputStream.
 * @buffer: (array length=count): a buffer to store the data.
 * @count: the number of elements or bytes.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Writes up to @count bytes from @buffer to @stream.
 *
 * Returns: the number of bytes transferred, or -1 on error.
 */
_GLIB_EXTERN gssize g_output_stream_write(GOutputStream *stream, const void *buffer, gsize count,
					  GCancellable *cancellable, GError **error);
/**
 * g_output_stream_write_all:
 * @stream: a #GOutputStream.
 * @buffer: (array length=count): a buffer to store the data.
 * @count: the number of elements or bytes.
 * @bytes_written: (out) (optional) (nullable) (transfer full): return location for the number of bytes written, or %NULL.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Writes all @count bytes from @buffer to @stream.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_output_stream_write_all(GOutputStream *stream, const void *buffer,
						gsize count, gsize *bytes_written,
						GCancellable *cancellable, GError **error);
/**
 * g_output_stream_flush:
 * @stream: a #GOutputStream.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Flushes buffered data in @stream.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_output_stream_flush(GOutputStream *stream, GCancellable *cancellable,
					    GError **error);
/**
 * g_output_stream_close:
 * @stream: a #GOutputStream.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Closes @stream.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_output_stream_close(GOutputStream *stream, GCancellable *cancellable,
					    GError **error);
/**
 * g_output_stream_is_closed:
 * @stream: a #GOutputStream.
 *
 * Checks whether @stream is closed.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_output_stream_is_closed(GOutputStream *stream);
/**
 * g_output_stream_has_pending:
 * @stream: a #GOutputStream.
 *
 * Checks whether @stream has pending data.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_output_stream_has_pending(GOutputStream *stream);
/**
 * g_output_stream_write_bytes:
 * @stream: a #GOutputStream.
 * @bytes: a #GBytes.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Writes @bytes to @stream.
 *
 * Returns: the number of bytes transferred, or -1 on error.
 */
_GLIB_EXTERN gssize g_output_stream_write_bytes(GOutputStream *stream, GBytes *bytes,
						GCancellable *cancellable, GError **error);

/**
 * SECTION:gio-file
 * @title: GFile
 * @short_description: Local file operations and directory enumeration
 *
 * GFile operates on local POSIX paths and supports file:// URIs only. ETags and backup arguments are accepted but mostly ignored, and there is no D-Bus or GVfs backend.
 */
/* --- GFile / GFileEnumerator --- */
typedef struct _GFile GFile;
typedef struct _GFileClass GFileClass;
typedef struct _GFileEnumerator GFileEnumerator;
typedef struct _GFileEnumeratorClass GFileEnumeratorClass;
/**
 * G_TYPE_FILE:
 *
 * The #GType identifier for #GFile.
 */
#define G_TYPE_FILE (g_file_get_type())
/**
 * G_FILE:
 * @obj: the object pointer.
 *
 * Macro or constant for FILE.
 */
#define G_FILE(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_FILE, GFile))
/**
 * G_IS_FILE:
 * @obj: the object pointer.
 *
 * Checks whether the given pointer is a #GFile instance.
 */
#define G_IS_FILE(obj) G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_FILE)
/**
 * GFile:
 * @parent_instance: the parent instance structure
 * @path: the local filesystem path
 *
 * The #GFile instance structure represents a local POSIX file location.
 */
struct _GFile {
	GObject parent_instance;
	gchar *path;
};
/**
 * GFileClass:
 * @parent_class: the parent class structure
 *
 * The #GFileClass class structure.
 */
struct _GFileClass {
	GObjectClass parent_class;
};

/**
 * G_TYPE_FILE_ENUMERATOR:
 *
 * The #GType identifier for #GFileEnumerator.
 */
#define G_TYPE_FILE_ENUMERATOR (g_file_enumerator_get_type())
/**
 * G_FILE_ENUMERATOR:
 * @obj: the object pointer.
 *
 * Macro or constant for FILE ENUMERATOR.
 */
#define G_FILE_ENUMERATOR(obj) \
	(G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_FILE_ENUMERATOR, GFileEnumerator))
/**
 * G_IS_FILE_ENUMERATOR:
 * @obj: the object pointer.
 *
 * Checks whether the given pointer is a #GFileEnumerator instance.
 */
#define G_IS_FILE_ENUMERATOR(obj) \
	G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_FILE_ENUMERATOR)
/**
 * G_FILE_ENUMERATOR_GET_CLASS:
 * @obj: the object pointer.
 *
 * Casts the given pointer to #GFileEnumeratorGetClass.
 */
#define G_FILE_ENUMERATOR_GET_CLASS(obj) \
	(G_TYPE_INSTANCE_GET_CLASS((obj), G_TYPE_FILE_ENUMERATOR, GFileEnumeratorClass))
/**
 * GFileEnumerator:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GFileEnumerator instance structure enumerates directory entries.
 */
struct _GFileEnumerator {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GFileEnumeratorClass:
 * @parent_class: the parent class structure
 *
 * The #GFileEnumeratorClass class structure.
 */
struct _GFileEnumeratorClass {
	GObjectClass parent_class;
};

/**
 * g_file_get_type:
 *
 * Returns the #GType of #GFile.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_file_get_type(void);
/**
 * g_file_enumerator_get_type:
 *
 * Returns the #GType of #GFileEnumerator.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_file_enumerator_get_type(void);
/**
 * g_file_new_for_path:
 * @path: a filesystem path.
 *
 * Creates a #GFile for a local filesystem path.
 *
 * Returns: (transfer full): a newly allocated #GFile.
 */
_GLIB_EXTERN GFile *g_file_new_for_path(const char *path);
/**
 * g_file_new_for_uri:
 * @uri: a URI string.
 *
 * Creates a #GFile for a URI, supporting file:// URIs.
 *
 * Only local file:// URIs are supported.
 *
 * Returns: (transfer full): a newly allocated #GFile.
 */
_GLIB_EXTERN GFile *g_file_new_for_uri(const char *uri);
/**
 * g_file_new_for_commandline_arg:
 * @arg: the argument.
 *
 * Creates a #GFile from a command line argument.
 *
 * Returns: (transfer full): a newly allocated #GFile.
 */
_GLIB_EXTERN GFile *g_file_new_for_commandline_arg(const char *arg);
/**
 * g_file_dup:
 * @file: a #GFile.
 *
 * Returns a copy of @file.
 *
 * Returns: (transfer full): a newly allocated #GFile.
 */
_GLIB_EXTERN GFile *g_file_dup(GFile *file);
/**
 * g_file_hash:
 * @file: a #GFile.
 *
 * Computes a hash value for @file.
 *
 * Returns: the hash value.
 */
_GLIB_EXTERN guint g_file_hash(gconstpointer file);
/**
 * g_file_equal:
 * @file1: a #GFile.
 * @file2: a #GFile.
 *
 * Checks whether two #GFile objects refer to the same location.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_equal(GFile *file1, GFile *file2);
/**
 * g_file_get_basename:
 * @file: a #GFile.
 *
 * Returns the basename of @file.
 *
 * Returns: (transfer full nullable): a newly allocated string, or %NULL.
 */
_GLIB_EXTERN char *g_file_get_basename(GFile *file);
/**
 * g_file_get_path:
 * @file: a #GFile.
 *
 * Returns the local path of @file.
 *
 * Returns: (transfer full nullable): a newly allocated string, or %NULL.
 */
_GLIB_EXTERN char *g_file_get_path(GFile *file);
/**
 * g_file_peek_path:
 * @file: a #GFile.
 *
 * Returns the local path of @file without copying.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 *
 * Since: 2.56
 */
_GLIB_EXTERN const char *g_file_peek_path(GFile *file);
/**
 * g_file_get_uri:
 * @file: a #GFile.
 *
 * Returns a file:// URI for @file.
 *
 * DTK files are local POSIX files; the generated URI uses the file:// scheme.
 *
 * Returns: (transfer full): a newly allocated string.
 */
_GLIB_EXTERN char *g_file_get_uri(GFile *file);
/**
 * g_file_get_uri_scheme:
 * @file: a #GFile.
 *
 * Returns the URI scheme of @file.
 *
 * Returns: (transfer full nullable): a newly allocated string, or %NULL.
 */
_GLIB_EXTERN char *g_file_get_uri_scheme(GFile *file);
/**
 * g_file_has_uri_scheme:
 * @file: a #GFile.
 * @uri_scheme: a string.
 *
 * Checks whether @file uses @uri_scheme.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_has_uri_scheme(GFile *file, const char *uri_scheme);
/**
 * g_file_is_native:
 * @file: a #GFile.
 *
 * Checks whether @file is a native local file.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_is_native(GFile *file);
/**
 * g_file_get_parent:
 * @file: a #GFile.
 *
 * Returns the parent directory of @file.
 *
 * Returns: (transfer full nullable): a newly allocated #GFile, or %NULL.
 */
_GLIB_EXTERN GFile *g_file_get_parent(GFile *file);
/**
 * g_file_get_child:
 * @file: a #GFile.
 * @name: a name.
 *
 * Returns a child of @file with the given @name.
 *
 * Returns: (transfer full): a newly allocated #GFile.
 */
_GLIB_EXTERN GFile *g_file_get_child(GFile *file, const char *name);
/**
 * g_file_get_child_for_display_name:
 * @file: a #GFile.
 * @display_name: a string.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns a child of @file for @display_name.
 *
 * Returns: (transfer full): a newly allocated #GFile.
 */
_GLIB_EXTERN GFile *g_file_get_child_for_display_name(GFile *file, const char *display_name,
						       GError **error);
/**
 * g_file_resolve_relative_path:
 * @file: a #GFile.
 * @relative_path: a string.
 *
 * Resolves @relative_path relative to @file.
 *
 * Returns: (transfer full): a newly allocated #GFile.
 */
_GLIB_EXTERN GFile *g_file_resolve_relative_path(GFile *file, const char *relative_path);
/**
 * g_file_read:
 * @file: a #GFile.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Opens @file for reading.
 *
 * Returns: (transfer full): a newly allocated #GFileInputStream.
 */
_GLIB_EXTERN GFileInputStream *g_file_read(GFile *file, GCancellable *cancellable,
					   GError **error);
/**
 * g_file_append_to:
 * @file: a #GFile.
 * @flags: a set of flags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Opens @file for appending.
 *
 * DTK file streams operate on local POSIX files; flags are accepted but mostly ignored.
 *
 * Returns: (transfer full): a newly allocated #GFileOutputStream.
 */
_GLIB_EXTERN GFileOutputStream *g_file_append_to(GFile *file, GFileCreateFlags flags,
						 GCancellable *cancellable, GError **error);
/**
 * g_file_create:
 * @file: a #GFile.
 * @flags: a set of flags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates a new file at @file.
 *
 * DTK file streams operate on local POSIX files; flags are accepted but mostly ignored.
 *
 * Returns: (transfer full): a newly allocated #GFileOutputStream.
 */
_GLIB_EXTERN GFileOutputStream *g_file_create(GFile *file, GFileCreateFlags flags,
					      GCancellable *cancellable, GError **error);
/**
 * g_file_replace:
 * @file: a #GFile.
 * @etag: (nullable): a string.
 * @make_backup: a boolean flag.
 * @flags: a set of flags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates or replaces @file for writing.
 *
 * DTK ignores @etag and treats @make_backup as a best-effort copy.
 *
 * Returns: (transfer full): a newly allocated #GFileOutputStream.
 */
_GLIB_EXTERN GFileOutputStream *g_file_replace(GFile *file, const char *etag, gboolean make_backup,
					       GFileCreateFlags flags, GCancellable *cancellable,
					       GError **error);
/**
 * g_file_delete:
 * @file: a #GFile.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Deletes @file.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_delete(GFile *file, GCancellable *cancellable, GError **error);
/**
 * g_file_make_directory:
 * @file: a #GFile.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates a directory at @file.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_make_directory(GFile *file, GCancellable *cancellable,
					    GError **error);
/**
 * g_file_make_directory_with_parents:
 * @file: a #GFile.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates @file and any missing parent directories.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.18
 */
_GLIB_EXTERN gboolean g_file_make_directory_with_parents(GFile *file, GCancellable *cancellable,
							 GError **error);
/**
 * g_file_query_exists:
 * @file: a #GFile.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 *
 * Checks whether @file exists.
 *
 * Returns: `TRUE` if @file exists.
 */
_GLIB_EXTERN gboolean g_file_query_exists(GFile *file, GCancellable *cancellable);
/**
 * g_file_query_file_type:
 * @file: a #GFile.
 * @flags: a set of flags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 *
 * Queries the #GFileType of @file.
 *
 * Returns: the #GFileType of @file.
 *
 * Since: 2.18
 */
_GLIB_EXTERN GFileType g_file_query_file_type(GFile *file, GFileQueryInfoFlags flags,
					      GCancellable *cancellable);
/**
 * g_file_query_info:
 * @file: a #GFile.
 * @attributes: an attribute query string.
 * @flags: a set of flags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Queries attributes of @file.
 *
 * Returns: (transfer full): a newly allocated #GFileInfo.
 */
_GLIB_EXTERN GFileInfo *g_file_query_info(GFile *file, const char *attributes,
					  GFileQueryInfoFlags flags, GCancellable *cancellable,
					  GError **error);
/**
 * g_file_enumerate_children:
 * @file: a #GFile.
 * @attributes: an attribute query string.
 * @flags: a set of flags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Enumerates the children of directory @file.
 *
 * Returns: (transfer full): a newly allocated #GFileEnumerator.
 */
_GLIB_EXTERN GFileEnumerator *g_file_enumerate_children(GFile *file, const char *attributes,
							GFileQueryInfoFlags flags,
							GCancellable *cancellable,
							GError **error);
/**
 * g_file_copy:
 * @source: the source #GFile.
 * @destination: the destination #GFile.
 * @flags: a set of #GFileCopyFlags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @progress_callback: (nullable): a progress callback, or %NULL (ignored by DTK).
 * @progress_callback_data: (nullable): user data for @progress_callback.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Copies @source to @destination.
 *
 * DTK performs a synchronous POSIX copy; the progress callback is ignored.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_copy(GFile *source, GFile *destination, GFileCopyFlags flags,
				  GCancellable *cancellable, void *progress_callback,
				  gpointer progress_callback_data, GError **error);
/**
 * g_file_move:
 * @source: the source #GFile.
 * @destination: the destination #GFile.
 * @flags: a set of #GFileCopyFlags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @progress_callback: (nullable): a progress callback, or %NULL (ignored by DTK).
 * @progress_callback_data: (nullable): user data for @progress_callback.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Moves @source to @destination.
 *
 * DTK performs a synchronous POSIX rename/copy; the progress callback is ignored.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_move(GFile *source, GFile *destination, GFileCopyFlags flags,
				  GCancellable *cancellable, void *progress_callback,
				  gpointer progress_callback_data, GError **error);

/**
 * g_file_enumerator_next_file:
 * @enumerator: a #GFileEnumerator.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the next file info from @enumerator.
 *
 * Returns: (transfer full nullable): a newly allocated #GFileInfo, or %NULL.
 */
_GLIB_EXTERN GFileInfo *g_file_enumerator_next_file(GFileEnumerator *enumerator,
						    GCancellable *cancellable,
						    GError **error);
/**
 * g_file_enumerator_close:
 * @enumerator: a #GFileEnumerator.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Closes @enumerator.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_enumerator_close(GFileEnumerator *enumerator,
					      GCancellable *cancellable, GError **error);
/**
 * g_file_enumerator_get_container:
 * @enumerator: a #GFileEnumerator.
 *
 * Returns the container #GFile of @enumerator.
 *
 * Returns: (transfer none): a #GFile.
 *
 * Since: 2.18
 */
_GLIB_EXTERN GFile *g_file_enumerator_get_container(GFileEnumerator *enumerator);
/**
 * g_file_enumerator_get_child:
 * @enumerator: a #GFileEnumerator.
 * @info: a #GFileInfo.
 *
 * Returns the child #GFile for @info.
 *
 * Returns: (transfer full): a newly allocated #GFile.
 *
 * Since: 2.36
 */
_GLIB_EXTERN GFile *g_file_enumerator_get_child(GFileEnumerator *enumerator, GFileInfo *info);
/**
 * g_file_enumerator_iterate:
 * @direnum: a #GFileEnumerator.
 * @out_info: (out) (optional) (nullable) (transfer none): return location for the #GFileInfo, or %NULL.
 * @out_child: (out) (optional) (nullable) (transfer none): return location for the child #GFile, or %NULL.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Iterates over children using a reusable #GFileInfo.
 *
 * Returns: `TRUE` if an entry was returned, `FALSE` at end of directory or on error.
 *
 * Since: 2.44
 */
_GLIB_EXTERN gboolean g_file_enumerator_iterate(GFileEnumerator *direnum, GFileInfo **out_info,
						GFile **out_child, GCancellable *cancellable,
						GError **error);

/* ================================================================== */
/* GIO enums and misc types                                            */
/* ================================================================== */
/* GIOCondition is declared in glib.h (as in upstream GLib). */

/**
 * GApplicationFlags:
 * @G_APPLICATION_FLAGS_NONE: No flags are set.
 * @G_APPLICATION_DEFAULT_FLAGS: Alias for %G_APPLICATION_FLAGS_NONE.
 * @G_APPLICATION_IS_SERVICE: The application is a service.
 * @G_APPLICATION_IS_LAUNCHER: The application is a launcher.
 * @G_APPLICATION_HANDLES_OPEN: The application handles files passed on the command line.
 * @G_APPLICATION_HANDLES_COMMAND_LINE: The application handles command line invocations.
 * @G_APPLICATION_SEND_ENVIRONMENT: Send the environment to the remote instance.
 * @G_APPLICATION_NON_UNIQUE: Do not attempt to make the application unique.
 * @G_APPLICATION_CAN_OVERRIDE_APP_ID: The application may override its ID.
 * @G_APPLICATION_ALLOW_REPLACEMENT: Allow another instance to replace this one.
 * @G_APPLICATION_REPLACE: Replace another primary instance.
 *
 * Flags controlling the behavior of a #GApplication. DTK accepts these flags but implements local single-process semantics only; D-Bus and remote-activation flags have no effect.
 */
typedef enum {
	G_APPLICATION_FLAGS_NONE = 0,
	G_APPLICATION_DEFAULT_FLAGS = 0,
	G_APPLICATION_IS_SERVICE = 1 << 0,
	G_APPLICATION_IS_LAUNCHER = 1 << 1,
	G_APPLICATION_HANDLES_OPEN = 1 << 2,
	G_APPLICATION_HANDLES_COMMAND_LINE = 1 << 3,
	G_APPLICATION_SEND_ENVIRONMENT = 1 << 4,
	G_APPLICATION_NON_UNIQUE = 1 << 5,
	G_APPLICATION_CAN_OVERRIDE_APP_ID = 1 << 6,
	G_APPLICATION_ALLOW_REPLACEMENT = 1 << 7,
	G_APPLICATION_REPLACE = 1 << 8
} GApplicationFlags;

/**
 * GSocketFamily:
 * @G_SOCKET_FAMILY_INVALID: An invalid socket family.
 * @G_SOCKET_FAMILY_UNIX: Local Unix domain sockets.
 * @G_SOCKET_FAMILY_IPV4: IPv4 Internet sockets.
 * @G_SOCKET_FAMILY_IPV6: IPv6 Internet sockets.
 *
 * The address family of a socket or socket address.
 */
typedef enum {
	G_SOCKET_FAMILY_INVALID = 0,
	G_SOCKET_FAMILY_UNIX = 1,
	G_SOCKET_FAMILY_IPV4 = 2,
	G_SOCKET_FAMILY_IPV6 = 10
} GSocketFamily;

/**
 * GSocketType:
 * @G_SOCKET_TYPE_INVALID: An invalid socket type.
 * @G_SOCKET_TYPE_STREAM: A connection-oriented stream socket.
 * @G_SOCKET_TYPE_DATAGRAM: A connectionless datagram socket.
 * @G_SOCKET_TYPE_SEQPACKET: A sequenced-packet connection-oriented socket.
 *
 * The communication type of a socket.
 */
typedef enum {
	G_SOCKET_TYPE_INVALID,
	G_SOCKET_TYPE_STREAM,
	G_SOCKET_TYPE_DATAGRAM,
	G_SOCKET_TYPE_SEQPACKET
} GSocketType;

/**
 * GSocketProtocol:
 * @G_SOCKET_PROTOCOL_UNKNOWN: The protocol is unknown.
 * @G_SOCKET_PROTOCOL_DEFAULT: The default protocol for the socket type.
 * @G_SOCKET_PROTOCOL_TCP: The TCP protocol.
 * @G_SOCKET_PROTOCOL_UDP: The UDP protocol.
 * @G_SOCKET_PROTOCOL_SCTP: The SCTP protocol.
 *
 * The protocol used by a socket.
 */
typedef enum {
	G_SOCKET_PROTOCOL_UNKNOWN = -1,
	G_SOCKET_PROTOCOL_DEFAULT = 0,
	G_SOCKET_PROTOCOL_TCP = 6,
	G_SOCKET_PROTOCOL_UDP = 17,
	G_SOCKET_PROTOCOL_SCTP = 132
} GSocketProtocol;

/**
 * GSocketMsgFlags:
 * @G_SOCKET_MSG_NONE: No flags are set.
 * @G_SOCKET_MSG_OOB: Send or receive out-of-band data.
 * @G_SOCKET_MSG_PEEK: Peek at incoming data without removing it.
 * @G_SOCKET_MSG_DONTROUTE: Do not route packets through a gateway.
 *
 * Flags for sending or receiving socket messages.
 */
typedef enum {
	G_SOCKET_MSG_NONE = 0,
	G_SOCKET_MSG_OOB = 1,
	G_SOCKET_MSG_PEEK = 2,
	G_SOCKET_MSG_DONTROUTE = 4
} GSocketMsgFlags;

/**
 * GSocketConnectFlags:
 * @G_SOCKET_CONNECT_DEFAULT: No flags are set.
 * @G_SOCKET_CONNECT_NOSIGNAL: Do not raise SIGPIPE on connection failure.
 *
 * Flags controlling socket connection behavior.
 */
typedef enum {
	G_SOCKET_CONNECT_DEFAULT = 0,
	G_SOCKET_CONNECT_NOSIGNAL = 1 << 0
} GSocketConnectFlags;

/**
 * GUnixSocketAddressType:
 * @G_UNIX_SOCKET_ADDRESS_INVALID: An invalid Unix socket address.
 * @G_UNIX_SOCKET_ADDRESS_ANONYMOUS: An anonymous Unix socket address.
 * @G_UNIX_SOCKET_ADDRESS_PATH: A pathname Unix socket address.
 * @G_UNIX_SOCKET_ADDRESS_ABSTRACT: An abstract Unix socket address.
 * @G_UNIX_SOCKET_ADDRESS_ABSTRACT_PADDED: A padded abstract Unix socket address.
 *
 * The kind of Unix domain socket address.
 */
typedef enum {
	G_UNIX_SOCKET_ADDRESS_INVALID,
	G_UNIX_SOCKET_ADDRESS_ANONYMOUS,
	G_UNIX_SOCKET_ADDRESS_PATH,
	G_UNIX_SOCKET_ADDRESS_ABSTRACT,
	G_UNIX_SOCKET_ADDRESS_ABSTRACT_PADDED
} GUnixSocketAddressType;

/**
 * GSocketClientEvent:
 * @G_SOCKET_CLIENT_RESOLVING: The client is resolving the host name.
 * @G_SOCKET_CLIENT_RESOLVED: The host name has been resolved.
 * @G_SOCKET_CLIENT_CONNECTING: The client is connecting to the remote host.
 * @G_SOCKET_CLIENT_CONNECTED: The socket is connected.
 * @G_SOCKET_CLIENT_PROXY_NEGOTIATING: The client is negotiating a proxy connection.
 * @G_SOCKET_CLIENT_PROXY_NEGOTIATED: Proxy negotiation completed.
 * @G_SOCKET_CLIENT_TLS_HANDSHAKING: The client is performing a TLS handshake.
 * @G_SOCKET_CLIENT_TLS_HANDSHAKED: The TLS handshake completed.
 * @G_SOCKET_CLIENT_COMPLETE: The connection attempt is complete.
 *
 * Events emitted by #GSocketClient while connecting.
 */
typedef enum {
	G_SOCKET_CLIENT_RESOLVING,
	G_SOCKET_CLIENT_RESOLVED,
	G_SOCKET_CLIENT_CONNECTING,
	G_SOCKET_CLIENT_CONNECTED,
	G_SOCKET_CLIENT_PROXY_NEGOTIATING,
	G_SOCKET_CLIENT_PROXY_NEGOTIATED,
	G_SOCKET_CLIENT_TLS_HANDSHAKING,
	G_SOCKET_CLIENT_TLS_HANDSHAKED,
	G_SOCKET_CLIENT_COMPLETE
} GSocketClientEvent;

/**
 * GSocketListenerEvent:
 * @G_SOCKET_LISTENER_BINDING: The listener is binding a socket.
 * @G_SOCKET_LISTENER_BOUND: The socket has been bound.
 * @G_SOCKET_LISTENER_LISTENING: The socket is starting to listen.
 * @G_SOCKET_LISTENER_LISTENED: The socket is listening.
 *
 * Events emitted by #GSocketListener while accepting connections.
 */
typedef enum {
	G_SOCKET_LISTENER_BINDING,
	G_SOCKET_LISTENER_BOUND,
	G_SOCKET_LISTENER_LISTENING,
	G_SOCKET_LISTENER_LISTENED
} GSocketListenerEvent;

/**
 * GSubprocessFlags:
 * @G_SUBPROCESS_FLAGS_NONE: No flags are set.
 * @G_SUBPROCESS_FLAGS_STDIN_PIPE: Create a pipe for standard input.
 * @G_SUBPROCESS_FLAGS_STDIN_INHERIT: Inherit standard input from the parent.
 * @G_SUBPROCESS_FLAGS_STDOUT_PIPE: Create a pipe for standard output.
 * @G_SUBPROCESS_FLAGS_STDOUT_SILENCE: Redirect standard output to /dev/null.
 * @G_SUBPROCESS_FLAGS_STDERR_PIPE: Create a pipe for standard error.
 * @G_SUBPROCESS_FLAGS_STDERR_SILENCE: Redirect standard error to /dev/null.
 * @G_SUBPROCESS_FLAGS_STDERR_MERGE: Merge standard error into standard output.
 * @G_SUBPROCESS_FLAGS_INHERIT_FDS: Inherit file descriptors in the child.
 * @G_SUBPROCESS_FLAGS_SEARCH_PATH_FROM_ENVP: Search PATH from the supplied environment.
 *
 * Flags controlling child process I/O setup for #GSubprocess.
 */
typedef enum {
	G_SUBPROCESS_FLAGS_NONE = 0,
	G_SUBPROCESS_FLAGS_STDIN_PIPE = 1u << 0,
	G_SUBPROCESS_FLAGS_STDIN_INHERIT = 1u << 1,
	G_SUBPROCESS_FLAGS_STDOUT_PIPE = 1u << 2,
	G_SUBPROCESS_FLAGS_STDOUT_SILENCE = 1u << 3,
	G_SUBPROCESS_FLAGS_STDERR_PIPE = 1u << 4,
	G_SUBPROCESS_FLAGS_STDERR_SILENCE = 1u << 5,
	G_SUBPROCESS_FLAGS_STDERR_MERGE = 1u << 6,
	G_SUBPROCESS_FLAGS_INHERIT_FDS = 1u << 7,
	G_SUBPROCESS_FLAGS_SEARCH_PATH_FROM_ENVP = 1u << 8
} GSubprocessFlags;

typedef struct _GSubprocess GSubprocess;
typedef struct _GSubprocessClass GSubprocessClass;
typedef struct _GSubprocessLauncher GSubprocessLauncher;
typedef struct _GSubprocessLauncherClass GSubprocessLauncherClass;

#define G_TYPE_SUBPROCESS (g_subprocess_get_type())
#define G_SUBPROCESS(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_SUBPROCESS, GSubprocess))
#define G_IS_SUBPROCESS(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_SUBPROCESS)
#define G_SUBPROCESS_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_SUBPROCESS, GSubprocessClass))
#define G_IS_SUBPROCESS_CLASS(k) G_TYPE_CHECK_CLASS_TYPE((k), G_TYPE_SUBPROCESS)
#define G_SUBPROCESS_GET_CLASS(o) \
	(G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_SUBPROCESS, GSubprocessClass))
#define G_TYPE_SUBPROCESS_LAUNCHER (g_subprocess_launcher_get_type())
#define G_SUBPROCESS_LAUNCHER(o) \
	(G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_SUBPROCESS_LAUNCHER, GSubprocessLauncher))
#define G_IS_SUBPROCESS_LAUNCHER(o) \
	G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_SUBPROCESS_LAUNCHER)
#define G_SUBPROCESS_LAUNCHER_CLASS(k) \
	(G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_SUBPROCESS_LAUNCHER, GSubprocessLauncherClass))
#define G_IS_SUBPROCESS_LAUNCHER_CLASS(k) \
	G_TYPE_CHECK_CLASS_TYPE((k), G_TYPE_SUBPROCESS_LAUNCHER)
#define G_SUBPROCESS_LAUNCHER_GET_CLASS(o) \
	(G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_SUBPROCESS_LAUNCHER, GSubprocessLauncherClass))

struct _GSubprocess {
	GObject parent_instance;
	gpointer priv;
};
struct _GSubprocessClass {
	GObjectClass parent_class;
};
struct _GSubprocessLauncher {
	GObject parent_instance;
	gpointer priv;
};
struct _GSubprocessLauncherClass {
	GObjectClass parent_class;
};

/**
 * SECTION:gio-subprocess
 * @title: GSubprocess
 * @short_description: Spawn and control child processes
 *
 * GSubprocess launches a child process with POSIX fork/exec and exposes its
 * stdio pipes, exit status, signals, synchronous/asynchronous wait and
 * communicate helpers. GSubprocessLauncher configures environment, working
 * directory, stdio redirection and file descriptor mapping.
 */
_GLIB_EXTERN GType g_subprocess_get_type(void);
_GLIB_EXTERN GSubprocess *g_subprocess_new(GSubprocessFlags flags, GError **error,
					   const gchar *argv0, ...) G_GNUC_NULL_TERMINATED;
_GLIB_EXTERN GSubprocess *g_subprocess_newv(const gchar *const *argv,
					    GSubprocessFlags flags, GError **error);
_GLIB_EXTERN GOutputStream *g_subprocess_get_stdin_pipe(GSubprocess *subprocess);
_GLIB_EXTERN GInputStream *g_subprocess_get_stdout_pipe(GSubprocess *subprocess);
_GLIB_EXTERN GInputStream *g_subprocess_get_stderr_pipe(GSubprocess *subprocess);
_GLIB_EXTERN const gchar *g_subprocess_get_identifier(GSubprocess *subprocess);
_GLIB_EXTERN void g_subprocess_send_signal(GSubprocess *subprocess, gint signal_num);
_GLIB_EXTERN void g_subprocess_force_exit(GSubprocess *subprocess);
_GLIB_EXTERN gboolean g_subprocess_wait(GSubprocess *subprocess, GCancellable *cancellable,
					GError **error);
_GLIB_EXTERN void g_subprocess_wait_async(GSubprocess *subprocess, GCancellable *cancellable,
					  GAsyncReadyCallback callback, gpointer user_data);
_GLIB_EXTERN gboolean g_subprocess_wait_finish(GSubprocess *subprocess, GAsyncResult *result,
					       GError **error);
_GLIB_EXTERN gboolean g_subprocess_wait_check(GSubprocess *subprocess,
					      GCancellable *cancellable, GError **error);
_GLIB_EXTERN void g_subprocess_wait_check_async(GSubprocess *subprocess,
						GCancellable *cancellable,
						GAsyncReadyCallback callback,
						gpointer user_data);
_GLIB_EXTERN gboolean g_subprocess_wait_check_finish(GSubprocess *subprocess,
						     GAsyncResult *result, GError **error);
_GLIB_EXTERN gint g_subprocess_get_status(GSubprocess *subprocess);
_GLIB_EXTERN gboolean g_subprocess_get_successful(GSubprocess *subprocess);
_GLIB_EXTERN gboolean g_subprocess_get_if_exited(GSubprocess *subprocess);
_GLIB_EXTERN gint g_subprocess_get_exit_status(GSubprocess *subprocess);
_GLIB_EXTERN gboolean g_subprocess_get_if_signaled(GSubprocess *subprocess);
_GLIB_EXTERN gint g_subprocess_get_term_sig(GSubprocess *subprocess);
_GLIB_EXTERN gboolean g_subprocess_communicate(GSubprocess *subprocess, GBytes *stdin_buf,
					       GCancellable *cancellable,
					       GBytes **stdout_buf, GBytes **stderr_buf,
					       GError **error);
_GLIB_EXTERN void g_subprocess_communicate_async(GSubprocess *subprocess,
						 GBytes *stdin_buf, GCancellable *cancellable,
						 GAsyncReadyCallback callback,
						 gpointer user_data);
_GLIB_EXTERN gboolean g_subprocess_communicate_finish(GSubprocess *subprocess,
						      GAsyncResult *result,
						      GBytes **stdout_buf, GBytes **stderr_buf,
						      GError **error);
_GLIB_EXTERN gboolean g_subprocess_communicate_utf8(GSubprocess *subprocess,
						    const gchar *stdin_buf,
						    GCancellable *cancellable,
						    gchar **stdout_buf, gchar **stderr_buf,
						    GError **error);
_GLIB_EXTERN void g_subprocess_communicate_utf8_async(GSubprocess *subprocess,
						      const gchar *stdin_buf,
						      GCancellable *cancellable,
						      GAsyncReadyCallback callback,
						      gpointer user_data);
_GLIB_EXTERN gboolean g_subprocess_communicate_utf8_finish(GSubprocess *subprocess,
							   GAsyncResult *result,
							   gchar **stdout_buf,
							   gchar **stderr_buf, GError **error);
_GLIB_EXTERN GType g_subprocess_launcher_get_type(void);
_GLIB_EXTERN GSubprocessLauncher *g_subprocess_launcher_new(GSubprocessFlags flags);
_GLIB_EXTERN GSubprocess *g_subprocess_launcher_spawn(GSubprocessLauncher *self,
						      GError **error, const gchar *argv0, ...)
	G_GNUC_NULL_TERMINATED;
_GLIB_EXTERN GSubprocess *g_subprocess_launcher_spawnv(GSubprocessLauncher *self,
						       const gchar *const *argv,
						       GError **error);
_GLIB_EXTERN void g_subprocess_launcher_set_environ(GSubprocessLauncher *self, gchar **env);
_GLIB_EXTERN void g_subprocess_launcher_setenv(GSubprocessLauncher *self,
					       const gchar *variable, const gchar *value,
					       gboolean overwrite);
_GLIB_EXTERN void g_subprocess_launcher_unsetenv(GSubprocessLauncher *self,
						 const gchar *variable);
_GLIB_EXTERN const gchar *g_subprocess_launcher_getenv(GSubprocessLauncher *self,
						       const gchar *variable);
_GLIB_EXTERN void g_subprocess_launcher_set_cwd(GSubprocessLauncher *self, const gchar *cwd);
_GLIB_EXTERN void g_subprocess_launcher_set_flags(GSubprocessLauncher *self,
						  GSubprocessFlags flags);
_GLIB_EXTERN void g_subprocess_launcher_set_stdin_file_path(GSubprocessLauncher *self,
							    const gchar *path);
_GLIB_EXTERN void g_subprocess_launcher_take_stdin_fd(GSubprocessLauncher *self, gint fd);
_GLIB_EXTERN void g_subprocess_launcher_set_stdout_file_path(GSubprocessLauncher *self,
							     const gchar *path);
_GLIB_EXTERN void g_subprocess_launcher_take_stdout_fd(GSubprocessLauncher *self, gint fd);
_GLIB_EXTERN void g_subprocess_launcher_set_stderr_file_path(GSubprocessLauncher *self,
							     const gchar *path);
_GLIB_EXTERN void g_subprocess_launcher_take_stderr_fd(GSubprocessLauncher *self, gint fd);
_GLIB_EXTERN void g_subprocess_launcher_take_fd(GSubprocessLauncher *self, gint source_fd,
						gint target_fd);
_GLIB_EXTERN void g_subprocess_launcher_close(GSubprocessLauncher *self);
_GLIB_EXTERN void g_subprocess_launcher_set_child_setup(GSubprocessLauncher *self,
							GSpawnChildSetupFunc child_setup,
							gpointer user_data,
							GDestroyNotify destroy_notify);

typedef struct _GApplication GApplication;
typedef struct _GApplicationClass GApplicationClass;
typedef struct _GApplicationCommandLine GApplicationCommandLine;
typedef struct _GApplicationCommandLineClass GApplicationCommandLineClass;
/**
 * GAction:
 *
 * An interface for activatable actions.
 */
typedef struct _GAction GAction;
typedef struct _GActionInterface GActionInterface;
/**
 * GActionGroup:
 *
 * An interface for groups of named actions.
 */
typedef struct _GActionGroup GActionGroup;
typedef struct _GActionGroupInterface GActionGroupInterface;
/**
 * GActionMap:
 *
 * An interface for action containers.
 */
typedef struct _GActionMap GActionMap;
typedef struct _GActionMapInterface GActionMapInterface;
typedef struct _GActionEntry GActionEntry;
/**
 * GSimpleAction:
 *
 * A simple implementation of #GAction.
 */
typedef struct _GSimpleAction GSimpleAction;
typedef struct _GSimpleActionGroup GSimpleActionGroup;
typedef struct _GSimpleActionGroupClass GSimpleActionGroupClass;
typedef struct _GMenuModel GMenuModel;
typedef struct _GMenuModelClass GMenuModelClass;
typedef struct _GMenuAttributeIter GMenuAttributeIter;
typedef struct _GMenuLinkIter GMenuLinkIter;
/**
 * GMenu:
 *
 * A menu model that can be modified.
 */
typedef struct _GMenu GMenu;
/**
 * GMenuItem:
 *
 * An item in a #GMenu.
 */
typedef struct _GMenuItem GMenuItem;
/**
 * GListModel:
 *
 * An interface representing a mutable list of #GObject items.
 */
typedef struct _GListModel GListModel;
typedef struct _GListModelInterface GListModelInterface;
/**
 * GListStore:
 *
 * A simple in-memory implementation of #GListModel.
 */
typedef struct _GListStore GListStore;
typedef struct _GListStoreClass GListStoreClass;
/**
 * GIcon:
 *
 * An interface for icon representations.
 */
typedef struct _GIcon GIcon;
typedef struct _GIconIface GIconIface;
typedef struct _GFileIcon GFileIcon;
typedef struct _GFileIconClass GFileIconClass;
typedef struct _GThemedIcon GThemedIcon;
typedef struct _GThemedIconClass GThemedIconClass;
typedef struct _GDBusProxy GDBusProxy;
typedef struct _GDBusProxyClass GDBusProxyClass;
typedef struct _GDBusConnection GDBusConnection;
typedef struct _GIOExtensionPoint GIOExtensionPoint;
typedef struct _GIOExtension GIOExtension;
typedef struct _GSocket GSocket;
typedef struct _GSocketClass GSocketClass;
typedef struct _GSocketAddress GSocketAddress;
typedef struct _GSocketAddressClass GSocketAddressClass;
typedef struct _GInetAddress GInetAddress;
typedef struct _GInetAddressClass GInetAddressClass;
typedef struct _GInetSocketAddress GInetSocketAddress;
typedef struct _GInetSocketAddressClass GInetSocketAddressClass;
typedef struct _GUnixSocketAddress GUnixSocketAddress;
typedef struct _GUnixSocketAddressClass GUnixSocketAddressClass;
typedef struct _GSocketClient GSocketClient;
typedef struct _GSocketClientClass GSocketClientClass;
typedef struct _GSocketConnection GSocketConnection;
typedef struct _GSocketConnectionClass GSocketConnectionClass;
typedef struct _GSocketListener GSocketListener;
typedef struct _GSocketListenerClass GSocketListenerClass;
/**
 * GSocketConnectable:
 *
 * An interface for objects that can provide a socket address.
 */
typedef struct _GSocketConnectable GSocketConnectable;
typedef struct _GMemoryInputStream GMemoryInputStream;
typedef struct _GMemoryInputStreamClass GMemoryInputStreamClass;
typedef struct _GMemoryOutputStream GMemoryOutputStream;
typedef struct _GMemoryOutputStreamClass GMemoryOutputStreamClass;
/**
 * GReallocFunc:
 * @data: the data pointer.
 * @size: the new size in bytes.
 *
 * Specifies the type of a reallocation function used by #GMemoryOutputStream.
 *
 * Returns: the callback result.
 */
typedef gpointer (*GReallocFunc)(gpointer data, gsize size);

/* ================================================================== */
/**
 * SECTION:gio-application
 * @title: GApplication
 * @short_description: Application lifecycle and command lines
 *
 * DTK GApplication implements local single-process application semantics: startup, activate, open, command-line, handle-local-options and shutdown signals, hold/release/quit, action groups and properties. There is no D-Bus, bus-name uniqueness or remote activation, and is-remote is always FALSE.
 */
/* GApplication / GApplicationCommandLine                              */
/* ================================================================== */
/**
 * G_TYPE_APPLICATION:
 *
 * The #GType identifier for #GApplication.
 */
#define G_TYPE_APPLICATION (g_application_get_type())
/**
 * G_APPLICATION:
 * @inst: the instance pointer.
 *
 * Macro or constant for APPLICATION.
 */
#define G_APPLICATION(inst) (G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_APPLICATION, GApplication))
/**
 * G_APPLICATION_CLASS:
 * @klass: the class structure.
 *
 * Casts the given pointer to #GApplicationClass.
 */
#define G_APPLICATION_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_CAST((klass), G_TYPE_APPLICATION, GApplicationClass))
/**
 * G_IS_APPLICATION:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GApplication instance.
 */
#define G_IS_APPLICATION(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_APPLICATION)
/**
 * G_IS_APPLICATION_CLASS:
 * @klass: the class structure.
 *
 * Checks whether the given pointer is a #GApplicationClass. class.
 */
#define G_IS_APPLICATION_CLASS(klass) G_TYPE_CHECK_CLASS_TYPE((klass), G_TYPE_APPLICATION)
/**
 * G_APPLICATION_GET_CLASS:
 * @inst: the instance pointer.
 *
 * Casts the given pointer to #GApplicationGetClass.
 */
#define G_APPLICATION_GET_CLASS(inst) \
	(G_TYPE_INSTANCE_GET_CLASS((inst), G_TYPE_APPLICATION, GApplicationClass))

/**
 * GApplication:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GApplication instance structure. DTK applications are local single-process objects.
 */
struct _GApplication {
	GObject parent_instance;
	gpointer priv; /* GApplicationPrivate */
};

/**
 * GApplicationClass:
 * @parent_class: the parent class structure
 * @startup: virtual method invoked on application startup
 * @activate: virtual method invoked when the application is activated
 * @open: virtual method invoked to open files
 * @command_line: virtual method invoked for command line handling
 * @local_command_line: virtual method for local command line processing
 * @before_emit: virtual method called before emitting platform data
 * @after_emit: virtual method called after emitting platform data
 * @add_platform_data: virtual method adding platform-specific data
 * @quit_mainloop: virtual method called before quitting the main loop
 * @run_mainloop: virtual method that runs the application main loop
 * @shutdown: virtual method invoked on shutdown
 * @dbus_register: virtual method for D-Bus registration
 * @dbus_unregister: virtual method for D-Bus unregistration
 * @handle_local_options: virtual method for handling local options
 * @name_lost: virtual method invoked when the application name is lost
 * @padding: reserved for future expansion
 *
 * The #GApplicationClass class structure containing virtual methods for #GApplication.
 */
struct _GApplicationClass {
	GObjectClass parent_class;
	void (*startup)(GApplication *application);
	void (*activate)(GApplication *application);
	void (*open)(GApplication *application, GFile **files, gint n_files, const gchar *hint);
	gint (*command_line)(GApplication *application, GApplicationCommandLine *command_line);
	gboolean (*local_command_line)(GApplication *application, gchar ***arguments,
				       gint *exit_status);
	void (*before_emit)(GApplication *application, GVariant *platform_data);
	void (*after_emit)(GApplication *application, GVariant *platform_data);
	void (*add_platform_data)(GApplication *application, GVariantBuilder *builder);
	void (*quit_mainloop)(GApplication *application);
	void (*run_mainloop)(GApplication *application);
	void (*shutdown)(GApplication *application);
	gboolean (*dbus_register)(GApplication *application, gpointer connection,
				  const gchar *object_path, GError **error);
	void (*dbus_unregister)(GApplication *application, gpointer connection,
				const gchar *object_path);
	gint (*handle_local_options)(GApplication *application, GVariantDict *options);
	gboolean (*name_lost)(GApplication *application);
	gpointer padding[7];
};

/**
 * G_TYPE_APPLICATION_COMMAND_LINE:
 *
 * The #GType identifier for #GApplicationCommandLine.
 */
#define G_TYPE_APPLICATION_COMMAND_LINE (g_application_command_line_get_type())
/**
 * G_APPLICATION_COMMAND_LINE:
 * @inst: the instance pointer.
 *
 * Macro or constant for APPLICATION COMMAND LINE.
 */
#define G_APPLICATION_COMMAND_LINE(inst) \
	(G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_APPLICATION_COMMAND_LINE, GApplicationCommandLine))
/**
 * G_APPLICATION_COMMAND_LINE_CLASS:
 * @klass: the class structure.
 *
 * Casts the given pointer to #GApplicationCommandLineClass.
 */
#define G_APPLICATION_COMMAND_LINE_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_CAST((klass), G_TYPE_APPLICATION_COMMAND_LINE, \
				 GApplicationCommandLineClass))
/**
 * G_IS_APPLICATION_COMMAND_LINE:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GApplicationCommandLine instance.
 */
#define G_IS_APPLICATION_COMMAND_LINE(inst) \
	G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_APPLICATION_COMMAND_LINE)
/**
 * G_IS_APPLICATION_COMMAND_LINE_CLASS:
 * @klass: the class structure.
 *
 * Checks whether the given pointer is a #GApplicationCommandLineClass. class.
 */
#define G_IS_APPLICATION_COMMAND_LINE_CLASS(klass) \
	G_TYPE_CHECK_CLASS_TYPE((klass), G_TYPE_APPLICATION_COMMAND_LINE)
/**
 * G_APPLICATION_COMMAND_LINE_GET_CLASS:
 * @inst: the instance pointer.
 *
 * Casts the given pointer to #GApplicationCommandLineGetClass.
 */
#define G_APPLICATION_COMMAND_LINE_GET_CLASS(inst) \
	(G_TYPE_INSTANCE_GET_CLASS((inst), G_TYPE_APPLICATION_COMMAND_LINE, \
				   GApplicationCommandLineClass))

/**
 * GApplicationCommandLine:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GApplicationCommandLine instance structure for a command line invocation.
 */
struct _GApplicationCommandLine {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GApplicationCommandLineClass:
 * @parent_class: the parent class structure
 * @print_literal: virtual method printing a literal message
 * @printerr_literal: virtual method printing a literal error message
 * @get_stdin: virtual method returning a standard input stream
 * @done: virtual method reporting completion
 * @padding: reserved for future expansion
 *
 * The #GApplicationCommandLineClass class structure.
 */
struct _GApplicationCommandLineClass {
	GObjectClass parent_class;
	void (*print_literal)(GApplicationCommandLine *cmdline, const gchar *message);
	void (*printerr_literal)(GApplicationCommandLine *cmdline, const gchar *message);
	GInputStream *(*get_stdin)(GApplicationCommandLine *cmdline);
	void (*done)(GApplicationCommandLine *cmdline);
	gpointer padding[10];
};

/**
 * g_application_get_type:
 *
 * Returns the #GType of #GApplication.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_application_get_type(void);
/**
 * g_application_id_is_valid:
 * @application_id: a string.
 *
 * Checks whether @application_id is a valid application ID.
 *
 * Returns: `TRUE` if @application_id is valid.
 */
_GLIB_EXTERN gboolean g_application_id_is_valid(const gchar *application_id);
/**
 * g_application_new:
 * @application_id: (nullable): a string.
 * @flags: a set of flags.
 *
 * Creates a new #GApplication with local single-process semantics.
 *
 * DTK implements GApplication with local single-process semantics; there is no D-Bus name ownership or remote activation.
 *
 * Returns: (transfer full): a newly allocated #GApplication.
 */
_GLIB_EXTERN GApplication *g_application_new(const gchar *application_id,
					     GApplicationFlags flags);
/**
 * g_application_get_application_id:
 * @application: a #GApplication.
 *
 * Returns the application ID of @application.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN const gchar *g_application_get_application_id(GApplication *application);
/**
 * g_application_set_application_id:
 * @application: a #GApplication.
 * @application_id: (nullable): a string.
 *
 * Sets the application ID of @application.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_application_set_application_id(GApplication *application,
						   const gchar *application_id);
/**
 * g_application_get_version:
 * @application: a #GApplication.
 *
 * Returns the version string of @application.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 *
 * Since: 2.80
 */
_GLIB_EXTERN const gchar *g_application_get_version(GApplication *application);
/**
 * g_application_set_version:
 * @application: a #GApplication.
 * @version: a string.
 *
 * Sets the version string of @application.
 *
 * Since: 2.80
 */
_GLIB_EXTERN void g_application_set_version(GApplication *application, const gchar *version);
/**
 * g_application_get_resource_base_path:
 * @application: a #GApplication.
 *
 * Returns the resource base path of @application.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 *
 * Since: 2.42
 */
_GLIB_EXTERN const gchar *g_application_get_resource_base_path(GApplication *application);
/**
 * g_application_set_resource_base_path:
 * @application: a #GApplication.
 * @resource_path: (nullable): a string.
 *
 * Sets the resource base path of @application.
 *
 * Since: 2.42
 */
_GLIB_EXTERN void g_application_set_resource_base_path(GApplication *application,
						       const gchar *resource_path);
/**
 * g_application_get_inactivity_timeout:
 * @application: a #GApplication.
 *
 * Returns the inactivity timeout of @application.
 *
 * Returns: the inactivity timeout in milliseconds.
 *
 * Since: 2.28
 */
_GLIB_EXTERN guint g_application_get_inactivity_timeout(GApplication *application);
/**
 * g_application_set_inactivity_timeout:
 * @application: a #GApplication.
 * @inactivity_timeout: the inactivity timeout.
 *
 * Sets the inactivity timeout of @application.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_application_set_inactivity_timeout(GApplication *application,
						       guint inactivity_timeout);
/**
 * g_application_get_flags:
 * @application: a #GApplication.
 *
 * Returns the #GApplicationFlags of @application.
 *
 * Returns: the #GApplicationFlags of @application.
 *
 * Since: 2.28
 */
_GLIB_EXTERN GApplicationFlags g_application_get_flags(GApplication *application);
/**
 * g_application_set_flags:
 * @application: a #GApplication.
 * @flags: a set of flags.
 *
 * Sets the #GApplicationFlags of @application.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_application_set_flags(GApplication *application, GApplicationFlags flags);
/**
 * g_application_set_action_group:
 * @application: a #GApplication.
 * @action_group: (nullable): a #GActionGroup.
 *
 * Sets the action group of @application.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_application_set_action_group(GApplication *application,
						 GActionGroup *action_group);
/**
 * g_application_get_is_registered:
 * @application: a #GApplication.
 *
 * Checks whether @application is registered.
 *
 * Returns: `TRUE` if @application is registered.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gboolean g_application_get_is_registered(GApplication *application);
/**
 * g_application_get_is_remote:
 * @application: a #GApplication.
 *
 * Returns whether @application is remote; always %FALSE in DTK.
 *
 * DTK applications are always local, so this always returns %FALSE.
 *
 * Returns: always %FALSE in DTK.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gboolean g_application_get_is_remote(GApplication *application);
/**
 * g_application_register:
 * @application: a #GApplication.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Registers @application locally.
 *
 * DTK registers the application locally only; no D-Bus connection is opened.
 *
 * Returns: `TRUE` on success, `FALSE` on error.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gboolean g_application_register(GApplication *application,
					     GCancellable *cancellable, GError **error);
/**
 * g_application_hold:
 * @application: a #GApplication.
 *
 * Prevents @application from exiting.
 */
_GLIB_EXTERN void g_application_hold(GApplication *application);
/**
 * g_application_release:
 * @application: a #GApplication.
 *
 * Releases a hold on @application.
 */
_GLIB_EXTERN void g_application_release(GApplication *application);
/**
 * g_application_activate:
 * @application: a #GApplication.
 *
 * Activates @application and emits ::activate.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_application_activate(GApplication *application);
/**
 * g_application_open:
 * @application: a #GApplication.
 * @files: (array length=n_files): a #GFile.
 * @n_files: the number of files.
 * @hint: a string.
 *
 * Emits ::open on @application for @files.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_application_open(GApplication *application, GFile **files, gint n_files,
				     const gchar *hint);
/**
 * g_application_run:
 * @application: a #GApplication.
 * @argc: the argument count.
 * @argv: (array length=argc) (nullable): the argument vector.
 *
 * Runs @application until it exits.
 *
 * DTK runs a local main loop and emits startup, activate and shutdown signals; remote activation is not supported.
 *
 * Returns: the application exit status.
 *
 * Since: 2.28
 */
_GLIB_EXTERN int g_application_run(GApplication *application, int argc, char **argv);
/**
 * g_application_quit:
 * @application: a #GApplication.
 *
 * Requests @application to quit.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_application_quit(GApplication *application);
/**
 * g_application_get_default:
 *
 * Returns the default #GApplication instance.
 *
 * Returns: (transfer none nullable): a #GApplication, or %NULL.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GApplication *g_application_get_default(void);
/**
 * g_application_set_default:
 * @application: (nullable): a #GApplication.
 *
 * Sets the default #GApplication instance.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_application_set_default(GApplication *application);
/**
 * g_application_mark_busy:
 * @application: a #GApplication.
 *
 * Marks @application as busy.
 *
 * Since: 2.38
 */
_GLIB_EXTERN void g_application_mark_busy(GApplication *application);
/**
 * g_application_unmark_busy:
 * @application: a #GApplication.
 *
 * Unmarks @application as busy.
 *
 * Since: 2.38
 */
_GLIB_EXTERN void g_application_unmark_busy(GApplication *application);
/**
 * g_application_get_is_busy:
 * @application: a #GApplication.
 *
 * Checks whether @application is busy.
 *
 * Returns: `TRUE` if @application is busy.
 *
 * Since: 2.44
 */
_GLIB_EXTERN gboolean g_application_get_is_busy(GApplication *application);
/**
 * g_application_add_main_option_entries:
 * @application: a #GApplication.
 * @entries: a #GOptionEntry.
 *
 * Adds option entries to @application.
 *
 * Since: 2.40
 */
_GLIB_EXTERN void g_application_add_main_option_entries(GApplication *application,
							const GOptionEntry *entries);
/**
 * g_application_add_main_option:
 * @application: a #GApplication.
 * @long_name: the long option name.
 * @short_name: the short option character, or 0.
 * @flags: a set of flags.
 * @arg: the #GOptionArg type.
 * @description: the option description.
 * @arg_description: (nullable): the argument description.
 *
 * Adds a single option to @application.
 *
 * Since: 2.42
 */
_GLIB_EXTERN void g_application_add_main_option(GApplication *application,
						const char *long_name, char short_name,
						GOptionFlags flags, GOptionArg arg,
						const char *description,
						const char *arg_description);
/**
 * g_application_set_option_context_parameter_string:
 * @application: a #GApplication.
 * @str: (nullable): a string, or %NULL.
 *
 * Sets the parameter string shown in option help.
 *
 * Since: 2.56
 */
_GLIB_EXTERN void g_application_set_option_context_parameter_string(GApplication *application,
								    const gchar *str);
/**
 * g_application_set_option_context_summary:
 * @application: a #GApplication.
 * @summary: (nullable): a string.
 *
 * Sets the option summary shown in help.
 *
 * Since: 2.56
 */
_GLIB_EXTERN void g_application_set_option_context_summary(GApplication *application,
							   const gchar *summary);
/**
 * g_application_set_option_context_description:
 * @application: a #GApplication.
 * @description: (nullable): a string.
 *
 * Sets the option description shown in help.
 *
 * Since: 2.56
 */
_GLIB_EXTERN void g_application_set_option_context_description(GApplication *application,
							       const gchar *description);

/**
 * g_application_command_line_get_type:
 *
 * Returns the #GType of #GApplicationCommandLine.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_application_command_line_get_type(void);
/**
 * g_application_command_line_get_arguments:
 * @cmdline: a #GApplicationCommandLine.
 * @argc: (out) (optional) (nullable) (transfer full): return location for the argument count, or %NULL.
 *
 * Returns the command line arguments.
 *
 * Returns: (transfer full): a newly allocated %NULL-terminated argument array.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gchar **g_application_command_line_get_arguments(GApplicationCommandLine *cmdline,
							      int *argc);
/**
 * g_application_command_line_get_options_dict:
 * @cmdline: a #GApplicationCommandLine.
 *
 * Returns the parsed options dictionary.
 *
 * Returns: (transfer none): a #GVariantDict.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GVariantDict *g_application_command_line_get_options_dict(
	GApplicationCommandLine *cmdline);
/**
 * g_application_command_line_get_stdin:
 * @cmdline: a #GApplicationCommandLine.
 *
 * Returns a stream for standard input.
 *
 * Returns: (transfer full nullable): a newly allocated #GInputStream, or %NULL.
 *
 * Since: 2.34
 */
_GLIB_EXTERN GInputStream *g_application_command_line_get_stdin(GApplicationCommandLine *cmdline);
/**
 * g_application_command_line_get_environ:
 * @cmdline: a #GApplicationCommandLine.
 *
 * Returns the environment of the invocation.
 *
 * Returns: (transfer none nullable): a %NULL-terminated environment array.
 *
 * Since: 2.28
 */
_GLIB_EXTERN const gchar *const *g_application_command_line_get_environ(
	GApplicationCommandLine *cmdline);
/**
 * g_application_command_line_getenv:
 * @cmdline: a #GApplicationCommandLine.
 * @name: a name.
 *
 * Returns an environment variable value.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN const gchar *g_application_command_line_getenv(GApplicationCommandLine *cmdline,
							     const gchar *name);
/**
 * g_application_command_line_get_cwd:
 * @cmdline: a #GApplicationCommandLine.
 *
 * Returns the working directory of the invocation.
 *
 * Returns: (transfer none nullable): a string, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN const gchar *g_application_command_line_get_cwd(GApplicationCommandLine *cmdline);
/**
 * g_application_command_line_get_is_remote:
 * @cmdline: a #GApplicationCommandLine.
 *
 * Returns whether the invocation is remote; always %FALSE in DTK.
 *
 * DTK command lines are always local, so this always returns %FALSE.
 *
 * Returns: always %FALSE in DTK.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gboolean g_application_command_line_get_is_remote(
	GApplicationCommandLine *cmdline);
/**
 * g_application_command_line_print_literal:
 * @cmdline: a #GApplicationCommandLine.
 * @message: an error message.
 *
 * Prints a literal message to standard output.
 *
 * Since: 2.80
 */
_GLIB_EXTERN void g_application_command_line_print_literal(GApplicationCommandLine *cmdline,
							   const gchar *message);
/**
 * g_application_command_line_printerr_literal:
 * @cmdline: a #GApplicationCommandLine.
 * @message: an error message.
 *
 * Prints a literal message to standard error.
 *
 * Since: 2.80
 */
_GLIB_EXTERN void g_application_command_line_printerr_literal(GApplicationCommandLine *cmdline,
							      const gchar *message);
/**
 * g_application_command_line_print:
 * @cmdline: a #GApplicationCommandLine.
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Prints a formatted message to standard output.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_application_command_line_print(GApplicationCommandLine *cmdline,
						   const gchar *format, ...)
	G_GNUC_PRINTF(2, 3);
/**
 * g_application_command_line_printerr:
 * @cmdline: a #GApplicationCommandLine.
 * @format: a printf-style format string.
 * @...: additional arguments according to @format.
 *
 * Prints a formatted message to standard error.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_application_command_line_printerr(GApplicationCommandLine *cmdline,
						      const gchar *format, ...) G_GNUC_PRINTF(2, 3);
/**
 * g_application_command_line_get_exit_status:
 * @cmdline: a #GApplicationCommandLine.
 *
 * Returns the exit status of the invocation.
 *
 * Returns: the exit status.
 *
 * Since: 2.28
 */
_GLIB_EXTERN int g_application_command_line_get_exit_status(GApplicationCommandLine *cmdline);
/**
 * g_application_command_line_set_exit_status:
 * @cmdline: a #GApplicationCommandLine.
 * @exit_status: the exit status to store.
 *
 * Sets the exit status of the invocation.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_application_command_line_set_exit_status(GApplicationCommandLine *cmdline,
							     int exit_status);
/**
 * g_application_command_line_get_platform_data:
 * @cmdline: a #GApplicationCommandLine.
 *
 * Returns platform data for the invocation.
 *
 * DTK returns %NULL because no D-Bus platform data exists.
 *
 * Returns: (transfer full nullable): a newly allocated #GVariant, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN GVariant *g_application_command_line_get_platform_data(
	GApplicationCommandLine *cmdline);
/**
 * g_application_command_line_create_file_for_arg:
 * @cmdline: a #GApplicationCommandLine.
 * @arg: the argument.
 *
 * Creates a #GFile for a command line argument.
 *
 * Returns: (transfer full): a newly allocated #GFile.
 *
 * Since: 2.36
 */
_GLIB_EXTERN GFile *g_application_command_line_create_file_for_arg(
	GApplicationCommandLine *cmdline, const gchar *arg);
/**
 * g_application_command_line_done:
 * @cmdline: a #GApplicationCommandLine.
 *
 * Reports that the command line invocation is complete.
 *
 * Since: 2.80
 */
_GLIB_EXTERN void g_application_command_line_done(GApplicationCommandLine *cmdline);

/* ================================================================== */
/**
 * SECTION:gio-actions
 * @title: Actions
 * @short_description: Named actions and action groups
 *
 * GAction, GActionGroup and GActionMap provide the standard action interfaces. GSimpleAction and GSimpleActionGroup are local in-process implementations with optional state and parameter types.
 */
/* GAction / GActionGroup / GActionMap / GSimpleAction                 */
/* ================================================================== */
/**
 * G_TYPE_ACTION:
 *
 * The #GType identifier for #GAction.
 */
#define G_TYPE_ACTION (g_action_get_type())
/**
 * G_ACTION:
 * @inst: the instance pointer.
 *
 * Macro or constant for ACTION.
 */
#define G_ACTION(inst) (G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_ACTION, GAction))
/**
 * G_IS_ACTION:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GAction instance.
 */
#define G_IS_ACTION(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_ACTION)
/**
 * G_ACTION_GET_IFACE:
 * @inst: the instance pointer.
 *
 * Returns the interface structure of the given #GAction instance.
 */
#define G_ACTION_GET_IFACE(inst) \
	(G_TYPE_INSTANCE_GET_INTERFACE((inst), G_TYPE_ACTION, GActionInterface))

/**
 * GActionInterface:
 * @g_iface: the parent interface structure
 * @get_name: virtual method returning the action name
 * @get_parameter_type: virtual method returning the parameter type
 * @get_state_type: virtual method returning the state type
 * @get_state_hint: virtual method returning the state hint
 * @get_enabled: virtual method returning whether the action is enabled
 * @get_state: virtual method returning the action state
 * @change_state: virtual method requesting a state change
 * @activate: virtual method invoked when the application is activated
 *
 * The #GActionInterface virtual table implemented by action types.
 */
struct _GActionInterface {
	GTypeInterface g_iface;
	const gchar *(*get_name)(GAction *action);
	const GVariantType *(*get_parameter_type)(GAction *action);
	const GVariantType *(*get_state_type)(GAction *action);
	GVariant *(*get_state_hint)(GAction *action);
	gboolean (*get_enabled)(GAction *action);
	GVariant *(*get_state)(GAction *action);
	void (*change_state)(GAction *action, GVariant *value);
	void (*activate)(GAction *action, GVariant *parameter);
};

/**
 * G_TYPE_ACTION_GROUP:
 *
 * The #GType identifier for #GActionGroup.
 */
#define G_TYPE_ACTION_GROUP (g_action_group_get_type())
/**
 * G_ACTION_GROUP:
 * @inst: the instance pointer.
 *
 * Macro or constant for ACTION GROUP.
 */
#define G_ACTION_GROUP(inst) (G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_ACTION_GROUP, GActionGroup))
/**
 * G_IS_ACTION_GROUP:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GActionGroup instance.
 */
#define G_IS_ACTION_GROUP(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_ACTION_GROUP)
/**
 * G_ACTION_GROUP_GET_IFACE:
 * @inst: the instance pointer.
 *
 * Returns the interface structure of the given #GActionGroup instance.
 */
#define G_ACTION_GROUP_GET_IFACE(inst) \
	(G_TYPE_INSTANCE_GET_INTERFACE((inst), G_TYPE_ACTION_GROUP, GActionGroupInterface))

/**
 * GActionGroupInterface:
 * @g_iface: the parent interface structure
 * @has_action: virtual method checking for an action
 * @list_actions: virtual method listing action names
 * @get_action_enabled: virtual method returning whether a named action is enabled
 * @get_action_parameter_type: virtual method returning a named action parameter type
 * @get_action_state_type: virtual method returning a named action state type
 * @get_action_state_hint: virtual method returning a named action state hint
 * @get_action_state: virtual method returning a named action state
 * @change_action_state: virtual method changing an action state
 * @activate_action: virtual method activating an action
 * @action_added: virtual method emitting ::action-added
 * @action_removed: virtual method emitting ::action-removed
 * @action_enabled_changed: virtual method emitting ::action-enabled-changed
 * @action_state_changed: virtual method emitting ::action-state-changed
 * @query_action: virtual method querying action properties
 *
 * The #GActionGroupInterface virtual table for groups of named actions.
 */
struct _GActionGroupInterface {
	GTypeInterface g_iface;
	gboolean (*has_action)(GActionGroup *action_group, const gchar *action_name);
	gchar **(*list_actions)(GActionGroup *action_group);
	gboolean (*get_action_enabled)(GActionGroup *action_group, const gchar *action_name);
	const GVariantType *(*get_action_parameter_type)(GActionGroup *action_group,
							 const gchar *action_name);
	const GVariantType *(*get_action_state_type)(GActionGroup *action_group,
						     const gchar *action_name);
	GVariant *(*get_action_state_hint)(GActionGroup *action_group, const gchar *action_name);
	GVariant *(*get_action_state)(GActionGroup *action_group, const gchar *action_name);
	void (*change_action_state)(GActionGroup *action_group, const gchar *action_name,
				    GVariant *value);
	void (*activate_action)(GActionGroup *action_group, const gchar *action_name,
				GVariant *parameter);
	void (*action_added)(GActionGroup *action_group, const gchar *action_name);
	void (*action_removed)(GActionGroup *action_group, const gchar *action_name);
	void (*action_enabled_changed)(GActionGroup *action_group, const gchar *action_name,
				       gboolean enabled);
	void (*action_state_changed)(GActionGroup *action_group, const gchar *action_name,
				     GVariant *state);
	gboolean (*query_action)(GActionGroup *action_group, const gchar *action_name,
				 gboolean *enabled, const GVariantType **parameter_type,
				 const GVariantType **state_type, GVariant **state_hint,
				 GVariant **state);
};

/**
 * G_TYPE_ACTION_MAP:
 *
 * The #GType identifier for #GActionMap.
 */
#define G_TYPE_ACTION_MAP (g_action_map_get_type())
/**
 * G_ACTION_MAP:
 * @inst: the instance pointer.
 *
 * Macro or constant for ACTION MAP.
 */
#define G_ACTION_MAP(inst) (G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_ACTION_MAP, GActionMap))
/**
 * G_IS_ACTION_MAP:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GActionMap instance.
 */
#define G_IS_ACTION_MAP(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_ACTION_MAP)
/**
 * G_ACTION_MAP_GET_IFACE:
 * @inst: the instance pointer.
 *
 * Returns the interface structure of the given #GActionMap instance.
 */
#define G_ACTION_MAP_GET_IFACE(inst) \
	(G_TYPE_INSTANCE_GET_INTERFACE((inst), G_TYPE_ACTION_MAP, GActionMapInterface))

/**
 * GActionMapInterface:
 * @g_iface: the parent interface structure
 * @lookup_action: virtual method looking up an action
 * @add_action: virtual method adding an action
 * @remove_action: virtual method removing an action
 *
 * The #GActionMapInterface virtual table for action containers.
 */
struct _GActionMapInterface {
	GTypeInterface g_iface;
	GAction *(*lookup_action)(GActionMap *action_map, const gchar *action_name);
	void (*add_action)(GActionMap *action_map, GAction *action);
	void (*remove_action)(GActionMap *action_map, const gchar *action_name);
};

/**
 * GActionEntry:
 * @name: the name
 * @activate: virtual method invoked when the application is activated
 * @parameter_type: the parameter type string
 * @state: the initial state string
 * @change_state: virtual method requesting a state change
 * @padding: reserved for future expansion
 *
 * The #GActionEntry structure describes an action for g_action_map_add_action_entries().
 */
struct _GActionEntry {
	const gchar *name;
	void (*activate)(GSimpleAction *action, GVariant *parameter, gpointer user_data);
	const gchar *parameter_type;
	const gchar *state;
	void (*change_state)(GSimpleAction *action, GVariant *value, gpointer user_data);
	gsize padding[3];
};

/**
 * g_action_get_type:
 *
 * Returns the #GType of the #GAction interface.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_action_get_type(void);
/**
 * g_action_get_name:
 * @action: an action name or description.
 *
 * Returns the name of @action.
 *
 * Returns: (transfer none): a string.
 *
 * Since: 2.28
 */
_GLIB_EXTERN const gchar *g_action_get_name(GAction *action);
/**
 * g_action_get_parameter_type:
 * @action: an action name or description.
 *
 * Returns the parameter #GVariantType of @action.
 *
 * Returns: (transfer none nullable): a #GVariantType, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN const GVariantType *g_action_get_parameter_type(GAction *action);
/**
 * g_action_get_state_type:
 * @action: an action name or description.
 *
 * Returns the state #GVariantType of @action.
 *
 * Returns: (transfer none nullable): a #GVariantType, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN const GVariantType *g_action_get_state_type(GAction *action);
/**
 * g_action_get_state_hint:
 * @action: an action name or description.
 *
 * Returns a hint about the state of @action.
 *
 * Returns: (transfer full nullable): a newly allocated #GVariant, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN GVariant *g_action_get_state_hint(GAction *action);
/**
 * g_action_get_enabled:
 * @action: an action name or description.
 *
 * Checks whether @action is enabled.
 *
 * Returns: `TRUE` if @action is enabled.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gboolean g_action_get_enabled(GAction *action);
/**
 * g_action_get_state:
 * @action: an action name or description.
 *
 * Returns the current state of @action.
 *
 * Returns: (transfer full nullable): a newly allocated #GVariant, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN GVariant *g_action_get_state(GAction *action);
/**
 * g_action_change_state:
 * @action: an action name or description.
 * @value: a value.
 *
 * Requests @action to change to @value.
 *
 * Since: 2.30
 */
_GLIB_EXTERN void g_action_change_state(GAction *action, GVariant *value);
/**
 * g_action_activate:
 * @action: an action name or description.
 * @parameter: (nullable): a #GVariant parameter, or %NULL.
 *
 * Activates @action with @parameter.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_action_activate(GAction *action, GVariant *parameter);
/**
 * g_action_name_is_valid:
 * @action_name: an action name.
 *
 * Checks whether @action_name is valid.
 *
 * Returns: `TRUE` if @action_name is valid.
 *
 * Since: 2.38
 */
_GLIB_EXTERN gboolean g_action_name_is_valid(const gchar *action_name);
/**
 * g_action_parse_detailed_name:
 * @detailed_name: a string.
 * @action_name: (out) (optional) (nullable) (transfer full): an action name.
 * @target_value: (out) (optional) (nullable) (transfer full): a #GVariant.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Parses a detailed action name into name and target.
 *
 * Returns: `TRUE` on success, `FALSE` on error.
 *
 * Since: 2.38
 */
_GLIB_EXTERN gboolean g_action_parse_detailed_name(const gchar *detailed_name,
						   gchar **action_name,
						   GVariant **target_value, GError **error);
/**
 * g_action_print_detailed_name:
 * @action_name: an action name.
 * @target_value: (nullable): a #GVariant.
 *
 * Formats a detailed action name.
 *
 * Returns: (transfer full): a newly allocated string.
 *
 * Since: 2.38
 */
_GLIB_EXTERN gchar *g_action_print_detailed_name(const gchar *action_name,
						 GVariant *target_value);

/**
 * g_action_group_get_type:
 *
 * Returns the #GType of the #GActionGroup interface.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_action_group_get_type(void);
/**
 * g_action_group_has_action:
 * @action_group: a #GActionGroup.
 * @action_name: an action name.
 *
 * Checks whether @action_group contains @action_name.
 *
 * Returns: `TRUE` if @action_name exists.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gboolean g_action_group_has_action(GActionGroup *action_group,
						const gchar *action_name);
/**
 * g_action_group_list_actions:
 * @action_group: a #GActionGroup.
 *
 * Returns the names of all actions in @action_group.
 *
 * Returns: (transfer full): a newly allocated %NULL-terminated array of action names.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gchar **g_action_group_list_actions(GActionGroup *action_group);
/**
 * g_action_group_get_action_parameter_type:
 * @action_group: a #GActionGroup.
 * @action_name: an action name.
 *
 * Returns the parameter type of @action_name.
 *
 * Returns: (transfer none nullable): a #GVariantType, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN const GVariantType *g_action_group_get_action_parameter_type(
	GActionGroup *action_group, const gchar *action_name);
/**
 * g_action_group_get_action_state_type:
 * @action_group: a #GActionGroup.
 * @action_name: an action name.
 *
 * Returns the state type of @action_name.
 *
 * Returns: (transfer none nullable): a #GVariantType, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN const GVariantType *g_action_group_get_action_state_type(
	GActionGroup *action_group, const gchar *action_name);
/**
 * g_action_group_get_action_state_hint:
 * @action_group: a #GActionGroup.
 * @action_name: an action name.
 *
 * Returns a state hint for @action_name.
 *
 * Returns: (transfer full nullable): a newly allocated #GVariant, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN GVariant *g_action_group_get_action_state_hint(GActionGroup *action_group,
							    const gchar *action_name);
/**
 * g_action_group_get_action_enabled:
 * @action_group: a #GActionGroup.
 * @action_name: an action name.
 *
 * Checks whether @action_name is enabled.
 *
 * Returns: `TRUE` if @action_name is enabled.
 *
 * Since: 2.28
 */
_GLIB_EXTERN gboolean g_action_group_get_action_enabled(GActionGroup *action_group,
							const gchar *action_name);
/**
 * g_action_group_get_action_state:
 * @action_group: a #GActionGroup.
 * @action_name: an action name.
 *
 * Returns the state of @action_name.
 *
 * Returns: (transfer full nullable): a newly allocated #GVariant, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN GVariant *g_action_group_get_action_state(GActionGroup *action_group,
						       const gchar *action_name);
/**
 * g_action_group_change_action_state:
 * @action_group: a #GActionGroup.
 * @action_name: an action name.
 * @value: a value.
 *
 * Requests a state change for @action_name.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_action_group_change_action_state(GActionGroup *action_group,
						     const gchar *action_name,
						     GVariant *value);
/**
 * g_action_group_activate_action:
 * @action_group: a #GActionGroup.
 * @action_name: an action name.
 * @parameter: (nullable): a #GVariant parameter, or %NULL.
 *
 * Activates @action_name with @parameter.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_action_group_activate_action(GActionGroup *action_group,
						 const gchar *action_name,
						 GVariant *parameter);
/**
 * g_action_group_action_added:
 * @action_group: a #GActionGroup.
 * @action_name: an action name.
 *
 * Emits ::action-added for @action_name.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_action_group_action_added(GActionGroup *action_group,
					      const gchar *action_name);
/**
 * g_action_group_action_removed:
 * @action_group: a #GActionGroup.
 * @action_name: an action name.
 *
 * Emits ::action-removed for @action_name.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_action_group_action_removed(GActionGroup *action_group,
						const gchar *action_name);
/**
 * g_action_group_action_enabled_changed:
 * @action_group: a #GActionGroup.
 * @action_name: an action name.
 * @enabled: a boolean flag.
 *
 * Emits ::action-enabled-changed for @action_name.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_action_group_action_enabled_changed(GActionGroup *action_group,
							const gchar *action_name,
							gboolean enabled);
/**
 * g_action_group_action_state_changed:
 * @action_group: a #GActionGroup.
 * @action_name: an action name.
 * @state: a #GVariant state.
 *
 * Emits ::action-state-changed for @action_name.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_action_group_action_state_changed(GActionGroup *action_group,
						      const gchar *action_name,
						      GVariant *state);
/**
 * g_action_group_query_action:
 * @action_group: a #GActionGroup.
 * @action_name: an action name.
 * @enabled: (out) (transfer full): a boolean.
 * @parameter_type: (out) (optional) (nullable) (transfer none): a #GVariantType.
 * @state_type: (out) (optional) (nullable) (transfer none): a #GVariantType.
 * @state_hint: (out) (optional) (nullable) (transfer full): a #GVariant.
 * @state: (out) (optional) (nullable) (transfer full): a #GVariant state.
 *
 * Queries multiple properties of @action_name at once.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_action_group_query_action(GActionGroup *action_group,
						  const gchar *action_name,
						  gboolean *enabled,
						  const GVariantType **parameter_type,
						  const GVariantType **state_type,
						  GVariant **state_hint, GVariant **state);

/**
 * g_action_map_get_type:
 *
 * Returns the #GType of the #GActionMap interface.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_action_map_get_type(void);
/**
 * g_action_map_lookup_action:
 * @action_map: a #GActionMap.
 * @action_name: an action name.
 *
 * Looks up an action by name in @action_map.
 *
 * Returns: (transfer none nullable): the #GAction, or %NULL.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GAction *g_action_map_lookup_action(GActionMap *action_map,
						 const gchar *action_name);
/**
 * g_action_map_add_action:
 * @action_map: a #GActionMap.
 * @action: an action name or description.
 *
 * Adds @action to @action_map.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_action_map_add_action(GActionMap *action_map, GAction *action);
/**
 * g_action_map_remove_action:
 * @action_map: a #GActionMap.
 * @action_name: an action name.
 *
 * Removes @action_name from @action_map.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_action_map_remove_action(GActionMap *action_map,
					     const gchar *action_name);
/**
 * g_action_map_add_action_entries:
 * @action_map: a #GActionMap.
 * @entries: (array length=n_entries): a #GActionEntry.
 * @n_entries: the number of entries.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Adds an array of action entries to @action_map.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_action_map_add_action_entries(GActionMap *action_map,
						  const GActionEntry *entries,
						  gint n_entries, gpointer user_data);
/**
 * g_action_map_remove_action_entries:
 * @action_map: a #GActionMap.
 * @entries: (array length=n_entries): a #GActionEntry.
 * @n_entries: the number of entries.
 *
 * Removes an array of action entries from @action_map.
 *
 * Since: 2.78
 */
_GLIB_EXTERN void g_action_map_remove_action_entries(GActionMap *action_map,
						     const GActionEntry *entries,
						     gint n_entries);

/**
 * G_TYPE_SIMPLE_ACTION:
 *
 * The #GType identifier for #GSimpleAction.
 */
#define G_TYPE_SIMPLE_ACTION (g_simple_action_get_type())
/**
 * G_SIMPLE_ACTION:
 * @inst: the instance pointer.
 *
 * Macro or constant for SIMPLE ACTION.
 */
#define G_SIMPLE_ACTION(inst) (G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_SIMPLE_ACTION, GSimpleAction))
/**
 * G_IS_SIMPLE_ACTION:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GSimpleAction instance.
 */
#define G_IS_SIMPLE_ACTION(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_SIMPLE_ACTION)
/**
 * g_simple_action_get_type:
 *
 * Returns the #GType of #GSimpleAction.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_simple_action_get_type(void);
/**
 * g_simple_action_new:
 * @name: a name.
 * @parameter_type: (nullable): a #GVariantType.
 *
 * Creates a new stateless #GSimpleAction.
 *
 * Returns: (transfer full): a newly allocated #GSimpleAction.
 *
 * Since: 2.28
 */
_GLIB_EXTERN GSimpleAction *g_simple_action_new(const gchar *name,
						const GVariantType *parameter_type);
/**
 * g_simple_action_new_stateful:
 * @name: a name.
 * @parameter_type: (nullable): a #GVariantType.
 * @state: a #GVariant state.
 *
 * Creates a new stateful #GSimpleAction.
 *
 * Returns: (transfer full): a newly allocated #GSimpleAction.
 *
 * Since: 2.28
 */
_GLIB_EXTERN GSimpleAction *g_simple_action_new_stateful(const gchar *name,
							 const GVariantType *parameter_type,
							 GVariant *state);
/**
 * g_simple_action_set_enabled:
 * @simple: a #GSimpleAction.
 * @enabled: a boolean flag.
 *
 * Sets whether @simple is enabled.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_simple_action_set_enabled(GSimpleAction *simple, gboolean enabled);
/**
 * g_simple_action_set_state:
 * @simple: a #GSimpleAction.
 * @value: a value.
 *
 * Sets the state of @simple.
 *
 * Since: 2.30
 */
_GLIB_EXTERN void g_simple_action_set_state(GSimpleAction *simple, GVariant *value);
/**
 * g_simple_action_set_state_hint:
 * @simple: a #GSimpleAction.
 * @state_hint: (nullable): a #GVariant.
 *
 * Sets the state hint of @simple.
 *
 * Since: 2.44
 */
_GLIB_EXTERN void g_simple_action_set_state_hint(GSimpleAction *simple, GVariant *state_hint);

/**
 * G_TYPE_SIMPLE_ACTION_GROUP:
 *
 * The #GType identifier for #GSimpleActionGroup.
 */
#define G_TYPE_SIMPLE_ACTION_GROUP (g_simple_action_group_get_type())
/**
 * G_SIMPLE_ACTION_GROUP:
 * @inst: the instance pointer.
 *
 * Macro or constant for SIMPLE ACTION GROUP.
 */
#define G_SIMPLE_ACTION_GROUP(inst) \
	(G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_SIMPLE_ACTION_GROUP, GSimpleActionGroup))
/**
 * G_SIMPLE_ACTION_GROUP_CLASS:
 * @klass: the class structure.
 *
 * Casts the given pointer to #GSimpleActionGroupClass.
 */
#define G_SIMPLE_ACTION_GROUP_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_CAST((klass), G_TYPE_SIMPLE_ACTION_GROUP, GSimpleActionGroupClass))
/**
 * G_IS_SIMPLE_ACTION_GROUP:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GSimpleActionGroup instance.
 */
#define G_IS_SIMPLE_ACTION_GROUP(inst) \
	G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_SIMPLE_ACTION_GROUP)
/**
 * G_IS_SIMPLE_ACTION_GROUP_CLASS:
 * @klass: the class structure.
 *
 * Checks whether the given pointer is a #GSimpleActionGroupClass. class.
 */
#define G_IS_SIMPLE_ACTION_GROUP_CLASS(klass) \
	G_TYPE_CHECK_CLASS_TYPE((klass), G_TYPE_SIMPLE_ACTION_GROUP)
/**
 * G_SIMPLE_ACTION_GROUP_GET_CLASS:
 * @inst: the instance pointer.
 *
 * Casts the given pointer to #GSimpleActionGroupGetClass.
 */
#define G_SIMPLE_ACTION_GROUP_GET_CLASS(inst) \
	(G_TYPE_INSTANCE_GET_CLASS((inst), G_TYPE_SIMPLE_ACTION_GROUP, GSimpleActionGroupClass))
/**
 * GSimpleActionGroup:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GSimpleActionGroup instance structure implements #GActionGroup and #GActionMap locally.
 */
struct _GSimpleActionGroup {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GSimpleActionGroupClass:
 * @parent_class: the parent class structure
 * @padding: reserved for future expansion
 *
 * The #GSimpleActionGroupClass class structure.
 */
struct _GSimpleActionGroupClass {
	GObjectClass parent_class;
	gpointer padding[12];
};
/**
 * g_simple_action_group_get_type:
 *
 * Returns the #GType of #GSimpleActionGroup.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_simple_action_group_get_type(void);
/**
 * g_simple_action_group_new:
 *
 * Creates a new #GSimpleActionGroup.
 *
 * Returns: (transfer full): a newly allocated #GSimpleActionGroup.
 *
 * Since: 2.28
 */
_GLIB_EXTERN GSimpleActionGroup *g_simple_action_group_new(void);
/**
 * g_simple_action_group_lookup:
 * @simple: a #GSimpleActionGroup.
 * @action_name: an action name.
 *
 * Looks up an action in @simple.
 *
 * Returns: (transfer none): the #GAction, or %NULL.
 *
 * Since: 2.28
 */
_GLIB_EXTERN GAction *g_simple_action_group_lookup(GSimpleActionGroup *simple,
						   const gchar *action_name);
/**
 * g_simple_action_group_insert:
 * @simple: a #GSimpleActionGroup.
 * @action: an action name or description.
 *
 * Inserts @action into @simple.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_simple_action_group_insert(GSimpleActionGroup *simple, GAction *action);
/**
 * g_simple_action_group_remove:
 * @simple: a #GSimpleActionGroup.
 * @action_name: an action name.
 *
 * Removes @action_name from @simple.
 *
 * Since: 2.28
 */
_GLIB_EXTERN void g_simple_action_group_remove(GSimpleActionGroup *simple,
					       const gchar *action_name);
/**
 * g_simple_action_group_add_entries:
 * @simple: a #GSimpleActionGroup.
 * @entries: (array length=n_entries): a #GActionEntry.
 * @n_entries: the number of entries.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Adds an array of action entries to @simple.
 *
 * Since: 2.30
 */
_GLIB_EXTERN void g_simple_action_group_add_entries(GSimpleActionGroup *simple,
						    const GActionEntry *entries,
						    gint n_entries, gpointer user_data);

/* ================================================================== */
/**
 * SECTION:gio-menu
 * @title: Menus
 * @short_description: Menu models, menus and menu items
 *
 * GMenuModel provides the abstract menu model interface with attribute and link iterators. GMenu and GMenuItem are concrete editable menu implementations used by GApplication.
 */
/* GMenuModel / GMenu / GMenuItem                                      */
/* ================================================================== */
/**
 * G_MENU_ATTRIBUTE_ACTION:
 *
 * Menu attribute name for ACTION.
 */
#define G_MENU_ATTRIBUTE_ACTION "action"
/**
 * G_MENU_ATTRIBUTE_ACTION_NAMESPACE:
 *
 * Menu attribute name for ACTION NAMESPACE.
 */
#define G_MENU_ATTRIBUTE_ACTION_NAMESPACE "action-namespace"
/**
 * G_MENU_ATTRIBUTE_TARGET:
 *
 * Menu attribute name for TARGET.
 */
#define G_MENU_ATTRIBUTE_TARGET "target"
/**
 * G_MENU_ATTRIBUTE_LABEL:
 *
 * Menu attribute name for LABEL.
 */
#define G_MENU_ATTRIBUTE_LABEL "label"
/**
 * G_MENU_ATTRIBUTE_ICON:
 *
 * Menu attribute name for ICON.
 */
#define G_MENU_ATTRIBUTE_ICON "icon"
/**
 * G_MENU_LINK_SUBMENU:
 *
 * Menu link name for SUBMENU.
 */
#define G_MENU_LINK_SUBMENU "submenu"
/**
 * G_MENU_LINK_SECTION:
 *
 * Menu link name for SECTION.
 */
#define G_MENU_LINK_SECTION "section"

/**
 * G_TYPE_MENU_MODEL:
 *
 * The #GType identifier for #GMenuModel.
 */
#define G_TYPE_MENU_MODEL (g_menu_model_get_type())
/**
 * G_MENU_MODEL:
 * @inst: the instance pointer.
 *
 * Macro or constant for MENU MODEL.
 */
#define G_MENU_MODEL(inst) (G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_MENU_MODEL, GMenuModel))
/**
 * G_MENU_MODEL_CLASS:
 * @klass: the class structure.
 *
 * Casts the given pointer to #GMenuModelClass.
 */
#define G_MENU_MODEL_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_CAST((klass), G_TYPE_MENU_MODEL, GMenuModelClass))
/**
 * G_IS_MENU_MODEL:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GMenuModel instance.
 */
#define G_IS_MENU_MODEL(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_MENU_MODEL)
/**
 * G_IS_MENU_MODEL_CLASS:
 * @klass: the class structure.
 *
 * Checks whether the given pointer is a #GMenuModelClass. class.
 */
#define G_IS_MENU_MODEL_CLASS(klass) G_TYPE_CHECK_CLASS_TYPE((klass), G_TYPE_MENU_MODEL)
/**
 * G_MENU_MODEL_GET_CLASS:
 * @inst: the instance pointer.
 *
 * Casts the given pointer to #GMenuModelGetClass.
 */
#define G_MENU_MODEL_GET_CLASS(inst) \
	(G_TYPE_INSTANCE_GET_CLASS((inst), G_TYPE_MENU_MODEL, GMenuModelClass))

/**
 * GMenuModel:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GMenuModel instance structure represents an abstract menu model.
 */
struct _GMenuModel {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GMenuModelClass:
 * @parent_class: the parent class structure
 * @is_mutable: virtual method checking mutability
 * @get_n_items: virtual method returning the number of items
 * @get_item_attributes: virtual method returning item attributes
 * @iterate_item_attributes: virtual method returning an attribute iterator
 * @get_item_attribute_value: virtual method returning a single attribute value
 * @get_item_links: virtual method returning item links
 * @iterate_item_links: virtual method returning a link iterator
 * @get_item_link: virtual method returning a single link
 *
 * The #GMenuModelClass class structure containing virtual methods for menu models.
 */
struct _GMenuModelClass {
	GObjectClass parent_class;
	gboolean (*is_mutable)(GMenuModel *model);
	gint (*get_n_items)(GMenuModel *model);
	void (*get_item_attributes)(GMenuModel *model, gint item_index, GHashTable **attributes);
	GMenuAttributeIter *(*iterate_item_attributes)(GMenuModel *model, gint item_index);
	GVariant *(*get_item_attribute_value)(GMenuModel *model, gint item_index,
					      const gchar *attribute,
					      const GVariantType *expected_type);
	void (*get_item_links)(GMenuModel *model, gint item_index, GHashTable **links);
	GMenuLinkIter *(*iterate_item_links)(GMenuModel *model, gint item_index);
	GMenuModel *(*get_item_link)(GMenuModel *model, gint item_index, const gchar *link);
};

/**
 * G_TYPE_MENU_ATTRIBUTE_ITER:
 *
 * The #GType identifier for #GMenuAttributeIter.
 */
#define G_TYPE_MENU_ATTRIBUTE_ITER (g_menu_attribute_iter_get_type())
/**
 * G_MENU_ATTRIBUTE_ITER:
 * @inst: the instance pointer.
 *
 * Menu attribute name for ITER.
 */
#define G_MENU_ATTRIBUTE_ITER(inst) \
	(G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_MENU_ATTRIBUTE_ITER, GMenuAttributeIter))
/**
 * G_MENU_ATTRIBUTE_ITER_CLASS:
 * @klass: the class structure.
 *
 * Casts the given pointer to #GMenuAttributeIterClass.
 */
#define G_MENU_ATTRIBUTE_ITER_CLASS(klass) \
	(G_TYPE_CHECK_CLASS_CAST((klass), G_TYPE_MENU_ATTRIBUTE_ITER, GMenuAttributeIterClass))
/**
 * G_IS_MENU_ATTRIBUTE_ITER:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GMenuAttributeIter instance.
 */
#define G_IS_MENU_ATTRIBUTE_ITER(inst) \
	G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_MENU_ATTRIBUTE_ITER)
/**
 * G_MENU_ATTRIBUTE_ITER_GET_CLASS:
 * @inst: the instance pointer.
 *
 * Casts the given pointer to #GMenuAttributeIterGetClass.
 */
#define G_MENU_ATTRIBUTE_ITER_GET_CLASS(inst) \
	(G_TYPE_INSTANCE_GET_CLASS((inst), G_TYPE_MENU_ATTRIBUTE_ITER, GMenuAttributeIterClass))
typedef struct _GMenuAttributeIterClass GMenuAttributeIterClass;
/**
 * GMenuAttributeIter:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GMenuAttributeIter instance structure iterates menu item attributes.
 */
struct _GMenuAttributeIter {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GMenuAttributeIterClass:
 * @parent_class: the parent class structure
 * @get_next: virtual method advancing the iterator
 *
 * The #GMenuAttributeIterClass class structure.
 */
struct _GMenuAttributeIterClass {
	GObjectClass parent_class;
	gboolean (*get_next)(GMenuAttributeIter *iter, const gchar **out_name, GVariant **value);
};
/**
 * G_TYPE_MENU_LINK_ITER:
 *
 * The #GType identifier for #GMenuLinkIter.
 */
#define G_TYPE_MENU_LINK_ITER (g_menu_link_iter_get_type())
typedef struct _GMenuLinkIterClass GMenuLinkIterClass;
/**
 * GMenuLinkIter:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GMenuLinkIter instance structure iterates menu item links.
 */
struct _GMenuLinkIter {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GMenuLinkIterClass:
 * @parent_class: the parent class structure
 * @get_next: virtual method advancing the iterator
 *
 * The #GMenuLinkIterClass class structure.
 */
struct _GMenuLinkIterClass {
	GObjectClass parent_class;
	gboolean (*get_next)(GMenuLinkIter *iter, const gchar **out_link, GMenuModel **value);
};
/**
 * G_MENU_LINK_ITER:
 * @inst: the instance pointer.
 *
 * Menu link name for ITER.
 */
#define G_MENU_LINK_ITER(inst) \
	(G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_MENU_LINK_ITER, GMenuLinkIter))

/**
 * g_menu_model_get_type:
 *
 * Returns the #GType of #GMenuModel.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_menu_model_get_type(void);
/**
 * g_menu_model_is_mutable:
 * @model: a #GMenuModel.
 *
 * Checks whether @model is mutable.
 *
 * Returns: `TRUE` if @model is mutable.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_menu_model_is_mutable(GMenuModel *model);
/**
 * g_menu_model_get_n_items:
 * @model: a #GMenuModel.
 *
 * Returns the number of items in @model.
 *
 * Returns: the number of items in @model.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gint g_menu_model_get_n_items(GMenuModel *model);
/**
 * g_menu_model_iterate_item_attributes:
 * @model: a #GMenuModel.
 * @item_index: the index of the item.
 *
 * Returns an iterator over attributes of item @item_index.
 *
 * Returns: (transfer full): a newly allocated #GMenuAttributeIter.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GMenuAttributeIter *g_menu_model_iterate_item_attributes(GMenuModel *model,
								     gint item_index);
/**
 * g_menu_model_get_item_attribute_value:
 * @model: a #GMenuModel.
 * @item_index: the index of the item.
 * @attribute: an attribute name.
 * @expected_type: (nullable): a #GVariantType.
 *
 * Returns an attribute value of item @item_index.
 *
 * Returns: (transfer full nullable): a newly allocated #GVariant, or %NULL.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GVariant *g_menu_model_get_item_attribute_value(GMenuModel *model, gint item_index,
							    const gchar *attribute,
							    const GVariantType *expected_type);
/**
 * g_menu_model_get_item_attribute:
 * @model: a #GMenuModel.
 * @item_index: the index of the item.
 * @attribute: an attribute name.
 * @format_string: a #GVariant format string.
 * @...: additional arguments according to @format_string.
 *
 * Gets an attribute of item @item_index using a format string.
 *
 * Returns: `TRUE` if @attribute was found and unpacked.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_menu_model_get_item_attribute(GMenuModel *model, gint item_index,
						     const gchar *attribute,
						     const gchar *format_string, ...);
/**
 * g_menu_model_iterate_item_links:
 * @model: a #GMenuModel.
 * @item_index: the index of the item.
 *
 * Returns an iterator over links of item @item_index.
 *
 * Returns: (transfer full): a newly allocated #GMenuLinkIter.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GMenuLinkIter *g_menu_model_iterate_item_links(GMenuModel *model, gint item_index);
/**
 * g_menu_model_get_item_link:
 * @model: a #GMenuModel.
 * @item_index: the index of the item.
 * @link: a link name.
 *
 * Returns a link of item @item_index.
 *
 * Returns: (transfer full nullable): a #GMenuModel, or %NULL.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GMenuModel *g_menu_model_get_item_link(GMenuModel *model, gint item_index,
						    const gchar *link);
/**
 * g_menu_model_items_changed:
 * @model: a #GMenuModel.
 * @position: the position.
 * @removed: the removed.
 * @added: the added.
 *
 * Emits ::items-changed on @model.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_model_items_changed(GMenuModel *model, gint position, gint removed,
					     gint added);
/**
 * g_menu_attribute_iter_get_type:
 *
 * Returns the #GType of #GMenuAttributeIter.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_menu_attribute_iter_get_type(void);
/**
 * g_menu_attribute_iter_get_next:
 * @iter: a #GMenuAttributeIter.
 * @out_name: (out) (optional) (nullable) (transfer none): a %NULL-terminated string array.
 * @value: (out) (optional) (nullable) (transfer full): a value.
 *
 * Gets the next attribute name and value from @iter.
 *
 * Returns: `TRUE` if another attribute was returned.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_menu_attribute_iter_get_next(GMenuAttributeIter *iter,
						    const gchar **out_name, GVariant **value);
/**
 * g_menu_attribute_iter_next:
 * @iter: a #GMenuAttributeIter.
 *
 * Advances @iter to the next attribute.
 *
 * Returns: `TRUE` if another attribute was returned.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_menu_attribute_iter_next(GMenuAttributeIter *iter);
/**
 * g_menu_attribute_iter_get_name:
 * @iter: a #GMenuAttributeIter.
 *
 * Returns the current attribute name of @iter.
 *
 * Returns: (transfer none): a string.
 *
 * Since: 2.32
 */
_GLIB_EXTERN const gchar *g_menu_attribute_iter_get_name(GMenuAttributeIter *iter);
/**
 * g_menu_attribute_iter_get_value:
 * @iter: a #GMenuAttributeIter.
 *
 * Returns the current attribute value of @iter.
 *
 * Returns: (transfer full): a newly allocated #GVariant.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GVariant *g_menu_attribute_iter_get_value(GMenuAttributeIter *iter);
/**
 * g_menu_link_iter_get_type:
 *
 * Returns the #GType of #GMenuLinkIter.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_menu_link_iter_get_type(void);
/**
 * g_menu_link_iter_get_next:
 * @iter: a #GMenuLinkIter.
 * @out_link: (out) (optional) (nullable) (transfer none): a %NULL-terminated string array.
 * @value: (out) (optional) (nullable) (transfer full): a value.
 *
 * Gets the next link name and model from @iter.
 *
 * Returns: `TRUE` if another link was returned.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_menu_link_iter_get_next(GMenuLinkIter *iter, const gchar **out_link,
						GMenuModel **value);
/**
 * g_menu_link_iter_next:
 * @iter: a #GMenuLinkIter.
 *
 * Advances @iter to the next link.
 *
 * Returns: `TRUE` if another link was returned.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_menu_link_iter_next(GMenuLinkIter *iter);
/**
 * g_menu_link_iter_get_name:
 * @iter: a #GMenuLinkIter.
 *
 * Returns the current link name of @iter.
 *
 * Returns: (transfer none): a string.
 *
 * Since: 2.32
 */
_GLIB_EXTERN const gchar *g_menu_link_iter_get_name(GMenuLinkIter *iter);
/**
 * g_menu_link_iter_get_value:
 * @iter: a #GMenuLinkIter.
 *
 * Returns the current link model of @iter.
 *
 * Returns: (transfer full): a #GMenuModel, or %NULL.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GMenuModel *g_menu_link_iter_get_value(GMenuLinkIter *iter);

/**
 * G_TYPE_MENU:
 *
 * The #GType identifier for #GMenu.
 */
#define G_TYPE_MENU (g_menu_get_type())
/**
 * G_MENU:
 * @inst: the instance pointer.
 *
 * Macro or constant for MENU.
 */
#define G_MENU(inst) (G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_MENU, GMenu))
/**
 * G_IS_MENU:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GMenu instance.
 */
#define G_IS_MENU(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_MENU)
/**
 * G_TYPE_MENU_ITEM:
 *
 * The #GType identifier for #GMenuItem.
 */
#define G_TYPE_MENU_ITEM (g_menu_item_get_type())
/**
 * G_MENU_ITEM:
 * @inst: the instance pointer.
 *
 * Macro or constant for MENU ITEM.
 */
#define G_MENU_ITEM(inst) (G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_MENU_ITEM, GMenuItem))
/**
 * G_IS_MENU_ITEM:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GMenuItem instance.
 */
#define G_IS_MENU_ITEM(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_MENU_ITEM)
/**
 * g_menu_get_type:
 *
 * Returns the #GType of #GMenu.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_menu_get_type(void);
/**
 * g_menu_new:
 *
 * Creates a new empty #GMenu.
 *
 * Returns: (transfer full): a newly allocated #GMenu.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GMenu *g_menu_new(void);
/**
 * g_menu_freeze:
 * @menu: a #GMenu.
 *
 * Freezes @menu so it can no longer be modified.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_freeze(GMenu *menu);
/**
 * g_menu_insert_item:
 * @menu: a #GMenu.
 * @position: the position.
 * @item: an item.
 *
 * Inserts @item at @position in @menu.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_insert_item(GMenu *menu, gint position, GMenuItem *item);
/**
 * g_menu_prepend_item:
 * @menu: a #GMenu.
 * @item: an item.
 *
 * Prepends @item to @menu.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_prepend_item(GMenu *menu, GMenuItem *item);
/**
 * g_menu_append_item:
 * @menu: a #GMenu.
 * @item: an item.
 *
 * Appends @item to @menu.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_append_item(GMenu *menu, GMenuItem *item);
/**
 * g_menu_remove:
 * @menu: a #GMenu.
 * @position: the position.
 *
 * Removes the item at @position from @menu.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_remove(GMenu *menu, gint position);
/**
 * g_menu_remove_all:
 * @menu: a #GMenu.
 *
 * Removes all items from @menu.
 *
 * Since: 2.38
 */
_GLIB_EXTERN void g_menu_remove_all(GMenu *menu);
/**
 * g_menu_insert:
 * @menu: a #GMenu.
 * @position: the position.
 * @label: (nullable): a label string, or %NULL.
 * @detailed_action: (nullable): a detailed action name, or %NULL.
 *
 * Inserts a menu item at @position.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_insert(GMenu *menu, gint position, const gchar *label,
				const gchar *detailed_action);
/**
 * g_menu_prepend:
 * @menu: a #GMenu.
 * @label: (nullable): a label string, or %NULL.
 * @detailed_action: (nullable): a detailed action name, or %NULL.
 *
 * Prepends a menu item to @menu.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_prepend(GMenu *menu, const gchar *label,
				 const gchar *detailed_action);
/**
 * g_menu_append:
 * @menu: a #GMenu.
 * @label: (nullable): a label string, or %NULL.
 * @detailed_action: (nullable): a detailed action name, or %NULL.
 *
 * Appends a menu item to @menu.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_append(GMenu *menu, const gchar *label, const gchar *detailed_action);
/**
 * g_menu_insert_section:
 * @menu: a #GMenu.
 * @position: the position.
 * @label: (nullable): a label string, or %NULL.
 * @section: a #GMenuModel section, or %NULL.
 *
 * Inserts a section at @position in @menu.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_insert_section(GMenu *menu, gint position, const gchar *label,
					GMenuModel *section);
/**
 * g_menu_prepend_section:
 * @menu: a #GMenu.
 * @label: (nullable): a label string, or %NULL.
 * @section: a #GMenuModel section, or %NULL.
 *
 * Prepends a section to @menu.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_prepend_section(GMenu *menu, const gchar *label,
					 GMenuModel *section);
/**
 * g_menu_append_section:
 * @menu: a #GMenu.
 * @label: (nullable): a label string, or %NULL.
 * @section: a #GMenuModel section, or %NULL.
 *
 * Appends a section to @menu.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_append_section(GMenu *menu, const gchar *label, GMenuModel *section);
/**
 * g_menu_insert_submenu:
 * @menu: a #GMenu.
 * @position: the position.
 * @label: (nullable): a label string, or %NULL.
 * @submenu: a #GMenuModel submenu, or %NULL.
 *
 * Inserts a submenu at @position in @menu.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_insert_submenu(GMenu *menu, gint position, const gchar *label,
					GMenuModel *submenu);
/**
 * g_menu_prepend_submenu:
 * @menu: a #GMenu.
 * @label: (nullable): a label string, or %NULL.
 * @submenu: a #GMenuModel submenu, or %NULL.
 *
 * Prepends a submenu to @menu.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_prepend_submenu(GMenu *menu, const gchar *label,
					 GMenuModel *submenu);
/**
 * g_menu_append_submenu:
 * @menu: a #GMenu.
 * @label: (nullable): a label string, or %NULL.
 * @submenu: a #GMenuModel submenu, or %NULL.
 *
 * Appends a submenu to @menu.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_append_submenu(GMenu *menu, const gchar *label,
					GMenuModel *submenu);
/**
 * g_menu_item_get_type:
 *
 * Returns the #GType of #GMenuItem.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_menu_item_get_type(void);
/**
 * g_menu_item_new:
 * @label: (nullable): a label string, or %NULL.
 * @detailed_action: (nullable): a detailed action name, or %NULL.
 *
 * Creates a new #GMenuItem.
 *
 * Returns: (transfer full): a newly allocated #GMenuItem.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GMenuItem *g_menu_item_new(const gchar *label, const gchar *detailed_action);
/**
 * g_menu_item_new_from_model:
 * @model: a #GMenuModel.
 * @item_index: the index of the item.
 *
 * Creates a #GMenuItem from an item in @model.
 *
 * Returns: (transfer full): a newly allocated #GMenuItem.
 *
 * Since: 2.34
 */
_GLIB_EXTERN GMenuItem *g_menu_item_new_from_model(GMenuModel *model, gint item_index);
/**
 * g_menu_item_new_submenu:
 * @label: (nullable): a label string, or %NULL.
 * @submenu: a #GMenuModel submenu, or %NULL.
 *
 * Creates a #GMenuItem containing @submenu.
 *
 * Returns: (transfer full): a newly allocated #GMenuItem.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GMenuItem *g_menu_item_new_submenu(const gchar *label, GMenuModel *submenu);
/**
 * g_menu_item_new_section:
 * @label: (nullable): a label string, or %NULL.
 * @section: a #GMenuModel section, or %NULL.
 *
 * Creates a #GMenuItem containing @section.
 *
 * Returns: (transfer full): a newly allocated #GMenuItem.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GMenuItem *g_menu_item_new_section(const gchar *label, GMenuModel *section);
/**
 * g_menu_item_get_attribute_value:
 * @menu_item: a #GMenuItem.
 * @attribute: an attribute name.
 * @expected_type: (nullable): a #GVariantType.
 *
 * Returns an attribute value of @menu_item.
 *
 * Returns: (transfer full nullable): a newly allocated #GVariant, or %NULL.
 *
 * Since: 2.34
 */
_GLIB_EXTERN GVariant *g_menu_item_get_attribute_value(GMenuItem *menu_item,
						       const gchar *attribute,
						       const GVariantType *expected_type);
/**
 * g_menu_item_get_attribute:
 * @menu_item: a #GMenuItem.
 * @attribute: an attribute name.
 * @format_string: a #GVariant format string.
 * @...: additional arguments according to @format_string.
 *
 * Gets an attribute of @menu_item using a format string.
 *
 * Returns: `TRUE` if @attribute was found and unpacked.
 *
 * Since: 2.34
 */
_GLIB_EXTERN gboolean g_menu_item_get_attribute(GMenuItem *menu_item, const gchar *attribute,
						const gchar *format_string, ...);
/**
 * g_menu_item_get_link:
 * @menu_item: a #GMenuItem.
 * @link: a link name.
 *
 * Returns a link of @menu_item.
 *
 * Returns: (transfer full nullable): a #GMenuModel, or %NULL.
 *
 * Since: 2.34
 */
_GLIB_EXTERN GMenuModel *g_menu_item_get_link(GMenuItem *menu_item, const gchar *link);
/**
 * g_menu_item_set_attribute_value:
 * @menu_item: a #GMenuItem.
 * @attribute: an attribute name.
 * @value: (nullable): a value.
 *
 * Sets an attribute value on @menu_item.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_item_set_attribute_value(GMenuItem *menu_item, const gchar *attribute,
						  GVariant *value);
/**
 * g_menu_item_set_attribute:
 * @menu_item: a #GMenuItem.
 * @attribute: an attribute name.
 * @format_string: (nullable): a #GVariant format string.
 * @...: additional arguments according to @format_string.
 *
 * Sets an attribute on @menu_item using a format string.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_item_set_attribute(GMenuItem *menu_item, const gchar *attribute,
					    const gchar *format_string, ...);
/**
 * g_menu_item_set_link:
 * @menu_item: a #GMenuItem.
 * @link: a link name.
 * @model: (nullable): a #GMenuModel.
 *
 * Sets a link on @menu_item.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_item_set_link(GMenuItem *menu_item, const gchar *link,
				       GMenuModel *model);
/**
 * g_menu_item_set_label:
 * @menu_item: a #GMenuItem.
 * @label: (nullable): a label string, or %NULL.
 *
 * Sets the label of @menu_item.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_item_set_label(GMenuItem *menu_item, const gchar *label);
/**
 * g_menu_item_set_submenu:
 * @menu_item: a #GMenuItem.
 * @submenu: (nullable): a #GMenuModel submenu, or %NULL.
 *
 * Sets the submenu of @menu_item.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_item_set_submenu(GMenuItem *menu_item, GMenuModel *submenu);
/**
 * g_menu_item_set_section:
 * @menu_item: a #GMenuItem.
 * @section: (nullable): a #GMenuModel section, or %NULL.
 *
 * Sets the section of @menu_item.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_item_set_section(GMenuItem *menu_item, GMenuModel *section);
/**
 * g_menu_item_set_action_and_target_value:
 * @menu_item: a #GMenuItem.
 * @action: (nullable): an action name or description.
 * @target_value: (nullable): a #GVariant.
 *
 * Sets the action and target of @menu_item.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_item_set_action_and_target_value(GMenuItem *menu_item,
							  const gchar *action,
							  GVariant *target_value);
/**
 * g_menu_item_set_action_and_target:
 * @menu_item: a #GMenuItem.
 * @action: (nullable): an action name or description.
 * @format_string: (nullable): a #GVariant format string.
 * @...: additional arguments according to @format_string.
 *
 * Sets the action and target of @menu_item from a format string.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_item_set_action_and_target(GMenuItem *menu_item, const gchar *action,
						    const gchar *format_string, ...);
/**
 * g_menu_item_set_detailed_action:
 * @menu_item: a #GMenuItem.
 * @detailed_action: a detailed action name, or %NULL.
 *
 * Sets a detailed action name on @menu_item.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_menu_item_set_detailed_action(GMenuItem *menu_item,
						  const gchar *detailed_action);

/* ================================================================== */
/**
 * SECTION:gio-list-model
 * @title: List Models
 * @short_description: Mutable object lists and change notification
 *
 * #GListModel is an interface representing a mutable list of #GObject items
 * with change notification through the ::items-changed signal.
 * #GListStore is a simple in-memory implementation supporting insertion,
 * removal, splicing, sorting and lookup.
 */
/* GListModel / GListStore                                           */
/* ================================================================== */
/**
 * GEqualFuncFull:
 * @a: the first value.
 * @b: the second value.
 * @user_data: user data passed to the function.
 *
 * Specifies the type of a three-argument equality predicate.
 *
 * Returns: the result of the callback.
 *
 * Since: 2.74
 */
typedef gboolean (*GEqualFuncFull)(gconstpointer a, gconstpointer b, gpointer user_data);
/**
 * G_TYPE_LIST_MODEL:
 *
 * The #GType identifier for the #GListModel interface.
 *
 * Since: 2.44
 */
#define G_TYPE_LIST_MODEL (g_list_model_get_type())
/**
 * G_LIST_MODEL:
 * @inst: the instance pointer.
 *
 * Casts @inst to #GListModel with runtime type checking.
 *
 * Since: 2.44
 */
#define G_LIST_MODEL(inst) \
	(G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_LIST_MODEL, GListModel))
/**
 * G_IS_LIST_MODEL:
 * @inst: the instance pointer.
 *
 * Checks whether @inst is a #GListModel instance.
 *
 * Since: 2.44
 */
#define G_IS_LIST_MODEL(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_LIST_MODEL)
/**
 * G_LIST_MODEL_GET_IFACE:
 * @inst: the instance pointer.
 *
 * Returns the #GListModelInterface structure of @inst.
 *
 * Since: 2.44
 */
#define G_LIST_MODEL_GET_IFACE(inst) \
	(G_TYPE_INSTANCE_GET_INTERFACE((inst), G_TYPE_LIST_MODEL, GListModelInterface))

/**
 * GListModelInterface:
 * @g_iface: the parent interface structure
 * @get_item_type: virtual method returning the item type
 * @get_n_items: virtual method returning the number of items
 * @get_item: virtual method returning the item at a position
 *
 * The virtual function table for #GListModel.
 *
 * Since: 2.44
 */
struct _GListModelInterface {
	GTypeInterface g_iface;
	GType (*get_item_type)(GListModel *list);
	guint (*get_n_items)(GListModel *list);
	gpointer (*get_item)(GListModel *list, guint position);
};

/**
 * GListModel::items-changed:
 * @list: the #GListModel that changed
 * @position: the position at which @list changed
 * @removed: the number of items removed
 * @added: the number of items added
 *
 * Emitted whenever items were added to or removed from @list. At @position,
 * @removed items were removed and @added items were added in their place.
 * If @removed differs from @added, the positions of all later items in the
 * model change.
 *
 * Since: 2.44
 */

/**
 * g_list_model_get_type:
 *
 * Returns the #GType of the #GListModel interface.
 *
 * Returns: the #GType.
 *
 * Since: 2.44
 */
_GLIB_EXTERN GType g_list_model_get_type(void);
/**
 * g_list_model_get_item_type:
 * @list: a #GListModel.
 *
 * Gets the type of the items in @list. All items returned from
 * g_list_model_get_item() are of this type or a subtype, or implement this
 * type if it is an interface. The item type cannot change during the life
 * of the model.
 *
 * Returns: the #GType of the items contained in @list.
 *
 * Since: 2.44
 */
_GLIB_EXTERN GType g_list_model_get_item_type(GListModel *list);
/**
 * g_list_model_get_n_items:
 * @list: a #GListModel.
 *
 * Gets the number of items in @list.
 *
 * Returns: the number of items in @list.
 *
 * Since: 2.44
 */
_GLIB_EXTERN guint g_list_model_get_n_items(GListModel *list);
/**
 * g_list_model_get_item:
 * @list: a #GListModel.
 * @position: the position of the item to fetch.
 *
 * Gets the item at @position. If @position is greater than or equal to the
 * number of items in @list, %NULL is returned. %NULL is not returned for a
 * position smaller than the length of the list.
 *
 * Returns: (transfer full) (nullable): the item at @position, or %NULL.
 *
 * Since: 2.44
 */
_GLIB_EXTERN gpointer g_list_model_get_item(GListModel *list, guint position);
/**
 * g_list_model_get_object:
 * @list: a #GListModel.
 * @position: the position of the item to fetch.
 *
 * Gets the item at @position as a #GObject. Equivalent to
 * g_list_model_get_item() but typed as an object for language bindings.
 *
 * Returns: (transfer full) (nullable): the object at @position, or %NULL.
 *
 * Since: 2.44
 */
_GLIB_EXTERN GObject *g_list_model_get_object(GListModel *list, guint position);
/**
 * g_list_model_items_changed:
 * @list: a #GListModel.
 * @position: the position at which @list changed.
 * @removed: the number of items removed.
 * @added: the number of items added.
 *
 * Emits the ::items-changed signal on @list. This must only be
 * called by implementations of #GListModel, after the internal
 * representation of @list has been updated.
 *
 * Since: 2.44
 */
_GLIB_EXTERN void g_list_model_items_changed(GListModel *list, guint position,
					     guint removed, guint added);

/**
 * G_TYPE_LIST_STORE:
 *
 * The #GType identifier for #GListStore.
 *
 * Since: 2.44
 */
#define G_TYPE_LIST_STORE (g_list_store_get_type())
/**
 * G_LIST_STORE:
 * @inst: the instance pointer.
 *
 * Casts @inst to #GListStore with runtime type checking.
 *
 * Since: 2.44
 */
#define G_LIST_STORE(inst) \
	(G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_LIST_STORE, GListStore))
/**
 * G_IS_LIST_STORE:
 * @inst: the instance pointer.
 *
 * Checks whether @inst is a #GListStore instance.
 *
 * Since: 2.44
 */
#define G_IS_LIST_STORE(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_LIST_STORE)

/**
 * GListStoreClass:
 * @parent_class: the parent class structure
 *
 * The class structure for #GListStore. #GListStore is a final type and
 * cannot be subclassed.
 *
 * Since: 2.44
 */
struct _GListStoreClass {
	GObjectClass parent_class;
};

/**
 * g_list_store_get_type:
 *
 * Returns the #GType of #GListStore.
 *
 * Returns: the #GType.
 *
 * Since: 2.44
 */
_GLIB_EXTERN GType g_list_store_get_type(void);
/**
 * g_list_store_new:
 * @item_type: the #GType of items in the list.
 *
 * Creates a new #GListStore with items of type @item_type. @item_type must
 * be a subtype of #GObject (or an interface with #GObject as prerequisite).
 *
 * Returns: (transfer full): a new #GListStore.
 *
 * Since: 2.44
 */
_GLIB_EXTERN GListStore *g_list_store_new(GType item_type);
/**
 * g_list_store_append:
 * @store: a #GListStore.
 * @item: (type GObject): the new item.
 *
 * Appends @item to @store. @item must be of type
 * the store item type or derived from it. This function takes a reference
 * on @item.
 *
 * Since: 2.44
 */
_GLIB_EXTERN void g_list_store_append(GListStore *store, gpointer item);
/**
 * g_list_store_insert:
 * @store: a #GListStore.
 * @position: the position at which to insert the new item.
 * @item: (type GObject): the new item.
 *
 * Inserts @item into @store at @position. @item must be of type
 * the store item type or derived from it. @position must be smaller than
 * or equal to the current length of the list. This function takes a
 * reference on @item.
 *
 * Since: 2.44
 */
_GLIB_EXTERN void g_list_store_insert(GListStore *store, guint position, gpointer item);
/**
 * g_list_store_insert_sorted:
 * @store: a #GListStore.
 * @item: (type GObject): the new item.
 * @compare_func: (scope call) (closure user_data): pairwise comparison function for sorting.
 * @user_data: user data for @compare_func.
 *
 * Inserts @item into @store at a position determined by @compare_func. The
 * list must already be sorted according to @compare_func. This function
 * takes a reference on @item.
 *
 * Returns: the position at which @item was inserted.
 *
 * Since: 2.44
 */
_GLIB_EXTERN guint g_list_store_insert_sorted(GListStore *store, gpointer item,
					      GCompareDataFunc compare_func,
					      gpointer user_data);
/**
 * g_list_store_sort:
 * @store: a #GListStore.
 * @compare_func: (scope call) (closure user_data): pairwise comparison function for sorting.
 * @user_data: user data for @compare_func.
 *
 * Sorts the items in @store according to @compare_func. The sort is stable,
 * so items that compare equal keep their relative order.
 *
 * Since: 2.46
 */
_GLIB_EXTERN void g_list_store_sort(GListStore *store, GCompareDataFunc compare_func,
				    gpointer user_data);
/**
 * g_list_store_remove:
 * @store: a #GListStore.
 * @position: the position of the item to remove.
 *
 * Removes the item at @position from @store. @position must be smaller than
 * the current length of the list.
 *
 * Since: 2.44
 */
_GLIB_EXTERN void g_list_store_remove(GListStore *store, guint position);
/**
 * g_list_store_remove_all:
 * @store: a #GListStore.
 *
 * Removes all items from @store.
 *
 * Since: 2.44
 */
_GLIB_EXTERN void g_list_store_remove_all(GListStore *store);
/**
 * g_list_store_splice:
 * @store: a #GListStore.
 * @position: the position at which to make the change.
 * @n_removals: the number of items to remove.
 * @additions: (array length=n_additions) (element-type GObject) (nullable): the items to add, or %NULL when @n_additions is 0.
 * @n_additions: the number of items to add.
 *
 * Removes @n_removals items at @position and inserts @n_additions items in
 * their place, emitting ::items-changed once. This function takes
 * a reference on each item in @additions.
 *
 * The parameters must satisfy
 * @position + @n_removals <= g_list_model_get_n_items().
 *
 * Since: 2.44
 */
_GLIB_EXTERN void g_list_store_splice(GListStore *store, guint position, guint n_removals,
				      gpointer *additions, guint n_additions);
/**
 * g_list_store_find:
 * @store: a #GListStore.
 * @item: (type GObject) (nullable): an item.
 * @position: (out) (optional): the position of the first matching item.
 *
 * Looks up @item in @store by pointer identity, returning the position of
 * the first occurrence. @position is only written when @item is found.
 *
 * Returns: %TRUE if @store contains @item.
 *
 * Since: 2.64
 */
_GLIB_EXTERN gboolean g_list_store_find(GListStore *store, gpointer item, guint *position);
/**
 * g_list_store_find_with_equal_func:
 * @store: a #GListStore.
 * @item: (type GObject) (nullable): an item.
 * @equal_func: (scope call): a custom equality check function.
 * @position: (out) (optional): the position of the first matching item.
 *
 * Looks up @item in @store using @equal_func. The stored item is passed as
 * the first argument to @equal_func and @item as the second. @position is
 * only written when an item matches.
 *
 * Returns: %TRUE if @store contains a matching item.
 *
 * Since: 2.64
 */
_GLIB_EXTERN gboolean g_list_store_find_with_equal_func(GListStore *store, gpointer item,
							GEqualFunc equal_func,
							guint *position);
/**
 * g_list_store_find_with_equal_func_full:
 * @store: a #GListStore.
 * @item: (type GObject) (nullable): an item.
 * @equal_func: (scope call) (closure user_data): a custom equality check function.
 * @user_data: user data for @equal_func.
 * @position: (out) (optional): the position of the first matching item.
 *
 * Like g_list_store_find_with_equal_func() but passes @user_data to
 * @equal_func. The stored item is passed as the first argument and @item as
 * the second. @position is only written when an item matches.
 *
 * Returns: %TRUE if @store contains a matching item.
 *
 * Since: 2.74
 */
_GLIB_EXTERN gboolean g_list_store_find_with_equal_func_full(GListStore *store, gpointer item,
							     GEqualFuncFull equal_func,
							     gpointer user_data,
							     guint *position);

/* ================================================================== */
/**
 * SECTION:gio-icons
 * @title: Icons
 * @short_description: Icon interfaces and file-backed icons
 *
 * GIcon is the icon interface, with serialization to tokens or GVariant. GFileIcon represents an icon backed by a local GFile.
 */
/* GIcon / GFileIcon                                                   */
/* ================================================================== */
/**
 * G_TYPE_ICON:
 *
 * The #GType identifier for #GIcon.
 */
#define G_TYPE_ICON (g_icon_get_type())
/**
 * G_ICON:
 * @obj: the object pointer.
 *
 * Macro or constant for ICON.
 */
#define G_ICON(obj) (G_TYPE_CHECK_INSTANCE_CAST((obj), G_TYPE_ICON, GIcon))
/**
 * G_IS_ICON:
 * @obj: the object pointer.
 *
 * Checks whether the given pointer is a #GIcon instance.
 */
#define G_IS_ICON(obj) G_TYPE_CHECK_INSTANCE_TYPE((obj), G_TYPE_ICON)
/**
 * G_ICON_GET_IFACE:
 * @obj: the object pointer.
 *
 * Returns the interface structure of the given #GIcon instance.
 */
#define G_ICON_GET_IFACE(obj) (G_TYPE_INSTANCE_GET_INTERFACE((obj), G_TYPE_ICON, GIconIface))
/**
 * GIconIface:
 * @g_iface: the parent interface structure
 * @hash: virtual method computing an icon hash
 * @equal: virtual method comparing two icons
 * @to_tokens: virtual method serializing an icon to tokens
 * @from_tokens: virtual method creating an icon from tokens
 * @serialize: virtual method serializing an icon to a #GVariant
 *
 * The #GIconIface virtual table implemented by icon types.
 */
struct _GIconIface {
	GTypeInterface g_iface;
	guint (*hash)(GIcon *icon);
	gboolean (*equal)(GIcon *icon1, GIcon *icon2);
	gboolean (*to_tokens)(GIcon *icon, GPtrArray *tokens, gint *out_version);
	GIcon *(*from_tokens)(gchar **tokens, gint num_tokens, gint version, GError **error);
	GVariant *(*serialize)(GIcon *icon);
};
/**
 * g_icon_get_type:
 *
 * Returns the #GType of the #GIcon interface.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_icon_get_type(void);
/**
 * g_icon_hash:
 * @icon: a #GIcon.
 *
 * Computes a hash value for @icon.
 *
 * Returns: the hash value.
 */
_GLIB_EXTERN guint g_icon_hash(gconstpointer icon);
/**
 * g_icon_equal:
 * @icon1: (nullable): a #GIcon.
 * @icon2: (nullable): a #GIcon.
 *
 * Checks whether two icons are equal.
 *
 * Returns: `TRUE` if the icons are equal.
 */
_GLIB_EXTERN gboolean g_icon_equal(GIcon *icon1, GIcon *icon2);
/**
 * g_icon_to_string:
 * @icon: a #GIcon.
 *
 * Serializes @icon to a string.
 *
 * Returns: (transfer full nullable): a newly allocated string, or %NULL.
 *
 * Since: 2.20
 */
_GLIB_EXTERN gchar *g_icon_to_string(GIcon *icon);
/**
 * g_icon_new_for_string:
 * @str: a string, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates an icon from a serialized string.
 *
 * Returns: (transfer full): a newly allocated #GIcon.
 *
 * Since: 2.20
 */
_GLIB_EXTERN GIcon *g_icon_new_for_string(const gchar *str, GError **error);
/**
 * g_icon_serialize:
 * @icon: a #GIcon.
 *
 * Serializes @icon to a #GVariant.
 *
 * Returns: (transfer full nullable): a newly allocated #GVariant, or %NULL.
 *
 * Since: 2.38
 */
_GLIB_EXTERN GVariant *g_icon_serialize(GIcon *icon);
/**
 * g_icon_deserialize:
 * @value: a value.
 *
 * Creates an icon from serialized @value.
 *
 * Returns: (transfer full nullable): a newly allocated #GIcon, or %NULL.
 *
 * Since: 2.38
 */
_GLIB_EXTERN GIcon *g_icon_deserialize(GVariant *value);

/**
 * G_TYPE_FILE_ICON:
 *
 * The #GType identifier for #GFileIcon.
 */
#define G_TYPE_FILE_ICON (g_file_icon_get_type())
/**
 * G_FILE_ICON:
 * @o: the object pointer.
 *
 * Macro or constant for FILE ICON.
 */
#define G_FILE_ICON(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_FILE_ICON, GFileIcon))
/**
 * G_IS_FILE_ICON:
 * @o: the object pointer.
 *
 * Checks whether the given pointer is a #GFileIcon instance.
 */
#define G_IS_FILE_ICON(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_FILE_ICON)
/**
 * GFileIcon:
 * @parent_instance: the parent instance structure
 * @file: the #GFile associated with the icon
 *
 * The #GFileIcon instance structure represents an icon backed by a #GFile.
 */
struct _GFileIcon {
	GObject parent_instance;
	GFile *file;
};
/**
 * GFileIconClass:
 * @parent_class: the parent class structure
 *
 * The #GFileIconClass class structure.
 */
struct _GFileIconClass {
	GObjectClass parent_class;
};
/**
 * g_file_icon_get_type:
 *
 * Returns the #GType of #GFileIcon.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_file_icon_get_type(void);
/**
 * g_file_icon_new:
 * @file: a filename or #GFile.
 *
 * Creates a new #GFileIcon for @file.
 *
 * Returns: (transfer full): a newly allocated #GIcon.
 */
_GLIB_EXTERN GIcon *g_file_icon_new(GFile *file);
/**
 * g_file_icon_get_file:
 * @icon: a #GIcon.
 *
 * Returns the #GFile of @icon.
 *
 * Returns: (transfer none): a #GFile.
 */
_GLIB_EXTERN GFile *g_file_icon_get_file(GFileIcon *icon);

/* ================================================================== */
/**
 * SECTION:gio-sockets
 * @title: Sockets
 * @short_description: Socket addresses, sockets and connections
 *
 * DTK sockets support local Unix domain sockets and IPv4/IPv6 TCP/UDP. TLS is disabled unless built with -Dtls=gnutls|auto; there is no proxy or full GSocketConnectable interface implementation; async listener APIs are not provided.
 */
/* Sockets                                                             */
/* ================================================================== */
/**
 * G_TYPE_SOCKET_ADDRESS:
 *
 * The #GType identifier for #GSocketAddress.
 */
#define G_TYPE_SOCKET_ADDRESS (g_socket_address_get_type())
/**
 * G_SOCKET_ADDRESS:
 * @o: the object pointer.
 *
 * Macro or constant for SOCKET ADDRESS.
 */
#define G_SOCKET_ADDRESS(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_SOCKET_ADDRESS, GSocketAddress))
/**
 * G_SOCKET_ADDRESS_CLASS:
 * @k: the class structure.
 *
 * Casts the given pointer to #GSocketAddressClass.
 */
#define G_SOCKET_ADDRESS_CLASS(k) \
	(G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_SOCKET_ADDRESS, GSocketAddressClass))
/**
 * G_IS_SOCKET_ADDRESS:
 * @o: the object pointer.
 *
 * Checks whether the given pointer is a #GSocketAddress instance.
 */
#define G_IS_SOCKET_ADDRESS(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_SOCKET_ADDRESS)
/**
 * G_IS_SOCKET_ADDRESS_CLASS:
 * @k: the class structure.
 *
 * Checks whether the given pointer is a #GSocketAddressClass. class.
 */
#define G_IS_SOCKET_ADDRESS_CLASS(k) G_TYPE_CHECK_CLASS_TYPE((k), G_TYPE_SOCKET_ADDRESS)
/**
 * G_SOCKET_ADDRESS_GET_CLASS:
 * @o: the object pointer.
 *
 * Casts the given pointer to #GSocketAddressGetClass.
 */
#define G_SOCKET_ADDRESS_GET_CLASS(o) \
	(G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_SOCKET_ADDRESS, GSocketAddressClass))
/**
 * GSocketAddress:
 * @parent_instance: the parent instance structure
 *
 * The #GSocketAddress instance structure is the base for socket addresses.
 */
struct _GSocketAddress {
	GObject parent_instance;
};
/**
 * GSocketAddressClass:
 * @parent_class: the parent class structure
 * @get_family: virtual method returning the address family
 * @get_native_size: virtual method returning the native sockaddr size
 * @to_native: virtual method converting the address to native format
 *
 * The #GSocketAddressClass class structure with address virtual methods.
 */
struct _GSocketAddressClass {
	GObjectClass parent_class;
	GSocketFamily (*get_family)(GSocketAddress *address);
	gssize (*get_native_size)(GSocketAddress *address);
	gboolean (*to_native)(GSocketAddress *address, gpointer dest, gsize destlen,
			      GError **error);
};
/**
 * g_socket_address_get_type:
 *
 * Returns the #GType of #GSocketAddress.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_socket_address_get_type(void);
/**
 * g_socket_address_get_family:
 * @address: a #GSocketAddress.
 *
 * Returns the address family of @address.
 *
 * Returns: the #GSocketFamily of @address.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketFamily g_socket_address_get_family(GSocketAddress *address);
/**
 * g_socket_address_new_from_native:
 * @native: the native.
 * @len: the length in bytes or elements.
 *
 * Creates a #GSocketAddress from a native sockaddr.
 *
 * Returns: (transfer full): a newly allocated #GSocketAddress.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketAddress *g_socket_address_new_from_native(gpointer native, gsize len);
/**
 * g_socket_address_to_native:
 * @address: a #GSocketAddress.
 * @dest: (nullable): the dest.
 * @destlen: the destlen.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Converts @address to a native sockaddr.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_address_to_native(GSocketAddress *address, gpointer dest,
						 gsize destlen, GError **error);
/**
 * g_socket_address_get_native_size:
 * @address: a #GSocketAddress.
 *
 * Returns the size of the native sockaddr for @address.
 *
 * Returns: the size of the native address structure in bytes.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gssize g_socket_address_get_native_size(GSocketAddress *address);

/**
 * G_TYPE_INET_ADDRESS:
 *
 * The #GType identifier for #GInetAddress.
 */
#define G_TYPE_INET_ADDRESS (g_inet_address_get_type())
/**
 * G_INET_ADDRESS:
 * @o: the object pointer.
 *
 * Macro or constant for INET ADDRESS.
 */
#define G_INET_ADDRESS(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_INET_ADDRESS, GInetAddress))
/**
 * G_IS_INET_ADDRESS:
 * @o: the object pointer.
 *
 * Checks whether the given pointer is a #GInetAddress instance.
 */
#define G_IS_INET_ADDRESS(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_INET_ADDRESS)
/**
 * GInetAddress:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GInetAddress instance structure represents an IPv4 or IPv6 address.
 */
struct _GInetAddress {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GInetAddressClass:
 * @parent_class: the parent class structure
 * @to_string: virtual method returning a string representation
 * @to_bytes: virtual method returning raw address bytes
 *
 * The #GInetAddressClass class structure.
 */
struct _GInetAddressClass {
	GObjectClass parent_class;
	gchar *(*to_string)(GInetAddress *address);
	const guint8 *(*to_bytes)(GInetAddress *address);
};
/**
 * g_inet_address_get_type:
 *
 * Returns the #GType of #GInetAddress.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_inet_address_get_type(void);
/**
 * g_inet_address_new_from_string:
 * @string: a string.
 *
 * Parses an IPv4 or IPv6 address string.
 *
 * Returns: (transfer full nullable): a newly allocated #GInetAddress, or %NULL.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GInetAddress *g_inet_address_new_from_string(const gchar *string);
/**
 * g_inet_address_new_from_bytes:
 * @bytes: a byte array.
 * @family: a #GSocketFamily.
 *
 * Creates a #GInetAddress from raw address bytes.
 *
 * Returns: (transfer full): a newly allocated #GInetAddress.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GInetAddress *g_inet_address_new_from_bytes(const guint8 *bytes,
							 GSocketFamily family);
/**
 * g_inet_address_new_loopback:
 * @family: a #GSocketFamily.
 *
 * Creates a loopback #GInetAddress for @family.
 *
 * Returns: (transfer full): a newly allocated #GInetAddress.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GInetAddress *g_inet_address_new_loopback(GSocketFamily family);
/**
 * g_inet_address_new_any:
 * @family: a #GSocketFamily.
 *
 * Creates a wildcard #GInetAddress for @family.
 *
 * Returns: (transfer full): a newly allocated #GInetAddress.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GInetAddress *g_inet_address_new_any(GSocketFamily family);
/**
 * g_inet_address_equal:
 * @address: a #GInetAddress.
 * @other_address: a #GInetAddress.
 *
 * Checks whether two #GInetAddress objects are equal.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 *
 * Since: 2.30
 */
_GLIB_EXTERN gboolean g_inet_address_equal(GInetAddress *address,
					   GInetAddress *other_address);
/**
 * g_inet_address_to_string:
 * @address: a #GInetAddress.
 *
 * Returns the string representation of @address.
 *
 * Returns: (transfer full): a newly allocated string.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gchar *g_inet_address_to_string(GInetAddress *address);
/**
 * g_inet_address_to_bytes:
 * @address: a #GInetAddress.
 *
 * Returns the raw bytes of @address.
 *
 * Returns: (transfer none): a byte array.
 *
 * Since: 2.22
 */
_GLIB_EXTERN const guint8 *g_inet_address_to_bytes(GInetAddress *address);
/**
 * g_inet_address_get_native_size:
 * @address: a #GInetAddress.
 *
 * Returns the raw byte size of @address.
 *
 * Returns: the size of the raw address in bytes.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gsize g_inet_address_get_native_size(GInetAddress *address);
/**
 * g_inet_address_get_family:
 * @address: a #GInetAddress.
 *
 * Returns the family of @address.
 *
 * Returns: the #GSocketFamily of @address.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketFamily g_inet_address_get_family(GInetAddress *address);
/**
 * g_inet_address_get_is_any:
 * @address: a #GInetAddress.
 *
 * Checks whether @address is a wildcard address.
 *
 * Returns: `TRUE` if @address is a wildcard address.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_inet_address_get_is_any(GInetAddress *address);
/**
 * g_inet_address_get_is_loopback:
 * @address: a #GInetAddress.
 *
 * Checks whether @address is a loopback address.
 *
 * Returns: `TRUE` if @address is a loopback address.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_inet_address_get_is_loopback(GInetAddress *address);
/**
 * g_inet_address_get_is_multicast:
 * @address: a #GInetAddress.
 *
 * Checks whether @address is a multicast address.
 *
 * Returns: `TRUE` if @address is a multicast address.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_inet_address_get_is_multicast(GInetAddress *address);
/**
 * g_inet_address_get_is_link_local:
 * @address: a #GInetAddress.
 *
 * Checks whether @address is link-local.
 *
 * Returns: `TRUE` if @address is link-local.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_inet_address_get_is_link_local(GInetAddress *address);
/**
 * g_inet_address_get_is_site_local:
 * @address: a #GInetAddress.
 *
 * Checks whether @address is site-local.
 *
 * Returns: `TRUE` if @address is site-local.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_inet_address_get_is_site_local(GInetAddress *address);

/**
 * G_TYPE_INET_SOCKET_ADDRESS:
 *
 * The #GType identifier for #GInetSocketAddress.
 */
#define G_TYPE_INET_SOCKET_ADDRESS (g_inet_socket_address_get_type())
/**
 * G_INET_SOCKET_ADDRESS:
 * @o: the object pointer.
 *
 * Macro or constant for INET SOCKET ADDRESS.
 */
#define G_INET_SOCKET_ADDRESS(o) \
	(G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_INET_SOCKET_ADDRESS, GInetSocketAddress))
/**
 * G_IS_INET_SOCKET_ADDRESS:
 * @o: the object pointer.
 *
 * Checks whether the given pointer is a #GInetSocketAddress instance.
 */
#define G_IS_INET_SOCKET_ADDRESS(o) \
	G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_INET_SOCKET_ADDRESS)
/**
 * GInetSocketAddress:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GInetSocketAddress instance structure represents an IPv4/IPv6 address and port.
 */
struct _GInetSocketAddress {
	GSocketAddress parent_instance;
	gpointer priv;
};
/**
 * GInetSocketAddressClass:
 * @parent_class: the parent class structure
 *
 * The #GInetSocketAddressClass class structure.
 */
struct _GInetSocketAddressClass {
	GSocketAddressClass parent_class;
};
/**
 * g_inet_socket_address_get_type:
 *
 * Returns the #GType of #GInetSocketAddress.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_inet_socket_address_get_type(void);
/**
 * g_inet_socket_address_new:
 * @address: a #GInetSocketAddress.
 * @port: a port number.
 *
 * Creates an IPv4 or IPv6 socket address from @address and @port.
 *
 * Returns: (transfer full): a newly allocated #GSocketAddress.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketAddress *g_inet_socket_address_new(GInetAddress *address, guint16 port);
/**
 * g_inet_socket_address_new_from_string:
 * @address: a #GInetSocketAddress.
 * @port: a port number.
 *
 * Parses an IP address and port string.
 *
 * Returns: (transfer full nullable): a newly allocated #GSocketAddress, or %NULL.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GSocketAddress *g_inet_socket_address_new_from_string(const char *address,
								   guint port);
/**
 * g_inet_socket_address_get_address:
 * @address: a #GInetSocketAddress.
 *
 * Returns the #GInetAddress of @address.
 *
 * Returns: (transfer none): a #GInetAddress.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GInetAddress *g_inet_socket_address_get_address(GInetSocketAddress *address);
/**
 * g_inet_socket_address_get_port:
 * @address: a #GInetSocketAddress.
 *
 * Returns the port of @address.
 *
 * Returns: the port number.
 *
 * Since: 2.22
 */
_GLIB_EXTERN guint16 g_inet_socket_address_get_port(GInetSocketAddress *address);

/**
 * G_TYPE_UNIX_SOCKET_ADDRESS:
 *
 * The #GType identifier for #GUnixSocketAddress.
 */
#define G_TYPE_UNIX_SOCKET_ADDRESS (g_unix_socket_address_get_type())
/**
 * G_UNIX_SOCKET_ADDRESS:
 * @o: the object pointer.
 *
 * Macro or constant for UNIX SOCKET ADDRESS.
 */
#define G_UNIX_SOCKET_ADDRESS(o) \
	(G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_UNIX_SOCKET_ADDRESS, GUnixSocketAddress))
/**
 * G_IS_UNIX_SOCKET_ADDRESS:
 * @o: the object pointer.
 *
 * Checks whether the given pointer is a #GUnixSocketAddress instance.
 */
#define G_IS_UNIX_SOCKET_ADDRESS(o) \
	G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_UNIX_SOCKET_ADDRESS)
/**
 * GUnixSocketAddress:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GUnixSocketAddress instance structure represents a Unix domain socket address.
 */
struct _GUnixSocketAddress {
	GSocketAddress parent_instance;
	gpointer priv;
};
/**
 * GUnixSocketAddressClass:
 * @parent_class: the parent class structure
 *
 * The #GUnixSocketAddressClass class structure.
 */
struct _GUnixSocketAddressClass {
	GSocketAddressClass parent_class;
};
/**
 * g_unix_socket_address_get_type:
 *
 * Returns the #GType of #GUnixSocketAddress.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_unix_socket_address_get_type(void);
/**
 * g_unix_socket_address_new:
 * @path: a filesystem path.
 *
 * Creates a Unix domain socket address from @path.
 *
 * Returns: (transfer full): a newly allocated #GSocketAddress.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketAddress *g_unix_socket_address_new(const gchar *path);
/**
 * g_unix_socket_address_new_with_type:
 * @path: (array length=path_len): a filesystem path.
 * @path_len: the path len.
 * @type: a #GUnixSocketAddressType.
 *
 * Creates a Unix socket address of a given type.
 *
 * Returns: (transfer full): a newly allocated #GSocketAddress.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GSocketAddress *g_unix_socket_address_new_with_type(const gchar *path,
								 gint path_len,
								 GUnixSocketAddressType type);
/**
 * g_unix_socket_address_get_path:
 * @address: a #GUnixSocketAddress.
 *
 * Returns the path of @address.
 *
 * Returns: (transfer none): a string.
 *
 * Since: 2.22
 */
_GLIB_EXTERN const char *g_unix_socket_address_get_path(GUnixSocketAddress *address);
/**
 * g_unix_socket_address_get_path_len:
 * @address: a #GUnixSocketAddress.
 *
 * Returns the path length of @address.
 *
 * Returns: the path length in bytes.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gsize g_unix_socket_address_get_path_len(GUnixSocketAddress *address);
/**
 * g_unix_socket_address_get_address_type:
 * @address: a #GUnixSocketAddress.
 *
 * Returns the #GUnixSocketAddressType of @address.
 *
 * Returns: the #GUnixSocketAddressType of @address.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GUnixSocketAddressType g_unix_socket_address_get_address_type(
	GUnixSocketAddress *address);
/**
 * g_unix_socket_address_abstract_names_supported:
 *
 * Checks whether abstract Unix socket names are supported.
 *
 * Returns: `TRUE` if abstract names are supported.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_unix_socket_address_abstract_names_supported(void);

/**
 * G_TYPE_SOCKET:
 *
 * The #GType identifier for #GSocket.
 */
#define G_TYPE_SOCKET (g_socket_get_type())
/**
 * G_SOCKET:
 * @inst: the instance pointer.
 *
 * Macro or constant for SOCKET.
 */
#define G_SOCKET(inst) (G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_SOCKET, GSocket))
/**
 * G_SOCKET_CLASS:
 * @klass: the class structure.
 *
 * Casts the given pointer to #GSocketClass.
 */
#define G_SOCKET_CLASS(klass) (G_TYPE_CHECK_CLASS_CAST((klass), G_TYPE_SOCKET, GSocketClass))
/**
 * G_IS_SOCKET:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GSocket instance.
 */
#define G_IS_SOCKET(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_SOCKET)
/**
 * G_IS_SOCKET_CLASS:
 * @klass: the class structure.
 *
 * Checks whether the given pointer is a #GSocketClass. class.
 */
#define G_IS_SOCKET_CLASS(klass) G_TYPE_CHECK_CLASS_TYPE((klass), G_TYPE_SOCKET)
/**
 * G_SOCKET_GET_CLASS:
 * @inst: the instance pointer.
 *
 * Casts the given pointer to #GSocketGetClass.
 */
#define G_SOCKET_GET_CLASS(inst) \
	(G_TYPE_INSTANCE_GET_CLASS((inst), G_TYPE_SOCKET, GSocketClass))
/**
 * GSocket:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GSocket instance structure wraps a POSIX socket file descriptor.
 */
struct _GSocket {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GSocketClass:
 * @parent_class: the parent class structure
 * @_reserved: reserved for future expansion
 *
 * The #GSocketClass class structure.
 */
struct _GSocketClass {
	GObjectClass parent_class;
	gpointer _reserved[10];
};
/**
 * g_socket_get_type:
 *
 * Returns the #GType of #GSocket.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_socket_get_type(void);
/**
 * g_socket_new:
 * @family: a #GSocketFamily.
 * @type: the #GSocketType to create.
 * @protocol: the #GSocketProtocol to use.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates a new #GSocket.
 *
 * Returns: (transfer full): a newly allocated #GSocket.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocket *g_socket_new(GSocketFamily family, GSocketType type,
				   GSocketProtocol protocol, GError **error);
/**
 * g_socket_new_from_fd:
 * @fd: a file descriptor.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates a #GSocket wrapping an existing file descriptor.
 *
 * Returns: (transfer full): a newly allocated #GSocket.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocket *g_socket_new_from_fd(gint fd, GError **error);
/**
 * g_socket_get_fd:
 * @socket: a #GSocket.
 *
 * Returns the file descriptor of @socket.
 *
 * Returns: the socket file descriptor.
 *
 * Since: 2.22
 */
_GLIB_EXTERN int g_socket_get_fd(GSocket *socket);
/**
 * g_socket_get_family:
 * @socket: a #GSocket.
 *
 * Returns the family of @socket.
 *
 * Returns: the #GSocketFamily of @socket.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketFamily g_socket_get_family(GSocket *socket);
/**
 * g_socket_get_socket_type:
 * @socket: a #GSocket.
 *
 * Returns the type of @socket.
 *
 * Returns: the #GSocketType of @socket.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketType g_socket_get_socket_type(GSocket *socket);
/**
 * g_socket_get_protocol:
 * @socket: a #GSocket.
 *
 * Returns the protocol of @socket.
 *
 * Returns: the #GSocketProtocol of @socket.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketProtocol g_socket_get_protocol(GSocket *socket);
/**
 * g_socket_get_local_address:
 * @socket: a #GSocket.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the local address of @socket.
 *
 * Returns: (transfer full): a newly allocated #GSocketAddress.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketAddress *g_socket_get_local_address(GSocket *socket, GError **error);
/**
 * g_socket_get_remote_address:
 * @socket: a #GSocket.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the remote address of @socket.
 *
 * Returns: (transfer full): a newly allocated #GSocketAddress.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketAddress *g_socket_get_remote_address(GSocket *socket, GError **error);
/**
 * g_socket_set_blocking:
 * @socket: a #GSocket.
 * @blocking: whether the socket is blocking.
 *
 * Sets whether @socket is blocking.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_socket_set_blocking(GSocket *socket, gboolean blocking);
/**
 * g_socket_get_blocking:
 * @socket: a #GSocket.
 *
 * Checks whether @socket is blocking.
 *
 * Returns: `TRUE` if @socket is blocking.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_get_blocking(GSocket *socket);
/**
 * g_socket_set_keepalive:
 * @socket: a #GSocket.
 * @keepalive: whether TCP keepalive is enabled.
 *
 * Enables or disables TCP keepalive on @socket.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_socket_set_keepalive(GSocket *socket, gboolean keepalive);
/**
 * g_socket_get_keepalive:
 * @socket: a #GSocket.
 *
 * Checks whether TCP keepalive is enabled on @socket.
 *
 * Returns: `TRUE` if TCP keepalive is enabled.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_get_keepalive(GSocket *socket);
/**
 * g_socket_get_listen_backlog:
 * @socket: a #GSocket.
 *
 * Returns the listen backlog of @socket.
 *
 * Returns: the listen backlog size.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gint g_socket_get_listen_backlog(GSocket *socket);
/**
 * g_socket_set_listen_backlog:
 * @socket: a #GSocket.
 * @backlog: the listen backlog size.
 *
 * Sets the listen backlog of @socket.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_socket_set_listen_backlog(GSocket *socket, gint backlog);
/**
 * g_socket_get_timeout:
 * @socket: a #GSocket.
 *
 * Returns the timeout of @socket in seconds.
 *
 * Returns: the timeout in seconds.
 *
 * Since: 2.26
 */
_GLIB_EXTERN guint g_socket_get_timeout(GSocket *socket);
/**
 * g_socket_set_timeout:
 * @socket: a #GSocket.
 * @timeout: the timeout in seconds.
 *
 * Sets the timeout of @socket in seconds.
 *
 * Since: 2.26
 */
_GLIB_EXTERN void g_socket_set_timeout(GSocket *socket, guint timeout);
/**
 * g_socket_is_connected:
 * @socket: a #GSocket.
 *
 * Checks whether @socket is connected.
 *
 * Returns: `TRUE` if @socket is connected.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_is_connected(GSocket *socket);
/**
 * g_socket_bind:
 * @socket: a #GSocket.
 * @address: a #GSocketAddress.
 * @allow_reuse: a boolean flag.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Binds @socket to @address.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_bind(GSocket *socket, GSocketAddress *address,
				    gboolean allow_reuse, GError **error);
/**
 * g_socket_connect:
 * @socket: a #GSocket.
 * @address: a #GSocketAddress.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Connects @socket to @address.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_connect(GSocket *socket, GSocketAddress *address,
				       GCancellable *cancellable, GError **error);
/**
 * g_socket_check_connect_result:
 * @socket: a #GSocket.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Checks the result of a non-blocking connect.
 *
 * Returns: `TRUE` if the condition holds, `FALSE` otherwise.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_check_connect_result(GSocket *socket, GError **error);
/**
 * g_socket_get_available_bytes:
 * @socket: a #GSocket.
 *
 * Returns the number of bytes available to read.
 *
 * Returns: the number of bytes available, or -1 on error.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gssize g_socket_get_available_bytes(GSocket *socket);
/**
 * g_socket_condition_check:
 * @socket: a #GSocket.
 * @condition: a bitmask of #GIOCondition flags.
 *
 * Checks @condition on @socket without blocking.
 *
 * Returns: the subset of @condition that currently holds.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GIOCondition g_socket_condition_check(GSocket *socket, GIOCondition condition);
/**
 * g_socket_condition_wait:
 * @socket: a #GSocket.
 * @condition: a bitmask of #GIOCondition flags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Waits for @condition on @socket.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_condition_wait(GSocket *socket, GIOCondition condition,
					      GCancellable *cancellable, GError **error);
/**
 * g_socket_condition_timed_wait:
 * @socket: a #GSocket.
 * @condition: a bitmask of #GIOCondition flags.
 * @timeout_us: the timeout in microseconds.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Waits up to @timeout_us microseconds for @condition.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_socket_condition_timed_wait(GSocket *socket, GIOCondition condition,
						    gint64 timeout_us, GCancellable *cancellable,
						    GError **error);
/**
 * g_socket_accept:
 * @socket: a #GSocket.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Accepts a connection on @socket.
 *
 * Returns: (transfer full): a newly allocated #GSocket.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocket *g_socket_accept(GSocket *socket, GCancellable *cancellable,
				      GError **error);
/**
 * g_socket_listen:
 * @socket: a #GSocket.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Marks @socket as listening for incoming connections.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_listen(GSocket *socket, GError **error);
/**
 * g_socket_receive:
 * @socket: a #GSocket.
 * @buffer: (out) (array length=size) (transfer none): a buffer to store the data.
 * @size: the size in bytes.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Receives data from @socket.
 *
 * Returns: the number of bytes transferred, or -1 on error.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gssize g_socket_receive(GSocket *socket, gchar *buffer, gsize size,
				     GCancellable *cancellable, GError **error);
/**
 * g_socket_receive_from:
 * @socket: a #GSocket.
 * @address: (out) (optional) (nullable) (transfer full): a #GSocketAddress.
 * @buffer: (out) (array length=size) (transfer none): a buffer to store the data.
 * @size: the size in bytes.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Receives a datagram and its source address from @socket.
 *
 * Returns: the number of bytes transferred, or -1 on error.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gssize g_socket_receive_from(GSocket *socket, GSocketAddress **address,
					  gchar *buffer, gsize size,
					  GCancellable *cancellable, GError **error);
/**
 * g_socket_send:
 * @socket: a #GSocket.
 * @buffer: (array length=size): a buffer to store the data.
 * @size: the size in bytes.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Sends data on @socket.
 *
 * Returns: the number of bytes transferred, or -1 on error.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gssize g_socket_send(GSocket *socket, const gchar *buffer, gsize size,
				  GCancellable *cancellable, GError **error);
/**
 * g_socket_send_to:
 * @socket: a #GSocket.
 * @address: (nullable): a #GSocketAddress.
 * @buffer: (array length=size): a buffer to store the data.
 * @size: the size in bytes.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Sends a datagram to @address.
 *
 * Returns: the number of bytes transferred, or -1 on error.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gssize g_socket_send_to(GSocket *socket, GSocketAddress *address,
				     const gchar *buffer, gsize size,
				     GCancellable *cancellable, GError **error);
/**
 * g_socket_close:
 * @socket: a #GSocket.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Closes @socket.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_close(GSocket *socket, GError **error);
/**
 * g_socket_shutdown:
 * @socket: a #GSocket.
 * @shutdown_read: whether to shut down the read side.
 * @shutdown_write: whether to shut down the write side.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Shuts down part or all of @socket.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_shutdown(GSocket *socket, gboolean shutdown_read,
					gboolean shutdown_write, GError **error);
/**
 * g_socket_set_option:
 * @socket: a #GSocket.
 * @level: the protocol level.
 * @optname: the option name.
 * @value: a value.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Sets a socket option on @socket.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gboolean g_socket_set_option(GSocket *socket, gint level, gint optname,
					  gint value, GError **error);
/**
 * g_socket_get_option:
 * @socket: a #GSocket.
 * @level: the protocol level.
 * @optname: the option name.
 * @value: (out) (transfer full): a value.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Gets a socket option from @socket.
 *
 * Returns: the boolean value.
 *
 * Since: 2.36
 */
_GLIB_EXTERN gboolean g_socket_get_option(GSocket *socket, gint level, gint optname,
					  gint *value, GError **error);

/**
 * G_TYPE_SOCKET_CLIENT:
 *
 * The #GType identifier for #GSocketClient.
 */
#define G_TYPE_SOCKET_CLIENT (g_socket_client_get_type())
/**
 * G_SOCKET_CLIENT:
 * @inst: the instance pointer.
 *
 * Macro or constant for SOCKET CLIENT.
 */
#define G_SOCKET_CLIENT(inst) \
	(G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_SOCKET_CLIENT, GSocketClient))
/**
 * G_IS_SOCKET_CLIENT:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GSocketClient instance.
 */
#define G_IS_SOCKET_CLIENT(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_SOCKET_CLIENT)
/**
 * GSocketClient:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GSocketClient instance structure connects to socket addresses and hosts.
 */
struct _GSocketClient {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GSocketClientClass:
 * @parent_class: the parent class structure
 * @event: virtual method invoked on socket client or listener events
 * @_reserved: reserved for future expansion
 *
 * The #GSocketClientClass class structure.
 */
struct _GSocketClientClass {
	GObjectClass parent_class;
	void (*event)(GSocketClient *client, GSocketClientEvent event,
		      GSocketConnectable *connectable, gpointer connection);
	gpointer _reserved[4];
};
/**
 * g_socket_client_get_type:
 *
 * Returns the #GType of #GSocketClient.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_socket_client_get_type(void);
/**
 * g_socket_client_new:
 *
 * Creates a new #GSocketClient.
 *
 * Returns: (transfer full): a newly allocated #GSocketClient.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketClient *g_socket_client_new(void);
/**
 * g_socket_client_get_family:
 * @client: a #GSocketClient.
 *
 * Returns the family configured on @client.
 *
 * Returns: the configured #GSocketFamily.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketFamily g_socket_client_get_family(GSocketClient *client);
/**
 * g_socket_client_set_family:
 * @client: a #GSocketClient.
 * @family: a #GSocketFamily.
 *
 * Sets the family used by @client.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_socket_client_set_family(GSocketClient *client, GSocketFamily family);
/**
 * g_socket_client_get_socket_type:
 * @client: a #GSocketClient.
 *
 * Returns the socket type configured on @client.
 *
 * Returns: the configured #GSocketType.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketType g_socket_client_get_socket_type(GSocketClient *client);
/**
 * g_socket_client_set_socket_type:
 * @client: a #GSocketClient.
 * @type: the #GSocketType to use.
 *
 * Sets the socket type used by @client.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_socket_client_set_socket_type(GSocketClient *client, GSocketType type);
/**
 * g_socket_client_get_protocol:
 * @client: a #GSocketClient.
 *
 * Returns the protocol configured on @client.
 *
 * Returns: the configured #GSocketProtocol.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketProtocol g_socket_client_get_protocol(GSocketClient *client);
/**
 * g_socket_client_set_protocol:
 * @client: a #GSocketClient.
 * @protocol: a #GSocketProtocol.
 *
 * Sets the protocol used by @client.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_socket_client_set_protocol(GSocketClient *client, GSocketProtocol protocol);
/**
 * g_socket_client_get_local_address:
 * @client: a #GSocketClient.
 *
 * Returns the local address configured on @client.
 *
 * Returns: (transfer none nullable): a #GSocketAddress, or %NULL.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketAddress *g_socket_client_get_local_address(GSocketClient *client);
/**
 * g_socket_client_set_local_address:
 * @client: a #GSocketClient.
 * @address: (nullable): a #GSocketAddress.
 *
 * Sets the local address bound by @client.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_socket_client_set_local_address(GSocketClient *client,
						    GSocketAddress *address);
/**
 * g_socket_client_get_timeout:
 * @client: a #GSocketClient.
 *
 * Returns the timeout of @client.
 *
 * Returns: the timeout in seconds.
 *
 * Since: 2.26
 */
_GLIB_EXTERN guint g_socket_client_get_timeout(GSocketClient *client);
/**
 * g_socket_client_set_timeout:
 * @client: a #GSocketClient.
 * @timeout: the timeout in seconds.
 *
 * Sets the timeout of @client.
 *
 * Since: 2.26
 */
_GLIB_EXTERN void g_socket_client_set_timeout(GSocketClient *client, guint timeout);
/**
 * g_socket_client_connect:
 * @client: a #GSocketClient.
 * @connectable: a #GSocketConnectable.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Connects to @connectable.
 *
 * Returns: (transfer full): a newly allocated #GSocketConnection.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketConnection *g_socket_client_connect(GSocketClient *client,
							GSocketConnectable *connectable,
							GCancellable *cancellable,
							GError **error);
/**
 * g_socket_client_connect_to_host:
 * @client: a #GSocketClient.
 * @host_and_port: a hostname and optional port string.
 * @default_port: the default port number.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Connects to a host and port.
 *
 * Returns: (transfer full): a newly allocated #GSocketConnection.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketConnection *g_socket_client_connect_to_host(GSocketClient *client,
								const gchar *host_and_port,
								guint16 default_port,
								GCancellable *cancellable,
								GError **error);
/**
 * g_socket_client_connect_to_uri:
 * @client: a #GSocketClient.
 * @uri: a URI string.
 * @default_port: the default port number.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Connects to a URI.
 *
 * DTK supports TLS only when built with -Dtls=gnutls|auto; proxy support is not implemented.
 *
 * Returns: (transfer full): a newly allocated #GSocketConnection.
 *
 * Since: 2.26
 */
_GLIB_EXTERN GSocketConnection *g_socket_client_connect_to_uri(GSocketClient *client,
							       const gchar *uri,
							       guint16 default_port,
							       GCancellable *cancellable,
							       GError **error);
/**
 * g_socket_client_connect_async:
 * @client: a #GSocketClient.
 * @connectable: a #GSocketConnectable.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously connects to @connectable.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_socket_client_connect_async(GSocketClient *client,
						GSocketConnectable *connectable,
						GCancellable *cancellable,
						GAsyncReadyCallback callback,
						gpointer user_data);
/**
 * g_socket_client_connect_finish:
 * @client: a #GSocketClient.
 * @result: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous connection.
 *
 * Returns: (transfer full): a newly allocated #GSocketConnection.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketConnection *g_socket_client_connect_finish(GSocketClient *client,
							       GAsyncResult *result,
							       GError **error);
/**
 * g_socket_client_connect_to_host_async:
 * @client: a #GSocketClient.
 * @host_and_port: a hostname and optional port string.
 * @default_port: the default port number.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously connects to a host and port.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_socket_client_connect_to_host_async(GSocketClient *client,
							const gchar *host_and_port,
							guint16 default_port,
							GCancellable *cancellable,
							GAsyncReadyCallback callback,
							gpointer user_data);
/**
 * g_socket_client_connect_to_host_finish:
 * @client: a #GSocketClient.
 * @result: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous host connection.
 *
 * Returns: (transfer full): a newly allocated #GSocketConnection.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketConnection *g_socket_client_connect_to_host_finish(
	GSocketClient *client, GAsyncResult *result, GError **error);

/**
 * G_TYPE_SOCKET_CONNECTION:
 *
 * The #GType identifier for #GSocketConnection.
 */
#define G_TYPE_SOCKET_CONNECTION (g_socket_connection_get_type())
/**
 * G_SOCKET_CONNECTION:
 * @inst: the instance pointer.
 *
 * Macro or constant for SOCKET CONNECTION.
 */
#define G_SOCKET_CONNECTION(inst) \
	(G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_SOCKET_CONNECTION, GSocketConnection))
/**
 * G_IS_SOCKET_CONNECTION:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GSocketConnection instance.
 */
#define G_IS_SOCKET_CONNECTION(inst) \
	G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_SOCKET_CONNECTION)
/**
 * G_SOCKET_CONNECTION_GET_CLASS:
 * @inst: the instance pointer.
 *
 * Casts the given pointer to #GSocketConnectionGetClass.
 */
#define G_SOCKET_CONNECTION_GET_CLASS(inst) \
	(G_TYPE_INSTANCE_GET_CLASS((inst), G_TYPE_SOCKET_CONNECTION, GSocketConnectionClass))
/**
 * GSocketConnection:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GSocketConnection instance structure wraps a connected #GSocket.
 */
struct _GSocketConnection {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GSocketConnectionClass:
 * @parent_class: the parent class structure
 * @_reserved: reserved for future expansion
 *
 * The #GSocketConnectionClass class structure.
 */
struct _GSocketConnectionClass {
	GObjectClass parent_class;
	gpointer _reserved[6];
};
/**
 * g_socket_connection_get_type:
 *
 * Returns the #GType of #GSocketConnection.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_socket_connection_get_type(void);
/**
 * g_socket_connection_is_connected:
 * @connection: a #GSocketConnection.
 *
 * Checks whether @connection is connected.
 *
 * Returns: `TRUE` if @connection is connected.
 *
 * Since: 2.32
 */
_GLIB_EXTERN gboolean g_socket_connection_is_connected(GSocketConnection *connection);
/**
 * g_socket_connection_get_socket:
 * @connection: a #GSocketConnection.
 *
 * Returns the #GSocket of @connection.
 *
 * Returns: (transfer none): a #GSocket.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocket *g_socket_connection_get_socket(GSocketConnection *connection);
/**
 * g_socket_connection_get_local_address:
 * @connection: a #GSocketConnection.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the local address of @connection.
 *
 * Returns: (transfer full): a newly allocated #GSocketAddress.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketAddress *g_socket_connection_get_local_address(
	GSocketConnection *connection, GError **error);
/**
 * g_socket_connection_get_remote_address:
 * @connection: a #GSocketConnection.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns the remote address of @connection.
 *
 * Returns: (transfer full): a newly allocated #GSocketAddress.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketAddress *g_socket_connection_get_remote_address(
	GSocketConnection *connection, GError **error);

/**
 * G_TYPE_SOCKET_LISTENER:
 *
 * The #GType identifier for #GSocketListener.
 */
#define G_TYPE_SOCKET_LISTENER (g_socket_listener_get_type())
/**
 * G_SOCKET_LISTENER:
 * @inst: the instance pointer.
 *
 * Macro or constant for SOCKET LISTENER.
 */
#define G_SOCKET_LISTENER(inst) \
	(G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_SOCKET_LISTENER, GSocketListener))
/**
 * G_IS_SOCKET_LISTENER:
 * @inst: the instance pointer.
 *
 * Checks whether the given pointer is a #GSocketListener instance.
 */
#define G_IS_SOCKET_LISTENER(inst) \
	G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_SOCKET_LISTENER)
/**
 * GSocketListener:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GSocketListener instance structure accepts incoming socket connections.
 */
struct _GSocketListener {
	GObject parent_instance;
	gpointer priv;
};
/**
 * GSocketListenerClass:
 * @parent_class: the parent class structure
 * @changed: virtual method emitted when the listener changes
 * @event: virtual method invoked on socket client or listener events
 * @_reserved: reserved for future expansion
 *
 * The #GSocketListenerClass class structure.
 */
struct _GSocketListenerClass {
	GObjectClass parent_class;
	void (*changed)(GSocketListener *listener);
	void (*event)(GSocketListener *listener, GSocketListenerEvent event, GSocket *socket);
	gpointer _reserved[5];
};
/**
 * g_socket_listener_get_type:
 *
 * Returns the #GType of #GSocketListener.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_socket_listener_get_type(void);
/**
 * g_socket_listener_new:
 *
 * Creates a new #GSocketListener.
 *
 * Returns: (transfer full): a newly allocated #GSocketListener.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketListener *g_socket_listener_new(void);
/**
 * g_socket_listener_set_backlog:
 * @listener: a #GSocketListener.
 * @listen_backlog: the listen backlog size.
 *
 * Sets the listen backlog of @listener.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_socket_listener_set_backlog(GSocketListener *listener, int listen_backlog);
/**
 * g_socket_listener_add_socket:
 * @listener: a #GSocketListener.
 * @socket: a #GSocket.
 * @source_object: (nullable): the source object for the async result, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Adds @socket to @listener.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_listener_add_socket(GSocketListener *listener, GSocket *socket,
						   GObject *source_object, GError **error);
/**
 * g_socket_listener_add_address:
 * @listener: a #GSocketListener.
 * @address: a #GSocketAddress.
 * @type: the #GSocketType to use.
 * @protocol: the #GSocketProtocol to use.
 * @source_object: (nullable): the source object for the async result, or %NULL.
 * @effective_address: (out) (optional) (nullable) (transfer full): a #GSocketAddress.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates a listening socket for @address and adds it to @listener.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_listener_add_address(GSocketListener *listener,
						    GSocketAddress *address, GSocketType type,
						    GSocketProtocol protocol,
						    GObject *source_object,
						    GSocketAddress **effective_address,
						    GError **error);
/**
 * g_socket_listener_add_inet_port:
 * @listener: a #GSocketListener.
 * @port: a port number.
 * @source_object: (nullable): the source object for the async result, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Adds an IPv4/IPv6 listening port to @listener.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.22
 */
_GLIB_EXTERN gboolean g_socket_listener_add_inet_port(GSocketListener *listener, guint16 port,
						      GObject *source_object, GError **error);
/**
 * g_socket_listener_add_any_inet_port:
 * @listener: a #GSocketListener.
 * @source_object: (nullable): the source object for the async result, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Adds an ephemeral listening port to @listener.
 *
 * Returns: the selected port number.
 *
 * Since: 2.24
 */
_GLIB_EXTERN guint16 g_socket_listener_add_any_inet_port(GSocketListener *listener,
							 GObject *source_object, GError **error);
/**
 * g_socket_listener_accept_socket:
 * @listener: a #GSocketListener.
 * @source_object: (out) (optional) (nullable) (transfer none): the source object for the async result, or %NULL.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Accepts an incoming connection as a #GSocket.
 *
 * Returns: (transfer full): a newly allocated #GSocket.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocket *g_socket_listener_accept_socket(GSocketListener *listener,
						      GObject **source_object,
						      GCancellable *cancellable,
						      GError **error);
/**
 * g_socket_listener_accept:
 * @listener: a #GSocketListener.
 * @source_object: (out) (optional) (nullable) (transfer none): the source object for the async result, or %NULL.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Accepts an incoming connection as a #GSocketConnection.
 *
 * Returns: (transfer full): a newly allocated #GSocketConnection.
 *
 * Since: 2.22
 */
_GLIB_EXTERN GSocketConnection *g_socket_listener_accept(GSocketListener *listener,
							 GObject **source_object,
							 GCancellable *cancellable,
							 GError **error);
/**
 * g_socket_listener_close:
 * @listener: a #GSocketListener.
 *
 * Closes all sockets owned by @listener.
 *
 * Since: 2.22
 */
_GLIB_EXTERN void g_socket_listener_close(GSocketListener *listener);

/* ================================================================== */
/**
 * SECTION:gio-memory-streams
 * @title: Memory Streams
 * @short_description: In-memory input and output streams
 *
 * GMemoryInputStream and GMemoryOutputStream read from and write to in-memory buffers or GBytes values.
 */
/* GMemoryInputStream / GMemoryOutputStream                            */
/* ================================================================== */
/**
 * G_TYPE_MEMORY_INPUT_STREAM:
 *
 * The #GType identifier for #GMemoryInputStream.
 */
#define G_TYPE_MEMORY_INPUT_STREAM (g_memory_input_stream_get_type())
/**
 * G_MEMORY_INPUT_STREAM:
 * @o: the object pointer.
 *
 * Macro or constant for MEMORY INPUT STREAM.
 */
#define G_MEMORY_INPUT_STREAM(o) \
	(G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_MEMORY_INPUT_STREAM, GMemoryInputStream))
/**
 * G_IS_MEMORY_INPUT_STREAM:
 * @o: the object pointer.
 *
 * Checks whether the given pointer is a #GMemoryInputStream instance.
 */
#define G_IS_MEMORY_INPUT_STREAM(o) \
	G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_MEMORY_INPUT_STREAM)
/**
 * GMemoryInputStream:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GMemoryInputStream instance structure reads from in-memory data.
 */
struct _GMemoryInputStream {
	GInputStream parent_instance;
	gpointer priv;
};
/**
 * GMemoryInputStreamClass:
 * @parent_class: the parent class structure
 * @_reserved: reserved for future expansion
 *
 * The #GMemoryInputStreamClass class structure.
 */
struct _GMemoryInputStreamClass {
	GInputStreamClass parent_class;
	gpointer _reserved[5];
};
/**
 * g_memory_input_stream_get_type:
 *
 * Returns the #GType of #GMemoryInputStream.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_memory_input_stream_get_type(void);
/**
 * g_memory_input_stream_new:
 *
 * Creates a new empty #GMemoryInputStream.
 *
 * Returns: (transfer full): a newly allocated #GInputStream.
 */
_GLIB_EXTERN GInputStream *g_memory_input_stream_new(void);
/**
 * g_memory_input_stream_new_from_data:
 * @data: (array length=len) (transfer full): data passed to the callback.
 * @len: the length in bytes or elements.
 * @destroy: (nullable): a #GDestroyNotify called when the data is no longer needed, or %NULL.
 *
 * Creates a #GMemoryInputStream over a data buffer.
 *
 * Returns: (transfer full): a newly allocated #GInputStream.
 */
_GLIB_EXTERN GInputStream *g_memory_input_stream_new_from_data(const void *data, gssize len,
							       GDestroyNotify destroy);
/**
 * g_memory_input_stream_new_from_bytes:
 * @bytes: a #GBytes.
 *
 * Creates a #GMemoryInputStream over @bytes.
 *
 * Returns: (transfer full): a newly allocated #GInputStream.
 *
 * Since: 2.34
 */
_GLIB_EXTERN GInputStream *g_memory_input_stream_new_from_bytes(GBytes *bytes);
/**
 * g_memory_input_stream_add_data:
 * @stream: a stream.
 * @data: (array length=len) (transfer full): data passed to the callback.
 * @len: the length in bytes or elements.
 * @destroy: (nullable): a #GDestroyNotify called when the data is no longer needed, or %NULL.
 *
 * Appends data to @stream.
 */
_GLIB_EXTERN void g_memory_input_stream_add_data(GMemoryInputStream *stream, const void *data,
						 gssize len, GDestroyNotify destroy);
/**
 * g_memory_input_stream_add_bytes:
 * @stream: a stream.
 * @bytes: a #GBytes.
 *
 * Appends @bytes to @stream.
 *
 * Since: 2.34
 */
_GLIB_EXTERN void g_memory_input_stream_add_bytes(GMemoryInputStream *stream, GBytes *bytes);

/**
 * G_TYPE_MEMORY_OUTPUT_STREAM:
 *
 * The #GType identifier for #GMemoryOutputStream.
 */
#define G_TYPE_MEMORY_OUTPUT_STREAM (g_memory_output_stream_get_type())
/**
 * G_MEMORY_OUTPUT_STREAM:
 * @o: the object pointer.
 *
 * Macro or constant for MEMORY OUTPUT STREAM.
 */
#define G_MEMORY_OUTPUT_STREAM(o) \
	(G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_MEMORY_OUTPUT_STREAM, GMemoryOutputStream))
/**
 * G_IS_MEMORY_OUTPUT_STREAM:
 * @o: the object pointer.
 *
 * Checks whether the given pointer is a #GMemoryOutputStream instance.
 */
#define G_IS_MEMORY_OUTPUT_STREAM(o) \
	G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_MEMORY_OUTPUT_STREAM)
/**
 * GMemoryOutputStream:
 * @parent_instance: the parent instance structure
 * @priv: private instance data
 *
 * The #GMemoryOutputStream instance structure writes to an in-memory buffer.
 */
struct _GMemoryOutputStream {
	GOutputStream parent_instance;
	gpointer priv;
};
/**
 * GMemoryOutputStreamClass:
 * @parent_class: the parent class structure
 * @_reserved: reserved for future expansion
 *
 * The #GMemoryOutputStreamClass class structure.
 */
struct _GMemoryOutputStreamClass {
	GOutputStreamClass parent_class;
	gpointer _reserved[5];
};
/**
 * g_memory_output_stream_get_type:
 *
 * Returns the #GType of #GMemoryOutputStream.
 *
 * Returns: the #GType.
 *
 * Since: 2.90
 */
_GLIB_EXTERN GType g_memory_output_stream_get_type(void);
/**
 * g_memory_output_stream_new:
 * @data: (nullable): the data pointer.
 * @size: the size in bytes.
 * @realloc_function: (nullable): a #GReallocFunc.
 * @destroy_function: (nullable): a #GDestroyNotify.
 *
 * Creates a #GMemoryOutputStream over a caller-provided buffer.
 *
 * Returns: (transfer full): a newly allocated #GOutputStream.
 */
_GLIB_EXTERN GOutputStream *g_memory_output_stream_new(gpointer data, gsize size,
						       GReallocFunc realloc_function,
						       GDestroyNotify destroy_function);
/**
 * g_memory_output_stream_new_resizable:
 *
 * Creates a growable #GMemoryOutputStream.
 *
 * Returns: (transfer full): a newly allocated #GOutputStream.
 *
 * Since: 2.36
 */
_GLIB_EXTERN GOutputStream *g_memory_output_stream_new_resizable(void);
/**
 * g_memory_output_stream_get_data:
 * @ostream: a #GMemoryOutputStream.
 *
 * Returns the data buffer of @ostream.
 *
 * Returns: the output data buffer.
 */
_GLIB_EXTERN gpointer g_memory_output_stream_get_data(GMemoryOutputStream *ostream);
/**
 * g_memory_output_stream_get_size:
 * @ostream: a #GMemoryOutputStream.
 *
 * Returns the allocated size of @ostream.
 *
 * Returns: the allocated buffer size.
 */
_GLIB_EXTERN gsize g_memory_output_stream_get_size(GMemoryOutputStream *ostream);
/**
 * g_memory_output_stream_get_data_size:
 * @ostream: a #GMemoryOutputStream.
 *
 * Returns the number of bytes written to @ostream.
 *
 * Returns: the number of bytes written.
 *
 * Since: 2.18
 */
_GLIB_EXTERN gsize g_memory_output_stream_get_data_size(GMemoryOutputStream *ostream);
/**
 * g_memory_output_stream_steal_data:
 * @ostream: a #GMemoryOutputStream.
 *
 * Takes the written data from @ostream and resets it.
 *
 * Returns: the stolen data buffer, or %NULL.
 *
 * Since: 2.26
 */
_GLIB_EXTERN gpointer g_memory_output_stream_steal_data(GMemoryOutputStream *ostream);
/**
 * g_memory_output_stream_steal_as_bytes:
 * @ostream: a #GMemoryOutputStream.
 *
 * Takes the written data from @ostream as #GBytes.
 *
 * Returns: (transfer full): a newly allocated #GBytes with the written data.
 *
 * Since: 2.34
 */
_GLIB_EXTERN GBytes *g_memory_output_stream_steal_as_bytes(GMemoryOutputStream *ostream);

/* ================================================================== */
/**
 * SECTION:gio-async-file
 * @title: Asynchronous File and Stream Helpers
 * @short_description: Convenience asynchronous operations
 *
 * These convenience functions wrap synchronous local file and stream operations in GTask worker threads and deliver results through GAsyncReadyCallback.
 */
/* Async file / stream convenience APIs                                */
/* ================================================================== */
/**
 * g_file_new_tmp:
 * @tmpl: (nullable): a template string ending in XXXXXX.
 * @iostream: (out) (transfer full): a #GFileIOStream.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates a temporary file and returns a #GFile for it.
 *
 * DTK ignores @iostream and always sets it to %NULL.
 *
 * Returns: (transfer full): a newly allocated #GFile.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GFile *g_file_new_tmp(const char *tmpl, GFileIOStream **iostream, GError **error);
/**
 * g_file_new_build_filename:
 * @first_element: the first path element.
 * @...: additional path elements terminated by %NULL.
 *
 * Creates a #GFile from path elements.
 *
 * Returns: (transfer full): a newly allocated #GFile.
 *
 * Since: 2.56
 */
_GLIB_EXTERN GFile *g_file_new_build_filename(const gchar *first_element, ...)
	G_GNUC_NULL_TERMINATED;
/**
 * g_file_new_build_filenamev:
 * @args: a #va_list of arguments.
 *
 * Creates a #GFile from a string array of path elements.
 *
 * Returns: (transfer full): a newly allocated #GFile.
 *
 * Since: 2.78
 */
_GLIB_EXTERN GFile *g_file_new_build_filenamev(const gchar *const *args);
/**
 * g_file_get_parse_name:
 * @file: a #GFile.
 *
 * Returns a parse name for @file.
 *
 * Returns: (transfer full): a newly allocated string.
 */
_GLIB_EXTERN char *g_file_get_parse_name(GFile *file);
/**
 * g_file_has_parent:
 * @file: a #GFile.
 * @parent: (nullable): a #GFile.
 *
 * Checks whether @file has @parent as a parent.
 *
 * Returns: `TRUE` if @file has @parent as a parent.
 *
 * Since: 2.24
 */
_GLIB_EXTERN gboolean g_file_has_parent(GFile *file, GFile *parent);
/**
 * g_file_has_prefix:
 * @file: a #GFile.
 * @prefix: the prefix to check for.
 *
 * Checks whether @file is inside @prefix.
 *
 * Returns: `TRUE` if @file is inside @prefix.
 */
_GLIB_EXTERN gboolean g_file_has_prefix(GFile *file, GFile *prefix);
/**
 * g_file_get_relative_path:
 * @parent: a #GFile.
 * @descendant: a #GFile.
 *
 * Returns the path of @descendant relative to @parent.
 *
 * Returns: (transfer full nullable): a newly allocated string, or %NULL.
 */
_GLIB_EXTERN char *g_file_get_relative_path(GFile *parent, GFile *descendant);
/**
 * g_file_load_contents:
 * @file: a #GFile.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @contents: (out) (array length=length) (transfer full): return location for the newly allocated contents.
 * @length: (out) (optional) (nullable) (transfer full): the length in bytes or elements.
 * @etag_out: (out) (optional) (nullable) (transfer full): return location for the entity tag, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Loads the entire contents of @file into memory.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_load_contents(GFile *file, GCancellable *cancellable,
					   char **contents, gsize *length, char **etag_out,
					   GError **error);
/**
 * g_file_load_bytes:
 * @file: a #GFile.
 * @cancellable: (nullable): optional #GCancellable.
 * @etag_out: (out) (optional) (nullable): return location for the entity tag.
 * @error: return location for a #GError.
 *
 * Loads the entire contents of @file into a #GBytes.
 *
 * Returns: (transfer full): the file contents, or %NULL on error.
 */
_GLIB_EXTERN GBytes *g_file_load_bytes(GFile *file, GCancellable *cancellable,
				       gchar **etag_out, GError **error);
/**
 * g_file_replace_contents:
 * @file: a #GFile.
 * @contents: (array length=length): the new contents to write.
 * @length: the length of @contents in bytes.
 * @etag: (nullable): a string.
 * @make_backup: a boolean flag.
 * @flags: a set of flags.
 * @new_etag: (out) (optional) (nullable) (transfer full): return location for the new entity tag, or %NULL.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Replaces the contents of @file.
 *
 * DTK ignores @etag and treats @make_backup as a best-effort copy.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_replace_contents(GFile *file, const char *contents, gsize length,
					      const char *etag, gboolean make_backup,
					      GFileCreateFlags flags, char **new_etag,
					      GCancellable *cancellable, GError **error);
/**
 * g_file_read_async:
 * @file: a #GFile.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously opens @file for reading.
 */
_GLIB_EXTERN void g_file_read_async(GFile *file, int io_priority, GCancellable *cancellable,
				    GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_file_read_finish:
 * @file: a #GFile.
 * @res: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous read operation.
 *
 * Returns: (transfer full): a newly allocated #GFileInputStream.
 */
_GLIB_EXTERN GFileInputStream *g_file_read_finish(GFile *file, GAsyncResult *res,
						  GError **error);
/**
 * g_file_append_to_async:
 * @file: a #GFile.
 * @flags: a set of flags.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously opens @file for appending.
 */
_GLIB_EXTERN void g_file_append_to_async(GFile *file, GFileCreateFlags flags, int io_priority,
					 GCancellable *cancellable, GAsyncReadyCallback callback,
					 gpointer user_data);
/**
 * g_file_append_to_finish:
 * @file: a #GFile.
 * @res: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous append operation.
 *
 * Returns: (transfer full): a newly allocated #GFileOutputStream.
 */
_GLIB_EXTERN GFileOutputStream *g_file_append_to_finish(GFile *file, GAsyncResult *res,
							GError **error);
/**
 * g_file_create_async:
 * @file: a #GFile.
 * @flags: a set of flags.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously creates @file.
 */
_GLIB_EXTERN void g_file_create_async(GFile *file, GFileCreateFlags flags, int io_priority,
				      GCancellable *cancellable, GAsyncReadyCallback callback,
				      gpointer user_data);
/**
 * g_file_create_finish:
 * @file: a #GFile.
 * @res: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous create operation.
 *
 * Returns: (transfer full): a newly allocated #GFileOutputStream.
 */
_GLIB_EXTERN GFileOutputStream *g_file_create_finish(GFile *file, GAsyncResult *res,
						     GError **error);
/**
 * g_file_replace_async:
 * @file: a #GFile.
 * @etag: (nullable): a string.
 * @make_backup: a boolean flag.
 * @flags: a set of flags.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously replaces @file.
 */
_GLIB_EXTERN void g_file_replace_async(GFile *file, const char *etag, gboolean make_backup,
				       GFileCreateFlags flags, int io_priority,
				       GCancellable *cancellable, GAsyncReadyCallback callback,
				       gpointer user_data);
/**
 * g_file_replace_finish:
 * @file: a #GFile.
 * @res: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous replace operation.
 *
 * Returns: (transfer full): a newly allocated #GFileOutputStream.
 */
_GLIB_EXTERN GFileOutputStream *g_file_replace_finish(GFile *file, GAsyncResult *res,
						      GError **error);
/**
 * g_file_delete_async:
 * @file: a #GFile.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously deletes @file.
 *
 * Since: 2.34
 */
_GLIB_EXTERN void g_file_delete_async(GFile *file, int io_priority, GCancellable *cancellable,
				      GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_file_delete_finish:
 * @file: a #GFile.
 * @res: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous delete operation.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.34
 */
_GLIB_EXTERN gboolean g_file_delete_finish(GFile *file, GAsyncResult *res, GError **error);
/**
 * g_file_make_directory_async:
 * @file: a #GFile.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously creates a directory at @file.
 *
 * Since: 2.38
 */
_GLIB_EXTERN void g_file_make_directory_async(GFile *file, int io_priority,
					      GCancellable *cancellable,
					      GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_file_make_directory_finish:
 * @file: a #GFile.
 * @res: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous directory creation.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.38
 */
_GLIB_EXTERN gboolean g_file_make_directory_finish(GFile *file, GAsyncResult *res,
						   GError **error);
/**
 * g_file_query_info_async:
 * @file: a #GFile.
 * @attributes: an attribute query string.
 * @flags: a set of flags.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously queries attributes of @file.
 */
_GLIB_EXTERN void g_file_query_info_async(GFile *file, const char *attributes,
					  GFileQueryInfoFlags flags, int io_priority,
					  GCancellable *cancellable,
					  GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_file_query_info_finish:
 * @file: a #GFile.
 * @res: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous query-info operation.
 *
 * Returns: (transfer full): a newly allocated #GFileInfo.
 */
_GLIB_EXTERN GFileInfo *g_file_query_info_finish(GFile *file, GAsyncResult *res,
						 GError **error);
/**
 * g_file_enumerate_children_async:
 * @file: a #GFile.
 * @attributes: an attribute query string.
 * @flags: a set of flags.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously enumerates children of @file.
 */
_GLIB_EXTERN void g_file_enumerate_children_async(GFile *file, const char *attributes,
						  GFileQueryInfoFlags flags, int io_priority,
						  GCancellable *cancellable,
						  GAsyncReadyCallback callback,
						  gpointer user_data);
/**
 * g_file_enumerate_children_finish:
 * @file: a #GFile.
 * @res: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous child enumeration.
 *
 * Returns: (transfer full): a newly allocated #GFileEnumerator.
 */
_GLIB_EXTERN GFileEnumerator *g_file_enumerate_children_finish(GFile *file, GAsyncResult *res,
							       GError **error);
/**
 * g_file_load_contents_async:
 * @file: a #GFile.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously loads the contents of @file.
 */
_GLIB_EXTERN void g_file_load_contents_async(GFile *file, GCancellable *cancellable,
					     GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_file_load_contents_finish:
 * @file: a #GFile.
 * @res: a #GAsyncResult.
 * @contents: (out) (array length=length) (transfer full): return location for the newly allocated contents.
 * @length: (out) (optional) (nullable) (transfer full): return location for the contents length, or %NULL.
 * @etag_out: (out) (optional) (nullable) (transfer full): return location for the entity tag, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous contents load.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_load_contents_finish(GFile *file, GAsyncResult *res,
						  char **contents, gsize *length,
						  char **etag_out, GError **error);
/**
 * g_file_replace_contents_async:
 * @file: a #GFile.
 * @contents: (array length=length): the new contents to write.
 * @length: the length of @contents in bytes.
 * @etag: (nullable): a string.
 * @make_backup: a boolean flag.
 * @flags: a set of flags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously replaces the contents of @file.
 */
_GLIB_EXTERN void g_file_replace_contents_async(GFile *file, const char *contents, gsize length,
						const char *etag, gboolean make_backup,
						GFileCreateFlags flags, GCancellable *cancellable,
						GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_file_replace_contents_bytes_async:
 * @file: a #GFile.
 * @contents: the new contents as #GBytes.
 * @etag: (nullable): a string.
 * @make_backup: a boolean flag.
 * @flags: a set of flags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously replaces the contents of @file from #GBytes.
 *
 * Since: 2.40
 */
_GLIB_EXTERN void g_file_replace_contents_bytes_async(GFile *file, GBytes *contents,
						      const char *etag, gboolean make_backup,
						      GFileCreateFlags flags,
						      GCancellable *cancellable,
						      GAsyncReadyCallback callback,
						      gpointer user_data);
/**
 * g_file_replace_contents_finish:
 * @file: a #GFile.
 * @res: a #GAsyncResult.
 * @new_etag: (out) (optional) (nullable) (transfer full): return location for the new entity tag, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous contents replacement.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_replace_contents_finish(GFile *file, GAsyncResult *res,
						     char **new_etag, GError **error);
/**
 * g_file_copy_async:
 * @source: the source #GFile.
 * @destination: the destination #GFile.
 * @flags: a set of #GFileCopyFlags.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @progress_callback: (nullable): a pointer to user data.
 * @progress_callback_data: (nullable): the progress callback data.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously copies @source to @destination.
 */
_GLIB_EXTERN void g_file_copy_async(GFile *source, GFile *destination, GFileCopyFlags flags,
				    int io_priority, GCancellable *cancellable,
				    void *progress_callback, gpointer progress_callback_data,
				    GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_file_copy_finish:
 * @file: a #GFile.
 * @res: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous copy operation.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_file_copy_finish(GFile *file, GAsyncResult *res, GError **error);
/**
 * g_file_move_async:
 * @source: the source #GFile.
 * @destination: the destination #GFile.
 * @flags: a set of #GFileCopyFlags.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @progress_callback: (nullable): a pointer to user data.
 * @progress_callback_data: (nullable): the progress callback data.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously moves @source to @destination.
 *
 * Since: 2.72
 */
_GLIB_EXTERN void g_file_move_async(GFile *source, GFile *destination, GFileCopyFlags flags,
				    int io_priority, GCancellable *cancellable,
				    void *progress_callback, gpointer progress_callback_data,
				    GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_file_move_finish:
 * @file: a #GFile.
 * @res: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous move operation.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.72
 */
_GLIB_EXTERN gboolean g_file_move_finish(GFile *file, GAsyncResult *res, GError **error);

/**
 * g_input_stream_read_async:
 * @stream: a #GInputStream.
 * @buffer: (out) (array length=count) (transfer none): a buffer to store the data.
 * @count: the number of elements or bytes.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously reads from @stream.
 */
_GLIB_EXTERN void g_input_stream_read_async(GInputStream *stream, void *buffer, gsize count,
					    int io_priority, GCancellable *cancellable,
					    GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_input_stream_read_finish:
 * @stream: a #GInputStream.
 * @result: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous read.
 *
 * Returns: the number of bytes transferred, or -1 on error.
 */
_GLIB_EXTERN gssize g_input_stream_read_finish(GInputStream *stream, GAsyncResult *result,
					       GError **error);
/**
 * g_input_stream_read_all_async:
 * @stream: a #GInputStream.
 * @buffer: (out) (array length=count) (transfer none): a buffer to store the data.
 * @count: the number of elements or bytes.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously reads all requested bytes from @stream.
 *
 * Since: 2.44
 */
_GLIB_EXTERN void g_input_stream_read_all_async(GInputStream *stream, void *buffer, gsize count,
						int io_priority, GCancellable *cancellable,
						GAsyncReadyCallback callback,
						gpointer user_data);
/**
 * g_input_stream_read_all_finish:
 * @stream: a #GInputStream.
 * @result: a #GAsyncResult.
 * @bytes_read: (out) (transfer full): return location for the number of bytes read, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous read-all operation.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.44
 */
_GLIB_EXTERN gboolean g_input_stream_read_all_finish(GInputStream *stream, GAsyncResult *result,
						     gsize *bytes_read, GError **error);
/**
 * g_input_stream_read_bytes_async:
 * @stream: a #GInputStream.
 * @count: the number of elements or bytes.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously reads bytes from @stream.
 *
 * Since: 2.34
 */
_GLIB_EXTERN void g_input_stream_read_bytes_async(GInputStream *stream, gsize count,
						  int io_priority, GCancellable *cancellable,
						  GAsyncReadyCallback callback,
						  gpointer user_data);
/**
 * g_input_stream_read_bytes_finish:
 * @stream: a #GInputStream.
 * @result: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous read-bytes operation.
 *
 * Returns: (transfer full): a newly allocated #GBytes.
 *
 * Since: 2.34
 */
_GLIB_EXTERN GBytes *g_input_stream_read_bytes_finish(GInputStream *stream,
						      GAsyncResult *result, GError **error);
/**
 * g_input_stream_skip_async:
 * @stream: a #GInputStream.
 * @count: the number of elements or bytes.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously skips bytes in @stream.
 */
_GLIB_EXTERN void g_input_stream_skip_async(GInputStream *stream, gsize count, int io_priority,
					    GCancellable *cancellable,
					    GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_input_stream_skip_finish:
 * @stream: a #GInputStream.
 * @result: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous skip.
 *
 * Returns: the number of bytes transferred, or -1 on error.
 */
_GLIB_EXTERN gssize g_input_stream_skip_finish(GInputStream *stream, GAsyncResult *result,
					       GError **error);
/**
 * g_input_stream_close_async:
 * @stream: a #GInputStream.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously closes @stream.
 */
_GLIB_EXTERN void g_input_stream_close_async(GInputStream *stream, int io_priority,
					     GCancellable *cancellable,
					     GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_input_stream_close_finish:
 * @stream: a #GInputStream.
 * @result: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous close.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_input_stream_close_finish(GInputStream *stream, GAsyncResult *result,
						  GError **error);
/**
 * g_output_stream_write_async:
 * @stream: a #GOutputStream.
 * @buffer: (array length=count): a buffer to store the data.
 * @count: the number of elements or bytes.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously writes to @stream.
 */
_GLIB_EXTERN void g_output_stream_write_async(GOutputStream *stream, const void *buffer,
					      gsize count, int io_priority,
					      GCancellable *cancellable,
					      GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_output_stream_write_finish:
 * @stream: a #GOutputStream.
 * @result: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous write.
 *
 * Returns: the number of bytes transferred, or -1 on error.
 */
_GLIB_EXTERN gssize g_output_stream_write_finish(GOutputStream *stream, GAsyncResult *result,
						 GError **error);
/**
 * g_output_stream_write_all_async:
 * @stream: a #GOutputStream.
 * @buffer: (array length=count): a buffer to store the data.
 * @count: the number of elements or bytes.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously writes all bytes to @stream.
 *
 * Since: 2.44
 */
_GLIB_EXTERN void g_output_stream_write_all_async(GOutputStream *stream, const void *buffer,
						  gsize count, int io_priority,
						  GCancellable *cancellable,
						  GAsyncReadyCallback callback,
						  gpointer user_data);
/**
 * g_output_stream_write_all_finish:
 * @stream: a #GOutputStream.
 * @result: a #GAsyncResult.
 * @bytes_written: (out) (optional) (nullable) (transfer full): return location for the number of bytes written, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous write-all operation.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 *
 * Since: 2.44
 */
_GLIB_EXTERN gboolean g_output_stream_write_all_finish(GOutputStream *stream,
						       GAsyncResult *result,
						       gsize *bytes_written, GError **error);
/**
 * g_output_stream_write_bytes_async:
 * @stream: a #GOutputStream.
 * @bytes: a #GBytes.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously writes #GBytes to @stream.
 */
_GLIB_EXTERN void g_output_stream_write_bytes_async(GOutputStream *stream, GBytes *bytes,
						    int io_priority, GCancellable *cancellable,
						    GAsyncReadyCallback callback,
						    gpointer user_data);
/**
 * g_output_stream_write_bytes_finish:
 * @stream: a #GOutputStream.
 * @result: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous write-bytes operation.
 *
 * Returns: the number of bytes transferred, or -1 on error.
 */
_GLIB_EXTERN gssize g_output_stream_write_bytes_finish(GOutputStream *stream,
						       GAsyncResult *result, GError **error);
/**
 * g_output_stream_flush_async:
 * @stream: a #GOutputStream.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously flushes @stream.
 */
_GLIB_EXTERN void g_output_stream_flush_async(GOutputStream *stream, int io_priority,
					      GCancellable *cancellable,
					      GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_output_stream_flush_finish:
 * @stream: a #GOutputStream.
 * @result: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous flush.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_output_stream_flush_finish(GOutputStream *stream, GAsyncResult *result,
						   GError **error);
/**
 * g_output_stream_close_async:
 * @stream: a #GOutputStream.
 * @io_priority: the I/O priority.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @callback: (nullable): the callback function.
 * @user_data: (nullable): user data passed to the callback.
 *
 * Asynchronously closes @stream.
 */
_GLIB_EXTERN void g_output_stream_close_async(GOutputStream *stream, int io_priority,
					      GCancellable *cancellable,
					      GAsyncReadyCallback callback, gpointer user_data);
/**
 * g_output_stream_close_finish:
 * @stream: a #GOutputStream.
 * @result: a #GAsyncResult.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Finishes an asynchronous close.
 *
 * Returns: `TRUE` on success, `FALSE` otherwise.
 */
_GLIB_EXTERN gboolean g_output_stream_close_finish(GOutputStream *stream, GAsyncResult *result,
						   GError **error);

/* ================================================================== */
/**
 * SECTION:gio-settings
 * @title: GSettings
 * @short_description: Schema-based application settings with keyfile and memory backends
 *
 * DTK implements GSettings together with GSettingsSchemaSource, GSettingsSchema and GSettingsSchemaKey. Schemas are loaded from gschemas.compiled or directly from .gschema.xml files in schema directories (GSETTINGS_SCHEMA_DIR and the XDG data directories). The built-in backends are an in-memory backend (GSETTINGS_BACKEND=memory) and a keyfile backend (GSETTINGS_BACKEND=keyfile, default: $XDG_CONFIG_HOME/glib-2.0/settings/keyfile). There is no dconf or D-Bus dependency.
 */
/* --- GSettings schema API --- */
/**
 * GSettingsSchemaSource:
 *
 * A reference-counted source of settings schemas.
 */
typedef struct _GSettingsSchemaSource GSettingsSchemaSource;
/**
 * GSettingsSchema:
 *
 * A reference-counted settings schema definition.
 */
typedef struct _GSettingsSchema GSettingsSchema;
/**
 * GSettingsSchemaKey:
 *
 * A reference-counted settings schema key definition.
 */
typedef struct _GSettingsSchemaKey GSettingsSchemaKey;
/**
 * G_TYPE_SETTINGS_SCHEMA_SOURCE:
 *
 * The #GType identifier for #GSettingsSchemaSource.
 */
#define G_TYPE_SETTINGS_SCHEMA_SOURCE (g_settings_schema_source_get_type())
/**
 * G_TYPE_SETTINGS_SCHEMA:
 *
 * The #GType identifier for #GSettingsSchema.
 */
#define G_TYPE_SETTINGS_SCHEMA (g_settings_schema_get_type())
/**
 * G_TYPE_SETTINGS_SCHEMA_KEY:
 *
 * The #GType identifier for #GSettingsSchemaKey.
 */
#define G_TYPE_SETTINGS_SCHEMA_KEY (g_settings_schema_key_get_type())
/**
 * g_settings_schema_source_get_type:
 *
 * Returns the #GType of #GSettingsSchemaSource.
 *
 * Returns: the #GType.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GType g_settings_schema_source_get_type(void);
/**
 * g_settings_schema_get_type:
 *
 * Returns the #GType of #GSettingsSchema.
 *
 * Returns: the #GType.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GType g_settings_schema_get_type(void);
/**
 * g_settings_schema_key_get_type:
 *
 * Returns the #GType of #GSettingsSchemaKey.
 *
 * Returns: the #GType.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GType g_settings_schema_key_get_type(void);
/**
 * g_settings_schema_source_get_default:
 *
 * Returns the default system schema source.
 *
 * Returns: (transfer none) (nullable): the default #GSettingsSchemaSource.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GSettingsSchemaSource *g_settings_schema_source_get_default(void);
/**
 * g_settings_schema_source_ref:
 * @source: a #GSettingsSchemaSource.
 *
 * Increments the reference count of @source.
 *
 * Returns: (transfer full): @source.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GSettingsSchemaSource *g_settings_schema_source_ref(GSettingsSchemaSource *source);
/**
 * g_settings_schema_source_unref:
 * @source: (nullable): a #GSettingsSchemaSource.
 *
 * Decrements the reference count of @source.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_settings_schema_source_unref(GSettingsSchemaSource *source);
/**
 * g_settings_schema_source_new_from_directory:
 * @directory: the schema directory.
 * @parent: (nullable): a parent source.
 * @trusted: whether the directory is trusted.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates a new schema source from @directory, which may contain
 * gschemas.compiled or .gschema.xml files.
 *
 * Returns: (transfer full) (nullable): a new #GSettingsSchemaSource.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GSettingsSchemaSource *g_settings_schema_source_new_from_directory(
	const gchar *directory, GSettingsSchemaSource *parent, gboolean trusted, GError **error);
/**
 * g_settings_schema_source_lookup:
 * @source: a #GSettingsSchemaSource.
 * @schema_id: the schema identifier.
 * @recursive: whether to search the parent source.
 *
 * Looks up a schema by identifier.
 *
 * Returns: (transfer full) (nullable): the #GSettingsSchema, or %NULL.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GSettingsSchema *g_settings_schema_source_lookup(GSettingsSchemaSource *source,
							     const gchar *schema_id,
							     gboolean recursive);
/**
 * g_settings_schema_source_list_schemas:
 * @source: a #GSettingsSchemaSource.
 * @recursive: whether to include the parent source.
 * @non_relocatable: (out) (array zero-terminated=1) (transfer full): return location for non-relocatable schema IDs.
 * @relocatable: (out) (array zero-terminated=1) (transfer full): return location for relocatable schema IDs.
 *
 * Lists schemas available in @source.
 *
 * Since: 2.40
 */
_GLIB_EXTERN void g_settings_schema_source_list_schemas(GSettingsSchemaSource *source,
							gboolean recursive,
							gchar ***non_relocatable,
							gchar ***relocatable);
/**
 * g_settings_schema_ref:
 * @schema: a #GSettingsSchema.
 *
 * Increments the reference count of @schema.
 *
 * Returns: (transfer full): @schema.
 *
 * Since: 2.32
 */
_GLIB_EXTERN GSettingsSchema *g_settings_schema_ref(GSettingsSchema *schema);
/**
 * g_settings_schema_unref:
 * @schema: (nullable): a #GSettingsSchema.
 *
 * Decrements the reference count of @schema.
 *
 * Since: 2.32
 */
_GLIB_EXTERN void g_settings_schema_unref(GSettingsSchema *schema);
/**
 * g_settings_schema_get_id:
 * @schema: a #GSettingsSchema.
 *
 * Returns the schema identifier.
 *
 * Returns: (transfer none): the schema ID.
 *
 * Since: 2.32
 */
_GLIB_EXTERN const gchar *g_settings_schema_get_id(GSettingsSchema *schema);
/**
 * g_settings_schema_get_path:
 * @schema: a #GSettingsSchema.
 *
 * Returns the schema path, or %NULL for a relocatable schema.
 *
 * Returns: (transfer none) (nullable): the path.
 *
 * Since: 2.32
 */
_GLIB_EXTERN const gchar *g_settings_schema_get_path(GSettingsSchema *schema);
/**
 * g_settings_schema_get_key:
 * @schema: a #GSettingsSchema.
 * @name: the key name.
 *
 * Looks up a key definition.
 *
 * Returns: (transfer full) (nullable): a #GSettingsSchemaKey, or %NULL.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GSettingsSchemaKey *g_settings_schema_get_key(GSettingsSchema *schema,
							   const gchar *name);
/**
 * g_settings_schema_has_key:
 * @schema: a #GSettingsSchema.
 * @name: the key name.
 *
 * Checks whether @schema has key @name.
 *
 * Returns: `TRUE` if the key exists.
 *
 * Since: 2.40
 */
_GLIB_EXTERN gboolean g_settings_schema_has_key(GSettingsSchema *schema, const gchar *name);
/**
 * g_settings_schema_list_keys:
 * @schema: a #GSettingsSchema.
 *
 * Lists all key names in @schema.
 *
 * Returns: (transfer full) (array zero-terminated=1): the key names.
 *
 * Since: 2.46
 */
_GLIB_EXTERN gchar **g_settings_schema_list_keys(GSettingsSchema *schema);
/**
 * g_settings_schema_list_children:
 * @schema: a #GSettingsSchema.
 *
 * Lists child schema names declared by @schema.
 *
 * Returns: (transfer full) (array zero-terminated=1): the child names.
 *
 * Since: 2.44
 */
_GLIB_EXTERN gchar **g_settings_schema_list_children(GSettingsSchema *schema);
/**
 * g_settings_schema_key_ref:
 * @key: a #GSettingsSchemaKey.
 *
 * Increments the reference count of @key.
 *
 * Returns: (transfer full): @key.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GSettingsSchemaKey *g_settings_schema_key_ref(GSettingsSchemaKey *key);
/**
 * g_settings_schema_key_unref:
 * @key: (nullable): a #GSettingsSchemaKey.
 *
 * Decrements the reference count of @key.
 *
 * Since: 2.40
 */
_GLIB_EXTERN void g_settings_schema_key_unref(GSettingsSchemaKey *key);
/**
 * g_settings_schema_key_get_value_type:
 * @key: a #GSettingsSchemaKey.
 *
 * Returns the #GVariantType of @key.
 *
 * Returns: (transfer none): the value type.
 *
 * Since: 2.40
 */
_GLIB_EXTERN const GVariantType *g_settings_schema_key_get_value_type(GSettingsSchemaKey *key);
/**
 * g_settings_schema_key_get_default_value:
 * @key: a #GSettingsSchemaKey.
 *
 * Returns the default value of @key.
 *
 * Returns: (transfer full): a new reference to the default value.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GVariant *g_settings_schema_key_get_default_value(GSettingsSchemaKey *key);
/**
 * g_settings_schema_key_get_range:
 * @key: a #GSettingsSchemaKey.
 *
 * Returns the range of @key as a (sv) variant.
 *
 * Returns: (transfer full): a new reference to the range description.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GVariant *g_settings_schema_key_get_range(GSettingsSchemaKey *key);
/**
 * g_settings_schema_key_range_check:
 * @key: a #GSettingsSchemaKey.
 * @value: a #GVariant.
 *
 * Checks whether @value is valid for @key.
 *
 * Returns: `TRUE` if @value is in range.
 *
 * Since: 2.40
 */
_GLIB_EXTERN gboolean g_settings_schema_key_range_check(GSettingsSchemaKey *key, GVariant *value);
/**
 * g_settings_schema_key_get_name:
 * @key: a #GSettingsSchemaKey.
 *
 * Returns the name of @key.
 *
 * Returns: (transfer none): the key name.
 *
 * Since: 2.44
 */
_GLIB_EXTERN const gchar *g_settings_schema_key_get_name(GSettingsSchemaKey *key);
/**
 * g_settings_schema_key_get_summary:
 * @key: a #GSettingsSchemaKey.
 *
 * Returns the summary of @key.
 *
 * Returns: (transfer none) (nullable): the summary.
 *
 * Since: 2.40
 */
_GLIB_EXTERN const gchar *g_settings_schema_key_get_summary(GSettingsSchemaKey *key);
/**
 * g_settings_schema_key_get_description:
 * @key: a #GSettingsSchemaKey.
 *
 * Returns the description of @key.
 *
 * Returns: (transfer none) (nullable): the description.
 *
 * Since: 2.40
 */
_GLIB_EXTERN const gchar *g_settings_schema_key_get_description(GSettingsSchemaKey *key);

/* --- GSettings backend --- */
/**
 * GSettingsBackend:
 *
 * The base type for settings storage backends.
 */
typedef struct _GSettingsBackend GSettingsBackend;
/**
 * GSettingsBackendClass:
 *
 * The class structure for #GSettingsBackend.
 */
typedef struct _GSettingsBackendClass GSettingsBackendClass;
/**
 * GSettingsBackendPrivate:
 *
 * Private data for #GSettingsBackend.
 */
typedef struct _GSettingsBackendPrivate GSettingsBackendPrivate;
/**
 * G_TYPE_SETTINGS_BACKEND:
 *
 * The #GType identifier for #GSettingsBackend.
 */
#define G_TYPE_SETTINGS_BACKEND (g_settings_backend_get_type())
/**
 * G_SETTINGS_BACKEND:
 * @inst: the instance pointer.
 *
 * Casts @inst to #GSettingsBackend.
 */
#define G_SETTINGS_BACKEND(inst) (G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_SETTINGS_BACKEND, GSettingsBackend))
/**
 * G_IS_SETTINGS_BACKEND:
 * @inst: the instance pointer.
 *
 * Checks whether @inst is a #GSettingsBackend.
 */
#define G_IS_SETTINGS_BACKEND(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_SETTINGS_BACKEND)
/**
 * G_SETTINGS_BACKEND_CLASS:
 * @klass: the class pointer.
 *
 * Casts @klass to #GSettingsBackendClass.
 */
#define G_SETTINGS_BACKEND_CLASS(klass) (G_TYPE_CHECK_CLASS_CAST((klass), G_TYPE_SETTINGS_BACKEND, GSettingsBackendClass))
/**
 * G_IS_SETTINGS_BACKEND_CLASS:
 * @klass: the class pointer.
 *
 * Checks whether @klass is a #GSettingsBackendClass.
 */
#define G_IS_SETTINGS_BACKEND_CLASS(klass) G_TYPE_CHECK_CLASS_TYPE((klass), G_TYPE_SETTINGS_BACKEND)
/**
 * G_SETTINGS_BACKEND_GET_CLASS:
 * @inst: the instance pointer.
 *
 * Returns the class of @inst.
 */
#define G_SETTINGS_BACKEND_GET_CLASS(inst) (G_TYPE_INSTANCE_GET_CLASS((inst), G_TYPE_SETTINGS_BACKEND, GSettingsBackendClass))
/**
 * GSettingsBackendClass:
 */
struct _GSettingsBackendClass {
	GObjectClass parent_class;
	GVariant *(*read)(GSettingsBackend *backend, const gchar *key,
			  const GVariantType *expected_type, gboolean default_value);
	gboolean (*get_writable)(GSettingsBackend *backend, const gchar *key);
	gboolean (*write)(GSettingsBackend *backend, const gchar *key, GVariant *value,
			  gpointer origin_tag);
	void (*reset)(GSettingsBackend *backend, const gchar *key, gpointer origin_tag);
	void (*sync)(GSettingsBackend *backend);
	gpointer padding[27];
};
/**
 * GSettingsBackend:
 */
struct _GSettingsBackend {
	GObject parent_instance;
	GSettingsBackendPrivate *priv;
};
/**
 * g_settings_backend_get_type:
 *
 * Returns the #GType of #GSettingsBackend.
 *
 * Returns: the #GType.
 */
_GLIB_EXTERN GType g_settings_backend_get_type(void);
/**
 * g_settings_backend_get_default:
 *
 * Returns the default settings backend, selected by GSETTINGS_BACKEND.
 *
 * Returns: (transfer full): a new reference to the default backend.
 */
_GLIB_EXTERN GSettingsBackend *g_settings_backend_get_default(void);
/**
 * g_keyfile_settings_backend_new:
 * @filename: the keyfile path.
 * @root_path: (nullable): the root settings path.
 * @root_group: (nullable): the keyfile root group.
 *
 * Creates a keyfile-backed settings backend.
 *
 * Returns: (transfer full): a new #GSettingsBackend.
 */
_GLIB_EXTERN GSettingsBackend *g_keyfile_settings_backend_new(const gchar *filename,
							      const gchar *root_path,
							      const gchar *root_group);
/**
 * g_memory_settings_backend_new:
 *
 * Creates an in-memory settings backend.
 *
 * Returns: (transfer full): a new #GSettingsBackend.
 */
_GLIB_EXTERN GSettingsBackend *g_memory_settings_backend_new(void);
/**
 * g_null_settings_backend_new:
 *
 * Creates a read-only empty settings backend.
 *
 * Returns: (transfer full): a new #GSettingsBackend.
 */
_GLIB_EXTERN GSettingsBackend *g_null_settings_backend_new(void);

/* --- GSettings --- */
/**
 * GSettings:
 *
 * A settings object for a schema and path.
 */
typedef struct _GSettings GSettings;
/**
 * GSettingsClass:
 *
 * The class structure for #GSettings.
 */
typedef struct _GSettingsClass GSettingsClass;
/**
 * GSettingsPrivate:
 *
 * Private data for #GSettings.
 */
typedef struct _GSettingsPrivate GSettingsPrivate;
/**
 * G_TYPE_SETTINGS:
 *
 * The #GType identifier for #GSettings.
 */
#define G_TYPE_SETTINGS (g_settings_get_type())
/**
 * G_SETTINGS:
 * @inst: the instance pointer.
 *
 * Casts @inst to #GSettings.
 */
#define G_SETTINGS(inst) (G_TYPE_CHECK_INSTANCE_CAST((inst), G_TYPE_SETTINGS, GSettings))
/**
 * G_IS_SETTINGS:
 * @inst: the instance pointer.
 *
 * Checks whether @inst is a #GSettings.
 */
#define G_IS_SETTINGS(inst) G_TYPE_CHECK_INSTANCE_TYPE((inst), G_TYPE_SETTINGS)
/**
 * G_SETTINGS_CLASS:
 * @klass: the class pointer.
 *
 * Casts @klass to #GSettingsClass.
 */
#define G_SETTINGS_CLASS(klass) (G_TYPE_CHECK_CLASS_CAST((klass), G_TYPE_SETTINGS, GSettingsClass))
/**
 * G_IS_SETTINGS_CLASS:
 * @klass: the class pointer.
 *
 * Checks whether @klass is a #GSettingsClass.
 */
#define G_IS_SETTINGS_CLASS(klass) G_TYPE_CHECK_CLASS_TYPE((klass), G_TYPE_SETTINGS)
/**
 * G_SETTINGS_GET_CLASS:
 * @inst: the instance pointer.
 *
 * Returns the class of @inst.
 */
#define G_SETTINGS_GET_CLASS(inst) (G_TYPE_INSTANCE_GET_CLASS((inst), G_TYPE_SETTINGS, GSettingsClass))
/**
 * GSettingsClass:
 */
struct _GSettingsClass {
	GObjectClass parent_class;
	void (*writable_changed)(GSettings *settings, const gchar *key);
	void (*changed)(GSettings *settings, const gchar *key);
	gboolean (*writable_change_event)(GSettings *settings, GQuark key);
	gboolean (*change_event)(GSettings *settings, const GQuark *keys, gint n_keys);
	gpointer padding[20];
};
/**
 * GSettings:
 */
struct _GSettings {
	GObject parent_instance;
	GSettingsPrivate *priv;
};
/**
 * GSettingsBindFlags:
 * @G_SETTINGS_BIND_DEFAULT: Equivalent to %G_SETTINGS_BIND_GET | %G_SETTINGS_BIND_SET.
 * @G_SETTINGS_BIND_GET: Update the object property when the setting changes.
 * @G_SETTINGS_BIND_SET: Update the setting when the object property changes.
 * @G_SETTINGS_BIND_NO_SENSITIVITY: Do not bind the sensitivity property.
 * @G_SETTINGS_BIND_GET_NO_CHANGES: Only update the property initially.
 * @G_SETTINGS_BIND_INVERT_BOOLEAN: Invert boolean values in bindings.
 *
 * Flags controlling GSettings property bindings.
 */
typedef enum {
	G_SETTINGS_BIND_DEFAULT = 0,
	G_SETTINGS_BIND_GET = (1 << 0),
	G_SETTINGS_BIND_SET = (1 << 1),
	G_SETTINGS_BIND_NO_SENSITIVITY = (1 << 2),
	G_SETTINGS_BIND_GET_NO_CHANGES = (1 << 3),
	G_SETTINGS_BIND_INVERT_BOOLEAN = (1 << 4)
} G_GNUC_FLAG_ENUM GSettingsBindFlags;
/**
 * g_settings_bind_flags_get_type:
 *
 * Returns the #GType of #GSettingsBindFlags.
 *
 * Returns: the #GType.
 */
_GLIB_EXTERN GType g_settings_bind_flags_get_type(void);
/**
 * G_SETTINGS_BIND_FLAGS:
 *
 * The #GType identifier for #GSettingsBindFlags.
 */
#define G_TYPE_SETTINGS_BIND_FLAGS (g_settings_bind_flags_get_type())
/**
 * GSettingsBindSetMapping:
 * @value: the property value.
 * @expected_type: the expected variant type.
 * @user_data: (nullable): user data.
 *
 * Maps a GValue to a GVariant for storing in GSettings.
 *
 * Returns: (transfer full) (nullable): a new #GVariant.
 */
typedef GVariant *(*GSettingsBindSetMapping)(const GValue *value,
					     const GVariantType *expected_type,
					     gpointer user_data);
/**
 * GSettingsBindGetMapping:
 * @value: (out caller-allocates): the initialized GValue.
 * @variant: the variant to map.
 * @user_data: (nullable): user data.
 *
 * Maps a GVariant to a GValue.
 *
 * Returns: `TRUE` on success.
 */
typedef gboolean (*GSettingsBindGetMapping)(GValue *value, GVariant *variant,
					    gpointer user_data);
/**
 * GSettingsGetMapping:
 * @value: (nullable): the variant to map.
 * @result: (out): return location for the mapped pointer.
 * @user_data: (nullable): user data.
 *
 * Maps a GVariant to an arbitrary application value.
 *
 * Returns: `TRUE` on success.
 */
typedef gboolean (*GSettingsGetMapping)(GVariant *value, gpointer *result, gpointer user_data);

/**
 * g_settings_get_type:
 *
 * Returns the #GType of #GSettings.
 *
 * Returns: the #GType.
 */
_GLIB_EXTERN GType g_settings_get_type(void);
/**
 * g_settings_list_schemas:
 *
 * Returns the list of non-relocatable schema IDs.
 *
 * Returns: (transfer none) (array zero-terminated=1): schema IDs.
 *
 * Deprecated: 2.40: Use g_settings_schema_source_list_schemas() instead.
 */
_GLIB_EXTERN const gchar *const *g_settings_list_schemas(void);
/**
 * g_settings_list_relocatable_schemas:
 *
 * Returns the list of relocatable schema IDs.
 *
 * Returns: (transfer none) (array zero-terminated=1): schema IDs.
 *
 * Deprecated: 2.40: Use g_settings_schema_source_list_schemas() instead.
 */
_GLIB_EXTERN const gchar *const *g_settings_list_relocatable_schemas(void);
/**
 * g_settings_new:
 * @schema_id: the schema identifier.
 *
 * Creates a new #GSettings object using the default backend.
 *
 * Returns: (transfer full) (nullable): a new #GSettings.
 */
_GLIB_EXTERN GSettings *g_settings_new(const gchar *schema_id);
/**
 * g_settings_new_with_path:
 * @schema_id: the schema identifier.
 * @path: the settings path.
 *
 * Creates a new #GSettings object with an explicit path.
 *
 * Returns: (transfer full) (nullable): a new #GSettings.
 */
_GLIB_EXTERN GSettings *g_settings_new_with_path(const gchar *schema_id, const gchar *path);
/**
 * g_settings_new_with_backend:
 * @schema_id: the schema identifier.
 * @backend: a #GSettingsBackend.
 *
 * Creates a new #GSettings object with an explicit backend.
 *
 * Returns: (transfer full) (nullable): a new #GSettings.
 */
_GLIB_EXTERN GSettings *g_settings_new_with_backend(const gchar *schema_id,
						    GSettingsBackend *backend);
/**
 * g_settings_new_with_backend_and_path:
 * @schema_id: the schema identifier.
 * @backend: a #GSettingsBackend.
 * @path: the settings path.
 *
 * Creates a new #GSettings object with an explicit backend and path.
 *
 * Returns: (transfer full) (nullable): a new #GSettings.
 */
_GLIB_EXTERN GSettings *g_settings_new_with_backend_and_path(const gchar *schema_id,
							     GSettingsBackend *backend,
							     const gchar *path);
/**
 * g_settings_new_full:
 * @schema: a #GSettingsSchema.
 * @backend: (nullable): a #GSettingsBackend.
 * @path: (nullable): the settings path.
 *
 * Creates a new #GSettings object from a schema.
 *
 * Returns: (transfer full) (nullable): a new #GSettings.
 */
_GLIB_EXTERN GSettings *g_settings_new_full(GSettingsSchema *schema,
					    GSettingsBackend *backend, const gchar *path);
/**
 * g_settings_list_children:
 * @settings: a #GSettings.
 *
 * Lists child settings names.
 *
 * Returns: (transfer full) (array zero-terminated=1): child names.
 */
_GLIB_EXTERN gchar **g_settings_list_children(GSettings *settings);
/**
 * g_settings_list_keys:
 * @settings: a #GSettings.
 *
 * Lists keys in @settings.
 *
 * Returns: (transfer full) (array zero-terminated=1): key names.
 *
 * Deprecated: 2.46: Use g_settings_schema_list_keys() instead.
 */
_GLIB_EXTERN gchar **g_settings_list_keys(GSettings *settings);
/**
 * g_settings_get_range:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Returns a (sv) description of the key range.
 *
 * Returns: (transfer full): the range variant.
 *
 * Deprecated: 2.40: Use g_settings_schema_key_get_range() instead.
 */
_GLIB_EXTERN GVariant *g_settings_get_range(GSettings *settings, const gchar *key);
/**
 * g_settings_range_check:
 * @settings: a #GSettings.
 * @key: the key name.
 * @value: the value to check.
 *
 * Checks whether @value is in range for @key.
 *
 * Returns: `TRUE` if valid.
 *
 * Deprecated: 2.40: Use g_settings_schema_key_range_check() instead.
 */
_GLIB_EXTERN gboolean g_settings_range_check(GSettings *settings, const gchar *key,
					     GVariant *value);
/**
 * g_settings_set_value:
 * @settings: a #GSettings.
 * @key: the key name.
 * @value: the new value.
 *
 * Sets @key to @value.
 *
 * Returns: `TRUE` if the value was set.
 */
_GLIB_EXTERN gboolean g_settings_set_value(GSettings *settings, const gchar *key,
					   GVariant *value);
/**
 * g_settings_get_value:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Reads the effective value of @key.
 *
 * Returns: (transfer full): the current value.
 */
_GLIB_EXTERN GVariant *g_settings_get_value(GSettings *settings, const gchar *key);
/**
 * g_settings_get_user_value:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Reads the user value of @key, or %NULL if no user value is set.
 *
 * Returns: (transfer full) (nullable): the user value.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GVariant *g_settings_get_user_value(GSettings *settings, const gchar *key);
/**
 * g_settings_get_default_value:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Reads the schema default value of @key.
 *
 * Returns: (transfer full): the default value.
 *
 * Since: 2.40
 */
_GLIB_EXTERN GVariant *g_settings_get_default_value(GSettings *settings, const gchar *key);
/**
 * g_settings_set:
 * @settings: a #GSettings.
 * @key: the key name.
 * @format: a #GVariant format string.
 * @...: arguments according to @format.
 *
 * Sets @key from a format string.
 *
 * Returns: `TRUE` if the value was set.
 */
_GLIB_EXTERN gboolean g_settings_set(GSettings *settings, const gchar *key,
				     const gchar *format, ...);
/**
 * g_settings_get:
 * @settings: a #GSettings.
 * @key: the key name.
 * @format: a #GVariant format string.
 * @...: arguments according to @format.
 *
 * Reads @key into arguments described by @format.
 */
_GLIB_EXTERN void g_settings_get(GSettings *settings, const gchar *key,
				 const gchar *format, ...);
/**
 * g_settings_reset:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Resets @key to its default value.
 */
_GLIB_EXTERN void g_settings_reset(GSettings *settings, const gchar *key);
/**
 * g_settings_get_int:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Reads a signed 32-bit integer key.
 *
 * Returns: the value.
 */
_GLIB_EXTERN gint g_settings_get_int(GSettings *settings, const gchar *key);
/**
 * g_settings_set_int:
 * @settings: a #GSettings.
 * @key: the key name.
 * @value: the new value.
 *
 * Sets a signed 32-bit integer key.
 *
 * Returns: `TRUE` on success.
 */
_GLIB_EXTERN gboolean g_settings_set_int(GSettings *settings, const gchar *key, gint value);
/**
 * g_settings_get_int64:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Reads a signed 64-bit integer key.
 *
 * Returns: the value.
 */
_GLIB_EXTERN gint64 g_settings_get_int64(GSettings *settings, const gchar *key);
/**
 * g_settings_set_int64:
 * @settings: a #GSettings.
 * @key: the key name.
 * @value: the new value.
 *
 * Sets a signed 64-bit integer key.
 *
 * Returns: `TRUE` on success.
 */
_GLIB_EXTERN gboolean g_settings_set_int64(GSettings *settings, const gchar *key,
					   gint64 value);
/**
 * g_settings_get_uint:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Reads an unsigned 32-bit integer key.
 *
 * Returns: the value.
 */
_GLIB_EXTERN guint g_settings_get_uint(GSettings *settings, const gchar *key);
/**
 * g_settings_set_uint:
 * @settings: a #GSettings.
 * @key: the key name.
 * @value: the new value.
 *
 * Sets an unsigned 32-bit integer key.
 *
 * Returns: `TRUE` on success.
 */
_GLIB_EXTERN gboolean g_settings_set_uint(GSettings *settings, const gchar *key, guint value);
/**
 * g_settings_get_uint64:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Reads an unsigned 64-bit integer key.
 *
 * Returns: the value.
 */
_GLIB_EXTERN guint64 g_settings_get_uint64(GSettings *settings, const gchar *key);
/**
 * g_settings_set_uint64:
 * @settings: a #GSettings.
 * @key: the key name.
 * @value: the new value.
 *
 * Sets an unsigned 64-bit integer key.
 *
 * Returns: `TRUE` on success.
 */
_GLIB_EXTERN gboolean g_settings_set_uint64(GSettings *settings, const gchar *key,
					    guint64 value);
/**
 * g_settings_get_string:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Reads a string key.
 *
 * Returns: (transfer full) (nullable): the string.
 */
_GLIB_EXTERN gchar *g_settings_get_string(GSettings *settings, const gchar *key);
/**
 * g_settings_set_string:
 * @settings: a #GSettings.
 * @key: the key name.
 * @value: the new string.
 *
 * Sets a string key.
 *
 * Returns: `TRUE` on success.
 */
_GLIB_EXTERN gboolean g_settings_set_string(GSettings *settings, const gchar *key,
					    const gchar *value);
/**
 * g_settings_get_boolean:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Reads a boolean key.
 *
 * Returns: the value.
 */
_GLIB_EXTERN gboolean g_settings_get_boolean(GSettings *settings, const gchar *key);
/**
 * g_settings_set_boolean:
 * @settings: a #GSettings.
 * @key: the key name.
 * @value: the new value.
 *
 * Sets a boolean key.
 *
 * Returns: `TRUE` on success.
 */
_GLIB_EXTERN gboolean g_settings_set_boolean(GSettings *settings, const gchar *key,
					     gboolean value);
/**
 * g_settings_get_double:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Reads a double key.
 *
 * Returns: the value.
 */
_GLIB_EXTERN gdouble g_settings_get_double(GSettings *settings, const gchar *key);
/**
 * g_settings_set_double:
 * @settings: a #GSettings.
 * @key: the key name.
 * @value: the new value.
 *
 * Sets a double key.
 *
 * Returns: `TRUE` on success.
 */
_GLIB_EXTERN gboolean g_settings_set_double(GSettings *settings, const gchar *key,
					    gdouble value);
/**
 * g_settings_get_strv:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Reads a string array key.
 *
 * Returns: (transfer full) (array zero-terminated=1): a newly allocated string array.
 */
_GLIB_EXTERN gchar **g_settings_get_strv(GSettings *settings, const gchar *key);
/**
 * g_settings_set_strv:
 * @settings: a #GSettings.
 * @key: the key name.
 * @value: (nullable): the new string array.
 *
 * Sets a string array key.
 *
 * Returns: `TRUE` on success.
 */
_GLIB_EXTERN gboolean g_settings_set_strv(GSettings *settings, const gchar *key,
					  const gchar *const *value);
/**
 * g_settings_get_enum:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Reads an enum key as its numeric enum value.
 *
 * Returns: the enum value.
 */
_GLIB_EXTERN gint g_settings_get_enum(GSettings *settings, const gchar *key);
/**
 * g_settings_set_enum:
 * @settings: a #GSettings.
 * @key: the key name.
 * @value: the enum value.
 *
 * Sets an enum key from its numeric enum value.
 *
 * Returns: `TRUE` on success.
 */
_GLIB_EXTERN gboolean g_settings_set_enum(GSettings *settings, const gchar *key, gint value);
/**
 * g_settings_get_flags:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Reads a flags key as a numeric bitmask.
 *
 * Returns: the flags value.
 */
_GLIB_EXTERN guint g_settings_get_flags(GSettings *settings, const gchar *key);
/**
 * g_settings_set_flags:
 * @settings: a #GSettings.
 * @key: the key name.
 * @value: the flags bitmask.
 *
 * Sets a flags key from a numeric bitmask.
 *
 * Returns: `TRUE` on success.
 */
_GLIB_EXTERN gboolean g_settings_set_flags(GSettings *settings, const gchar *key, guint value);
/**
 * g_settings_get_child:
 * @settings: a #GSettings.
 * @name: the child schema name.
 *
 * Creates a child settings object.
 *
 * Returns: (transfer full) (nullable): a new #GSettings for the child.
 */
_GLIB_EXTERN GSettings *g_settings_get_child(GSettings *settings, const gchar *name);
/**
 * g_settings_is_writable:
 * @settings: a #GSettings.
 * @name: the key name.
 *
 * Checks whether @name is writable.
 *
 * Returns: `TRUE` if writable.
 */
_GLIB_EXTERN gboolean g_settings_is_writable(GSettings *settings, const gchar *name);
/**
 * g_settings_delay:
 * @settings: a #GSettings.
 *
 * Delays writing changes until g_settings_apply() is called.
 */
_GLIB_EXTERN void g_settings_delay(GSettings *settings);
/**
 * g_settings_apply:
 * @settings: a #GSettings.
 *
 * Applies delayed changes.
 */
_GLIB_EXTERN void g_settings_apply(GSettings *settings);
/**
 * g_settings_revert:
 * @settings: a #GSettings.
 *
 * Reverts unapplied changes.
 */
_GLIB_EXTERN void g_settings_revert(GSettings *settings);
/**
 * g_settings_get_has_unapplied:
 * @settings: a #GSettings.
 *
 * Checks whether there are unapplied changes.
 *
 * Returns: `TRUE` if changes are pending.
 */
_GLIB_EXTERN gboolean g_settings_get_has_unapplied(GSettings *settings);
/**
 * g_settings_sync:
 *
 * Synchronizes all pending settings writes.
 */
_GLIB_EXTERN void g_settings_sync(void);
/**
 * g_settings_bind:
 * @settings: a #GSettings.
 * @key: the key name.
 * @object: the target #GObject.
 * @property: the target property name.
 * @flags: a set of #GSettingsBindFlags.
 *
 * Binds a settings key to an object property.
 */
_GLIB_EXTERN void g_settings_bind(GSettings *settings, const gchar *key,
				  gpointer object, const gchar *property,
				  GSettingsBindFlags flags);
/**
 * g_settings_bind_with_mapping:
 * @settings: a #GSettings.
 * @key: the key name.
 * @object: the target #GObject.
 * @property: the target property name.
 * @flags: a set of #GSettingsBindFlags.
 * @get_mapping: (nullable): mapping from settings to property.
 * @set_mapping: (nullable): mapping from property to settings.
 * @user_data: (nullable): user data for mappings.
 * @destroy: (nullable): destroy notify for @user_data.
 *
 * Binds a settings key to an object property with custom mappings.
 */
_GLIB_EXTERN void g_settings_bind_with_mapping(GSettings *settings, const gchar *key,
					       gpointer object, const gchar *property,
					       GSettingsBindFlags flags,
					       GSettingsBindGetMapping get_mapping,
					       GSettingsBindSetMapping set_mapping,
					       gpointer user_data, GDestroyNotify destroy);
/**
 * g_settings_bind_writable:
 * @settings: a #GSettings.
 * @key: the key name.
 * @object: the target #GObject.
 * @property: the boolean property name.
 * @inverted: whether to invert the value.
 *
 * Binds the writability of @key to a boolean property.
 */
_GLIB_EXTERN void g_settings_bind_writable(GSettings *settings, const gchar *key,
					   gpointer object, const gchar *property,
					   gboolean inverted);
/**
 * g_settings_unbind:
 * @object: the target #GObject.
 * @property: the property name.
 *
 * Removes bindings for @object and @property.
 */
_GLIB_EXTERN void g_settings_unbind(gpointer object, const gchar *property);
/**
 * g_settings_create_action:
 * @settings: a #GSettings.
 * @key: the key name.
 *
 * Creates a #GAction for a settings key.
 *
 * Returns: (transfer full) (nullable): a new #GAction.
 */
_GLIB_EXTERN GAction *g_settings_create_action(GSettings *settings, const gchar *key);
/**
 * g_settings_get_mapped:
 * @settings: a #GSettings.
 * @key: the key name.
 * @mapping: the mapping function.
 * @user_data: (nullable): user data.
 *
 * Gets a mapped value for @key.
 *
 * Returns: (transfer full) (nullable): the mapped value.
 */
_GLIB_EXTERN gpointer g_settings_get_mapped(GSettings *settings, const gchar *key,
					    GSettingsGetMapping mapping, gpointer user_data);

/* ================================================================== */
/**
 * SECTION:gio-monitor
 * @title: GFileMonitor
 * @short_description: Inotify-based file and directory monitoring
 *
 * GFileMonitor watches a local file or directory using Linux inotify and
 * emits ::changed events on the thread-default main context. Directory
 * monitors report child file events; file monitors report events for the
 * monitored path by watching its parent directory. Cancellation is
 * thread-safe and releases the inotify descriptor and source.
 */
/* --- GFileMonitor --- */
/**
 * GFileMonitorFlags:
 * @G_FILE_MONITOR_NONE: No flags set.
 * @G_FILE_MONITOR_WATCH_MOUNTS: Watch for mount events.
 * @G_FILE_MONITOR_SEND_MOVED: Send MOVED events for paired renames.
 * @G_FILE_MONITOR_WATCH_HARD_LINKS: Watch for hard link changes.
 * @G_FILE_MONITOR_WATCH_MOVES: Send RENAMED, MOVED_IN and MOVED_OUT events.
 *
 * Flags passed to g_file_monitor() and friends.
 */
typedef enum {
	G_FILE_MONITOR_NONE = 0,
	G_FILE_MONITOR_WATCH_MOUNTS = (1 << 0),
	G_FILE_MONITOR_SEND_MOVED = (1 << 1),
	G_FILE_MONITOR_WATCH_HARD_LINKS = (1 << 2),
	G_FILE_MONITOR_WATCH_MOVES = (1 << 3)
} G_GNUC_FLAG_ENUM GFileMonitorFlags;
/**
 * GFileMonitorEvent:
 * @G_FILE_MONITOR_EVENT_CHANGED: A file changed.
 * @G_FILE_MONITOR_EVENT_CHANGES_DONE_HINT: A hint that changes are done.
 * @G_FILE_MONITOR_EVENT_DELETED: A file was deleted.
 * @G_FILE_MONITOR_EVENT_CREATED: A file was created.
 * @G_FILE_MONITOR_EVENT_ATTRIBUTE_CHANGED: A file attribute changed.
 * @G_FILE_MONITOR_EVENT_PRE_UNMOUNT: The location will soon be unmounted.
 * @G_FILE_MONITOR_EVENT_UNMOUNTED: The location was unmounted.
 * @G_FILE_MONITOR_EVENT_MOVED: A file was moved.
 * @G_FILE_MONITOR_EVENT_RENAMED: A file was renamed within the directory.
 * @G_FILE_MONITOR_EVENT_MOVED_IN: A file was moved into the directory.
 * @G_FILE_MONITOR_EVENT_MOVED_OUT: A file was moved out of the directory.
 *
 * Event types emitted by #GFileMonitor.
 */
typedef enum {
	G_FILE_MONITOR_EVENT_CHANGED,
	G_FILE_MONITOR_EVENT_CHANGES_DONE_HINT,
	G_FILE_MONITOR_EVENT_DELETED,
	G_FILE_MONITOR_EVENT_CREATED,
	G_FILE_MONITOR_EVENT_ATTRIBUTE_CHANGED,
	G_FILE_MONITOR_EVENT_PRE_UNMOUNT,
	G_FILE_MONITOR_EVENT_UNMOUNTED,
	G_FILE_MONITOR_EVENT_MOVED,
	G_FILE_MONITOR_EVENT_RENAMED,
	G_FILE_MONITOR_EVENT_MOVED_IN,
	G_FILE_MONITOR_EVENT_MOVED_OUT
} GFileMonitorEvent;
/**
 * G_TYPE_FILE_MONITOR_FLAGS:
 *
 * The #GType identifier for #GFileMonitorFlags.
 */
#define G_TYPE_FILE_MONITOR_FLAGS (g_file_monitor_flags_get_type())
/**
 * G_TYPE_FILE_MONITOR_EVENT:
 *
 * The #GType identifier for #GFileMonitorEvent.
 */
#define G_TYPE_FILE_MONITOR_EVENT (g_file_monitor_event_get_type())
/**
 * g_file_monitor_flags_get_type:
 *
 * Returns the #GType of #GFileMonitorFlags.
 *
 * Returns: the #GType.
 */
_GLIB_EXTERN GType g_file_monitor_flags_get_type(void);
/**
 * g_file_monitor_event_get_type:
 *
 * Returns the #GType of #GFileMonitorEvent.
 *
 * Returns: the #GType.
 */
_GLIB_EXTERN GType g_file_monitor_event_get_type(void);
/**
 * GFileMonitor:
 *
 * A monitor for changes to a file or directory.
 */
typedef struct _GFileMonitor GFileMonitor;
/**
 * GFileMonitorClass:
 *
 * The class structure for #GFileMonitor.
 */
typedef struct _GFileMonitorClass GFileMonitorClass;
/**
 * GFileMonitorPrivate:
 *
 * Private data for #GFileMonitor.
 */
typedef struct _GFileMonitorPrivate GFileMonitorPrivate;
/**
 * G_TYPE_FILE_MONITOR:
 *
 * The #GType identifier for #GFileMonitor.
 */
#define G_TYPE_FILE_MONITOR (g_file_monitor_get_type())
/**
 * G_FILE_MONITOR:
 * @o: the object pointer.
 *
 * Casts @o to #GFileMonitor.
 */
#define G_FILE_MONITOR(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_FILE_MONITOR, GFileMonitor))
/**
 * G_IS_FILE_MONITOR:
 * @o: the object pointer.
 *
 * Checks whether @o is a #GFileMonitor.
 */
#define G_IS_FILE_MONITOR(o) G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_FILE_MONITOR)
/**
 * G_FILE_MONITOR_CLASS:
 * @k: the class pointer.
 *
 * Casts @k to #GFileMonitorClass.
 */
#define G_FILE_MONITOR_CLASS(k) (G_TYPE_CHECK_CLASS_CAST((k), G_TYPE_FILE_MONITOR, GFileMonitorClass))
/**
 * G_IS_FILE_MONITOR_CLASS:
 * @k: the class pointer.
 *
 * Checks whether @k is a #GFileMonitorClass.
 */
#define G_IS_FILE_MONITOR_CLASS(k) G_TYPE_CHECK_CLASS_TYPE((k), G_TYPE_FILE_MONITOR)
/**
 * G_FILE_MONITOR_GET_CLASS:
 * @o: the object pointer.
 *
 * Returns the class of @o.
 */
#define G_FILE_MONITOR_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS((o), G_TYPE_FILE_MONITOR, GFileMonitorClass))
/**
 * GFileMonitorClass:
 */
struct _GFileMonitorClass {
	GObjectClass parent_class;
	void (*changed)(GFileMonitor *monitor, GFile *file, GFile *other_file,
			GFileMonitorEvent event_type);
	gboolean (*cancel)(GFileMonitor *monitor);
	void (*_g_reserved1)(void);
	void (*_g_reserved2)(void);
	void (*_g_reserved3)(void);
	void (*_g_reserved4)(void);
	void (*_g_reserved5)(void);
};
/**
 * GFileMonitor:
 */
struct _GFileMonitor {
	GObject parent_instance;
	GFileMonitorPrivate *priv;
};
/**
 * g_file_monitor_get_type:
 *
 * Returns the #GType of #GFileMonitor.
 *
 * Returns: the #GType.
 */
_GLIB_EXTERN GType g_file_monitor_get_type(void);
/**
 * g_file_monitor_file:
 * @file: a #GFile.
 * @flags: a set of #GFileMonitorFlags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates a monitor for a file.
 *
 * Returns: (transfer full) (nullable): a new #GFileMonitor.
 */
_GLIB_EXTERN GFileMonitor *g_file_monitor_file(GFile *file, GFileMonitorFlags flags,
					       GCancellable *cancellable, GError **error);
/**
 * g_file_monitor_directory:
 * @file: a #GFile.
 * @flags: a set of #GFileMonitorFlags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates a monitor for a directory.
 *
 * Returns: (transfer full) (nullable): a new #GFileMonitor.
 */
_GLIB_EXTERN GFileMonitor *g_file_monitor_directory(GFile *file, GFileMonitorFlags flags,
						    GCancellable *cancellable, GError **error);
/**
 * g_file_monitor:
 * @file: a #GFile.
 * @flags: a set of #GFileMonitorFlags.
 * @cancellable: (nullable): a #GCancellable, or %NULL.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates a monitor for a file or directory.
 *
 * Returns: (transfer full) (nullable): a new #GFileMonitor.
 */
_GLIB_EXTERN GFileMonitor *g_file_monitor(GFile *file, GFileMonitorFlags flags,
					  GCancellable *cancellable, GError **error);
/**
 * g_file_monitor_cancel:
 * @monitor: a #GFileMonitor.
 *
 * Cancels @monitor.
 *
 * Returns: `TRUE` if the monitor was cancelled.
 */
_GLIB_EXTERN gboolean g_file_monitor_cancel(GFileMonitor *monitor);
/**
 * g_file_monitor_is_cancelled:
 * @monitor: a #GFileMonitor.
 *
 * Checks whether @monitor has been cancelled.
 *
 * Returns: `TRUE` if cancelled.
 */
_GLIB_EXTERN gboolean g_file_monitor_is_cancelled(GFileMonitor *monitor);
/**
 * g_file_monitor_set_rate_limit:
 * @monitor: a #GFileMonitor.
 * @limit_msecs: the rate limit in milliseconds.
 *
 * Sets the minimum time between events.
 */
_GLIB_EXTERN void g_file_monitor_set_rate_limit(GFileMonitor *monitor, gint limit_msecs);
/**
 * g_file_monitor_emit_event:
 * @monitor: a #GFileMonitor.
 * @child: the changed file.
 * @other_file: (nullable): the other file for moved events.
 * @event_type: the #GFileMonitorEvent.
 *
 * Emits the ::changed signal on @monitor.
 */
_GLIB_EXTERN void g_file_monitor_emit_event(GFileMonitor *monitor, GFile *child,
					    GFile *other_file,
					    GFileMonitorEvent event_type);

/* ================================================================== */
/**
 * SECTION:gio-resource
 * @title: GResource
 * @short_description: Compiled resources
 *
 * GResource provides access to binary resource bundles compiled by
 * glib-compile-resources. Bundles are read from a GVDB hash table embedded in
 * the resource data; both uncompressed and zlib-compressed entries are
 * supported. Resources may be registered in a process-global namespace or
 * accessed directly, and static resources generated with
 * glib-compile-resources --generate-source are initialized lazily.
 */
/* --- GResource --- */
/**
 * GResourceError:
 * @G_RESOURCE_ERROR_NOT_FOUND: no file was found at the requested path.
 * @G_RESOURCE_ERROR_INTERNAL: unknown or invalid resource data error.
 *
 * An error code used with %G_RESOURCE_ERROR in a #GError returned from a
 * #GResource routine.
 */
typedef enum {
	G_RESOURCE_ERROR_NOT_FOUND,
	G_RESOURCE_ERROR_INTERNAL
} GResourceError;

/**
 * GResourceFlags:
 * @G_RESOURCE_FLAGS_NONE: No flags set.
 * @G_RESOURCE_FLAGS_COMPRESSED: The file is compressed.
 *
 * GResourceFlags give information about a particular file inside a resource
 * bundle.
 */
typedef enum {
	G_RESOURCE_FLAGS_NONE = 0,
	G_RESOURCE_FLAGS_COMPRESSED = (1 << 0)
} G_GNUC_FLAG_ENUM GResourceFlags;

/**
 * GResourceLookupFlags:
 * @G_RESOURCE_LOOKUP_FLAGS_NONE: No flags set.
 *
 * GResourceLookupFlags determine how resource path lookups are handled.
 */
typedef enum {
	G_RESOURCE_LOOKUP_FLAGS_NONE = 0
} G_GNUC_FLAG_ENUM GResourceLookupFlags;

/**
 * G_TYPE_RESOURCE:
 *
 * The #GType for #GResource.
 */
#define G_TYPE_RESOURCE (g_resource_get_type())
/**
 * G_RESOURCE_ERROR:
 *
 * Error domain for #GResource. Errors in this domain will be from the
 * #GResourceError enumeration.
 */
#define G_RESOURCE_ERROR (g_resource_error_quark())

/**
 * GResource:
 *
 * A reference-counted compiled resource bundle.
 */
typedef struct _GResource GResource;

/**
 * GStaticResource:
 * @data: (nullable): pointer to static resource data.
 * @data_len: length of @data in bytes.
 * @resource: (nullable): cached #GResource instance.
 * @next: (nullable): next static resource in the lazy registration list.
 * @padding: reserved for future expansion.
 *
 * A statically allocated resource descriptor as generated by
 * glib-compile-resources --generate-source.
 */
typedef struct _GStaticResource GStaticResource;

struct _GStaticResource {
	/*< private >*/
	const guint8 *data;
	gsize data_len;
	GResource *resource;
	GStaticResource *next;
	gpointer padding;
};

/**
 * g_resource_error_quark:
 *
 * Gets the #GResource error quark.
 *
 * Returns: the #GQuark for the resource error domain.
 */
_GLIB_EXTERN GQuark g_resource_error_quark(void);
/**
 * g_resource_get_type:
 *
 * Returns the #GType of #GResource.
 *
 * Returns: the #GType.
 */
_GLIB_EXTERN GType g_resource_get_type(void);
/**
 * g_resource_new_from_data:
 * @data: a #GBytes containing a compiled resource bundle.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Creates a #GResource from a reference to the binary resource bundle.
 *
 * Returns: (transfer full nullable): a new #GResource, or %NULL on error.
 */
_GLIB_EXTERN GResource *g_resource_new_from_data(GBytes *data, GError **error);
/**
 * g_resource_ref:
 * @resource: a #GResource.
 *
 * Atomically increments the reference count of @resource.
 *
 * Returns: (transfer full): @resource.
 */
_GLIB_EXTERN GResource *g_resource_ref(GResource *resource);
/**
 * g_resource_unref:
 * @resource: a #GResource.
 *
 * Atomically decrements the reference count of @resource and frees it when
 * the count reaches zero.
 */
_GLIB_EXTERN void g_resource_unref(GResource *resource);
/**
 * g_resource_load:
 * @filename: (type filename): path of a compiled resource bundle.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Loads a binary resource bundle from a file.
 *
 * Returns: (transfer full nullable): a new #GResource, or %NULL on error.
 */
_GLIB_EXTERN GResource *g_resource_load(const gchar *filename, GError **error);
/**
 * g_resource_open_stream:
 * @resource: a #GResource.
 * @path: a path name inside the resource.
 * @lookup_flags: a #GResourceLookupFlags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Opens a stream for reading the file at @path in @resource.
 *
 * Returns: (transfer full nullable): a #GInputStream, or %NULL on error.
 */
_GLIB_EXTERN GInputStream *g_resource_open_stream(GResource *resource, const char *path,
						  GResourceLookupFlags lookup_flags,
						  GError **error);
/**
 * g_resource_lookup_data:
 * @resource: a #GResource.
 * @path: a path name inside the resource.
 * @lookup_flags: a #GResourceLookupFlags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Looks up data at @path in @resource and returns it as #GBytes.
 *
 * Returns: (transfer full nullable): a #GBytes, or %NULL on error.
 */
_GLIB_EXTERN GBytes *g_resource_lookup_data(GResource *resource, const char *path,
					    GResourceLookupFlags lookup_flags,
					    GError **error);
/**
 * g_resource_enumerate_children:
 * @resource: a #GResource.
 * @path: a path name inside the resource.
 * @lookup_flags: a #GResourceLookupFlags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns all names of children at @path in @resource. Directory names have
 * a trailing slash.
 *
 * Returns: (transfer full) (array zero-terminated=1) (nullable): a newly
 * allocated string array, or %NULL on error.
 */
_GLIB_EXTERN char **g_resource_enumerate_children(GResource *resource, const char *path,
						  GResourceLookupFlags lookup_flags,
						  GError **error);
/**
 * g_resource_get_info:
 * @resource: a #GResource.
 * @path: a path name inside the resource.
 * @lookup_flags: a #GResourceLookupFlags.
 * @size: (out) (optional): return location for the uncompressed size.
 * @flags: (out) (optional): return location for the #GResourceFlags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Looks up information about the file at @path in @resource.
 *
 * Returns: %TRUE if the file was found, %FALSE otherwise.
 */
_GLIB_EXTERN gboolean g_resource_get_info(GResource *resource, const char *path,
					  GResourceLookupFlags lookup_flags,
					  gsize *size, guint32 *flags, GError **error);
/**
 * g_resource_has_children:
 * @resource: a #GResource.
 * @path: a path name inside the resource.
 *
 * Returns whether @path in @resource has children.
 *
 * Returns: %TRUE if @path has children.
 */
_GLIB_EXTERN gboolean g_resource_has_children(GResource *resource, const char *path);

/**
 * g_resources_register:
 * @resource: a #GResource.
 *
 * Registers @resource in the process-global resource namespace.
 */
_GLIB_EXTERN void g_resources_register(GResource *resource);
/**
 * g_resources_unregister:
 * @resource: a #GResource.
 *
 * Unregisters @resource from the process-global resource namespace.
 */
_GLIB_EXTERN void g_resources_unregister(GResource *resource);
/**
 * g_resources_open_stream:
 * @path: a path name inside the resource.
 * @lookup_flags: a #GResourceLookupFlags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Opens a stream for a file in the globally registered resources.
 *
 * Returns: (transfer full nullable): a #GInputStream, or %NULL on error.
 */
_GLIB_EXTERN GInputStream *g_resources_open_stream(const char *path,
						   GResourceLookupFlags lookup_flags,
						   GError **error);
/**
 * g_resources_lookup_data:
 * @path: a path name inside the resource.
 * @lookup_flags: a #GResourceLookupFlags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Looks up data in the globally registered resources.
 *
 * Returns: (transfer full nullable): a #GBytes, or %NULL on error.
 */
_GLIB_EXTERN GBytes *g_resources_lookup_data(const char *path,
					     GResourceLookupFlags lookup_flags,
					     GError **error);
/**
 * g_resources_enumerate_children:
 * @path: a path name inside the resource.
 * @lookup_flags: a #GResourceLookupFlags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Returns all names of children at @path in the globally registered
 * resources.
 *
 * Returns: (transfer full) (array zero-terminated=1) (nullable): a newly
 * allocated string array, or %NULL on error.
 */
_GLIB_EXTERN char **g_resources_enumerate_children(const char *path,
						   GResourceLookupFlags lookup_flags,
						   GError **error);
/**
 * g_resources_has_children:
 * @path: a path name inside the resource.
 *
 * Returns whether @path in the globally registered resources has children.
 *
 * Returns: %TRUE if @path has children.
 */
_GLIB_EXTERN gboolean g_resources_has_children(const char *path);
/**
 * g_resources_get_info:
 * @path: a path name inside the resource.
 * @lookup_flags: a #GResourceLookupFlags.
 * @size: (out) (optional): return location for the uncompressed size.
 * @flags: (out) (optional): return location for the #GResourceFlags.
 * @error: (out) (nullable): return location for a #GError, or %NULL.
 *
 * Looks up information in the globally registered resources.
 *
 * Returns: %TRUE if the file was found, %FALSE otherwise.
 */
_GLIB_EXTERN gboolean g_resources_get_info(const char *path,
					   GResourceLookupFlags lookup_flags,
					   gsize *size, guint32 *flags, GError **error);

/**
 * g_static_resource_init:
 * @static_resource: a #GStaticResource.
 *
 * Registers a static resource for lazy initialization. This is used by code
 * generated by glib-compile-resources.
 */
_GLIB_EXTERN void g_static_resource_init(GStaticResource *static_resource);
/**
 * g_static_resource_fini:
 * @static_resource: a #GStaticResource.
 *
 * Finalizes and unregisters a static resource.
 */
_GLIB_EXTERN void g_static_resource_fini(GStaticResource *static_resource);
/**
 * g_static_resource_get_resource:
 * @static_resource: a #GStaticResource.
 *
 * Gets the #GResource initialized for @static_resource.
 *
 * Returns: (transfer none nullable): the #GResource, or %NULL.
 */
_GLIB_EXTERN GResource *g_static_resource_get_resource(GStaticResource *static_resource);

/* --- GIOExtensionPoint / GIOExtension (GIO module extension registry) --- */
/**
 * g_io_extension_point_lookup:
 * @name: the extension point name
 *
 * Looks up a registered extension point.
 *
 * Returns: (transfer none) (nullable): the #GIOExtensionPoint
 */
_GLIB_EXTERN GIOExtensionPoint *g_io_extension_point_lookup(const char *name);
/**
 * g_io_extension_point_register:
 * @name: the extension point name
 *
 * Registers an extension point if it does not exist yet.
 *
 * Returns: (transfer none): the #GIOExtensionPoint
 */
_GLIB_EXTERN GIOExtensionPoint *g_io_extension_point_register(const char *name);
/**
 * g_io_extension_point_implement:
 * @extension_point_name: the extension point name
 * @type: the extension type
 * @extension_name: the extension name
 * @priority: the extension priority
 *
 * Implements an extension on a registered extension point.
 *
 * Returns: (transfer none) (nullable): the #GIOExtension
 */
_GLIB_EXTERN GIOExtension *g_io_extension_point_implement(const char *extension_point_name,
							  GType type, const char *extension_name,
							  int priority);
_GLIB_EXTERN GType g_io_extension_get_type(GIOExtension *extension);
_GLIB_EXTERN const char *g_io_extension_get_name(GIOExtension *extension);

/* --- GThemedIcon --- */
#define G_TYPE_THEMED_ICON (g_themed_icon_get_type())
#define G_THEMED_ICON(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_THEMED_ICON, GThemedIcon))
#define G_IS_THEMED_ICON(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_THEMED_ICON))
/**
 * GThemedIcon:
 *
 * An icon identified by a themed icon name.
 */
struct _GThemedIcon {
	GObject parent_instance;
	char **names;
};
struct _GThemedIconClass {
	GObjectClass parent_class;
};
_GLIB_EXTERN GType g_themed_icon_get_type(void);
_GLIB_EXTERN GIcon *g_themed_icon_new(const char *iconname);
_GLIB_EXTERN GIcon *g_themed_icon_new_with_default_fallbacks(const char *iconname);
_GLIB_EXTERN GIcon *g_themed_icon_new_from_names(char **iconnames, int len);
_GLIB_EXTERN void g_themed_icon_prepend_name(GThemedIcon *icon, const char *iconname);
_GLIB_EXTERN void g_themed_icon_append_name(GThemedIcon *icon, const char *iconname);
_GLIB_EXTERN const char *const *g_themed_icon_get_names(GThemedIcon *icon);

/* --- Minimal D-Bus proxy compatibility surface (no bus backend in DTK) --- */
/**
 * GBusType:
 * @G_BUS_TYPE_STARTER: starter bus
 * @G_BUS_TYPE_NONE: no bus
 * @G_BUS_TYPE_SYSTEM: system bus
 * @G_BUS_TYPE_SESSION: session bus
 */
typedef enum {
	G_BUS_TYPE_STARTER = -1,
	G_BUS_TYPE_NONE = 0,
	G_BUS_TYPE_SYSTEM = 1,
	G_BUS_TYPE_SESSION = 2
} GBusType;

/**
 * GDBusProxyFlags:
 * @G_DBUS_PROXY_FLAGS_NONE: no flags
 * @G_DBUS_PROXY_FLAGS_DO_NOT_LOAD_PROPERTIES: do not load properties
 * @G_DBUS_PROXY_FLAGS_DO_NOT_CONNECT_SIGNALS: do not connect signals
 * @G_DBUS_PROXY_FLAGS_DO_NOT_AUTO_START: do not auto-start
 * @G_DBUS_PROXY_FLAGS_GET_INVALIDATED_PROPERTIES: get invalidated properties
 * @G_DBUS_PROXY_FLAGS_DO_NOT_AUTO_START_AT_CONSTRUCTION: do not auto-start at construction
 * @G_DBUS_PROXY_FLAGS_NO_MATCH_RULE: do not add a match rule
 */
typedef enum {
	G_DBUS_PROXY_FLAGS_NONE = 0,
	G_DBUS_PROXY_FLAGS_DO_NOT_LOAD_PROPERTIES = 1 << 0,
	G_DBUS_PROXY_FLAGS_DO_NOT_CONNECT_SIGNALS = 1 << 1,
	G_DBUS_PROXY_FLAGS_DO_NOT_AUTO_START = 1 << 2,
	G_DBUS_PROXY_FLAGS_GET_INVALIDATED_PROPERTIES = 1 << 3,
	G_DBUS_PROXY_FLAGS_DO_NOT_AUTO_START_AT_CONSTRUCTION = 1 << 4,
	G_DBUS_PROXY_FLAGS_NO_MATCH_RULE = 1 << 5
} GDBusProxyFlags;

/**
 * GDBusCallFlags:
 * @G_DBUS_CALL_FLAGS_NONE: no flags
 * @G_DBUS_CALL_FLAGS_NO_AUTO_START: do not auto-start
 * @G_DBUS_CALL_FLAGS_ALLOW_INTERACTIVE_AUTHORIZATION: allow interactive authorization
 */
typedef enum {
	G_DBUS_CALL_FLAGS_NONE = 0,
	G_DBUS_CALL_FLAGS_NO_AUTO_START = 1 << 0,
	G_DBUS_CALL_FLAGS_ALLOW_INTERACTIVE_AUTHORIZATION = 1 << 1
} GDBusCallFlags;

/**
 * GDBusError:
 * @G_DBUS_ERROR_FAILED: generic error
 * @G_DBUS_ERROR_SERVICE_UNKNOWN: service unknown
 * @G_DBUS_ERROR_UNKNOWN_METHOD: unknown method
 * @G_DBUS_ERROR_UNKNOWN_OBJECT: unknown object
 */
typedef enum {
	G_DBUS_ERROR_FAILED = 0,
	G_DBUS_ERROR_NO_MEMORY,
	G_DBUS_ERROR_SERVICE_UNKNOWN,
	G_DBUS_ERROR_NAME_HAS_NO_OWNER,
	G_DBUS_ERROR_NO_REPLY,
	G_DBUS_ERROR_IO_ERROR,
	G_DBUS_ERROR_BAD_ADDRESS,
	G_DBUS_ERROR_NOT_SUPPORTED,
	G_DBUS_ERROR_LIMITS_EXCEEDED,
	G_DBUS_ERROR_ACCESS_DENIED,
	G_DBUS_ERROR_AUTH_FAILED,
	G_DBUS_ERROR_NO_SERVER,
	G_DBUS_ERROR_TIMEOUT,
	G_DBUS_ERROR_NO_NETWORK,
	G_DBUS_ERROR_ADDRESS_IN_USE,
	G_DBUS_ERROR_DISCONNECTED,
	G_DBUS_ERROR_INVALID_ARGS,
	G_DBUS_ERROR_FILE_NOT_FOUND,
	G_DBUS_ERROR_FILE_EXISTS,
	G_DBUS_ERROR_UNKNOWN_METHOD,
	G_DBUS_ERROR_TIMED_OUT,
	G_DBUS_ERROR_MATCH_RULE_NOT_FOUND,
	G_DBUS_ERROR_MATCH_RULE_INVALID,
	G_DBUS_ERROR_SPAWN_EXEC_FAILED,
	G_DBUS_ERROR_UNKNOWN_OBJECT
} GDBusError;

#define G_DBUS_ERROR (g_dbus_error_quark())
_GLIB_EXTERN GQuark g_dbus_error_quark(void);
_GLIB_EXTERN gboolean g_dbus_error_is_remote_error(const GError *error);
_GLIB_EXTERN char *g_dbus_error_get_remote_error(const GError *error);

struct _GDBusProxy {
	GObject parent_instance;
};
struct _GDBusProxyClass {
	GObjectClass parent_class;
};
#define G_TYPE_DBUS_PROXY (g_dbus_proxy_get_type())
#define G_DBUS_PROXY(o) (G_TYPE_CHECK_INSTANCE_CAST((o), G_TYPE_DBUS_PROXY, GDBusProxy))
#define G_IS_DBUS_PROXY(o) (G_TYPE_CHECK_INSTANCE_TYPE((o), G_TYPE_DBUS_PROXY))
_GLIB_EXTERN GType g_dbus_proxy_get_type(void);
_GLIB_EXTERN GDBusProxy *g_dbus_proxy_new_for_bus_sync(GBusType bus_type, GDBusProxyFlags flags,
						       void *info, const char *name,
						       const char *object_path,
						       const char *interface_name,
						       void *cancellable, GError **error);
_GLIB_EXTERN GVariant *g_dbus_proxy_call_sync(GDBusProxy *proxy, const char *method_name,
					      GVariant *parameters, GDBusCallFlags flags,
					      int timeout_msec, void *cancellable,
					      GError **error);

/* Autoptr support for GIO object types. */
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GCancellable, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GFile, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GFileInfo, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GFileEnumerator, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GInputStream, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GOutputStream, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GApplication, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GApplicationCommandLine, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSimpleAction, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSimpleActionGroup, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GMenu, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GMenuItem, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GMenuModel, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GListModel, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GListStore, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GFileIcon, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GThemedIcon, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GDBusProxy, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSocket, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSocketAddress, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GInetAddress, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GInetSocketAddress, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GUnixSocketAddress, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSocketClient, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSocketConnection, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSocketListener, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GMemoryInputStream, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GMemoryOutputStream, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSettings, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSettingsBackend, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSettingsSchemaSource, g_settings_schema_source_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSettingsSchema, g_settings_schema_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSettingsSchemaKey, g_settings_schema_key_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GFileMonitor, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSubprocess, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GSubprocessLauncher, g_object_unref)
G_DEFINE_AUTOPTR_CLEANUP_FUNC(GResource, g_resource_unref)

G_END_DECLS

#include <gio-extra.h>

#endif /* __DTK_GIO_H__ */
