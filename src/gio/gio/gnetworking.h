/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __DTK_G_NETWORKING_H__
#define __DTK_G_NETWORKING_H__
#include <gio/gio.h>
#include <sys/types.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <net/if.h>
#include <arpa/inet.h>
#ifndef T_SRV
#define T_SRV 33
#endif
G_BEGIN_DECLS
_GLIB_EXTERN void g_networking_init(void);
G_END_DECLS
#endif
