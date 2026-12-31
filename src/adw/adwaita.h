/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK Adwaita umbrella header.
 *
 * Include <adwaita.h> to get the complete DTK libadwaita-1 compatible API
 * subset. The layout of these headers is source-compatible with upstream
 * libadwaita 1.10, not ABI-compatible.
 */
#ifndef __ADWAITA_H__
#define __ADWAITA_H__

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define _ADWAITA_INSIDE

#include "adw/adw-version.h"
#include "adw/adw-accent-color.h"
#include "adw/adw-enums.h"
#include "adw/adw-length-unit.h"
#include "adw/adw-main.h"
#include "adw/adw-style-manager.h"
#include "adw/adw-spring-params.h"
#include "adw/adw-bin.h"
#include "adw/adw-clamp.h"
#include "adw/adw-clamp-scrollable.h"
#include "adw/adw-status-page.h"
#include "adw/adw-spinner.h"
#include "adw/adw-banner.h"
#include "adw/adw-avatar.h"
#include "adw/adw-wrap-layout.h"
#include "adw/adw-wrap-box.h"
#include "adw/adw-button-content.h"
#include "adw/adw-preferences-row.h"
#include "adw/adw-action-row.h"
#include "adw/adw-entry-row.h"
#include "adw/adw-password-entry-row.h"
#include "adw/adw-switch-row.h"
#include "adw/adw-spin-row.h"
#include "adw/adw-combo-row.h"
#include "adw/adw-enum-list-model.h"
#include "adw/adw-expander-row.h"
#include "adw/adw-preferences-group.h"
#include "adw/adw-preferences-page.h"
#include "adw/adw-dialog.h"
#include "adw/adw-alert-dialog.h"
#include "adw/adw-message-dialog.h"
#include "adw/adw-preferences-dialog.h"
#include "adw/adw-about-dialog.h"
#include "adw/adw-about-window.h"
#include "adw/adw-shortcuts-item.h"
#include "adw/adw-shortcuts-section.h"
#include "adw/adw-shortcuts-dialog.h"
#include "adw/adw-toast.h"
#include "adw/adw-toast-overlay.h"
#include "adw/adw-easing.h"
#include "adw/adw-animation-target.h"
#include "adw/adw-animation.h"
#include "adw/adw-timed-animation.h"
#include "adw/adw-spring-animation.h"
#include "adw/adw-animation-util.h"
#include "adw/adw-button-row.h"
#include "adw/adw-toggle-group.h"
#include "adw/adw-carousel.h"
#include "adw/adw-carousel-indicator-dots.h"
#include "adw/adw-toolbar-view.h"
#include "adw/adw-header-bar.h"
#include "adw/adw-window-title.h"
#include "adw/adw-navigation-view.h"
#include "adw/adw-navigation-split-view.h"
#include "adw/adw-overlay-split-view.h"
#include "adw/adw-view-stack.h"
#include "adw/adw-view-switcher.h"
#include "adw/adw-view-switcher-bar.h"
#include "adw/adw-inline-view-switcher.h"
#include "adw/adw-breakpoint.h"
#include "adw/adw-breakpoint-bin.h"
#include "adw/adw-layout.h"
#include "adw/adw-layout-slot.h"
#include "adw/adw-multi-layout-view.h"
#include "adw/adw-application.h"
#include "adw/adw-application-window.h"
#include "adw/adw-window.h"
#include "adw/adw-tab-view.h"
#include "adw/adw-tab-bar.h"
#include "adw/adw-tab-overview.h"
#include "adw/adw-tab-button.h"

#undef _ADWAITA_INSIDE

G_END_DECLS

#endif /* __ADWAITA_H__ */
