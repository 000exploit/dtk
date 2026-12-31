/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __DTK_G_STDIO_H__
#define __DTK_G_STDIO_H__
#include <glib.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>
typedef struct stat GStatBuf;
#ifndef g_open
#define g_open open
#define g_creat creat
#define g_rename rename
#define g_mkdir mkdir
#define g_stat stat
#define g_lstat lstat
#define g_remove remove
#define g_fopen fopen
#define g_freopen freopen
#define g_fsync fsync
#define g_chmod chmod
#define g_utime utime
#endif
#endif
