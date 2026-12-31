/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK VTE compatibility layer — umbrella public header.
 *
 * Source-compatible subset of libvte 0.84 (vte-2.91-gtk4) implemented with
 * DTK GTK4 and libvterm. Include this header as <vte/vte.h>.
 */
#ifndef __VTE_VTE_H__
#define __VTE_VTE_H__

#include <glib.h>
#include <gtk/gtk.h>

#define __VTE_VTE_H_INSIDE__ 1

#include "vtemacros.h"
#include "vteenums.h"
#include "vteglobals.h"
#include "vteregex.h"
#include "vtepty.h"
#include "vteterminal.h"
#include "vtetypebuiltins.h"
#include "vteversion.h"

#if !defined(VTE_DISABLE_DEPRECATED) || defined(VTE_COMPILATION)
#include "vtedeprecated.h"
#endif

#undef __VTE_VTE_H_INSIDE__

#endif /* __VTE_VTE_H__ */
