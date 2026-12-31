/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef __DTK_G_I18N_LIB_H__
#define __DTK_G_I18N_LIB_H__
#include <glib.h>
#include <string.h>
#include <libintl.h>
#ifndef GETTEXT_PACKAGE
#define GETTEXT_PACKAGE "dtk"
#endif
#ifndef _
#define _(String) ((char *)g_dgettext(GETTEXT_PACKAGE, String))
#endif
#ifndef Q_
#define Q_(String) g_dpgettext(GETTEXT_PACKAGE, String, 0)
#endif
#ifndef N_
#define N_(String) (String)
#endif
#ifndef C_
#define C_(Context, String) g_dpgettext(GETTEXT_PACKAGE, Context "\004" String, strlen(Context) + 1)
#endif
#ifndef NC_
#define NC_(Context, String) (String)
#endif
#endif
