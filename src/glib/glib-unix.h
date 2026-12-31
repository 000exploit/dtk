/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* DTK GLib Unix helper compatibility header. */
#ifndef __G_UNIX_H__
#define __G_UNIX_H__
#include <glib.h>
G_BEGIN_DECLS
typedef gboolean (*GUnixFDSourceFunc)(gint fd, GIOCondition condition, gpointer user_data);
G_END_DECLS
#endif
