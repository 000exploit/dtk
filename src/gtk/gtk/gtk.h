/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GTK umbrella header — source-compatible subset of GTK 4.
 *
 * Supported widgets include GtkWindow, GtkBox, GtkGrid, GtkStack, GtkOverlay,
 * GtkRevealer, GtkCenterBox, GtkFrame, GtkViewport, GtkScrolledWindow,
 * GtkImage, GtkLabel, GtkButton, GtkPopover/PopoverMenu/MenuButton/PopoverBin,
 * GtkActionable and the extended input widgets. Also exposes the GDK/GSK
 * subset, GdkPaintable/GdkTexture, GdkSnapshot and GtkSnapshot.
 */
#ifndef __GTK_H__
#define __GTK_H__

#define __GTK_H_INSIDE__

#include <glib.h>
#include <glib-object.h>
#include <gio/gio.h>

#include <gdk/gdk.h>
#include <pango/pango.h>
#include <gsk/gsk.h>

#include <gtk/gtkversion.h>
#include <gtk/gtktypes.h>
#include <gtk/gtkenums.h>
#include <gtk/gtksnapshot.h>
#include <gtk/gtkwidget.h>
#include <gtk/gtksizerequest.h>
#include <gtk/gtkwidgetpaintable.h>
#include <gtk/gtkdrawingarea.h>
#include <gtk/gtkflowbox.h>
#include <gtk/gtkbuilder.h>
#include <gtk/gtkbuildable.h>
#include <gtk/gtklayoutmanager.h>
#include <gtk/gtkeventcontroller.h>
#include <gtk/gtkeventcontrollerkey.h>
#include <gtk/gtkeventcontrollermotion.h>
#include <gtk/gtkeventcontrollerscroll.h>
#include <gtk/gtkeventcontrollerfocus.h>
#include <gtk/gtkgesture.h>
#include <gtk/gtkgesturesingle.h>
#include <gtk/gtkgestureclick.h>
#include <gtk/gtkgesturelongpress.h>
#include <gtk/gtkgesturedrag.h>
#include <gtk/gtkgestureswipe.h>
#include <gtk/gtkaccessible.h>
#include <gtk/gtkdragicon.h>
#include <gtk/gtkfilelauncher.h>
#include <gtk/gtkshortcutmanager.h>
#include <gtk/gtkdropcontrollermotion.h>
#include <gtk/gtkselectionfiltermodel.h>
#include <gtk/gtkcustomfilter.h>
#include <gtk/gtkmaplistmodel.h>
#include <gtk/gtkenumlist.h>
#include <gtk/gtkpasswordentrybuffer.h>
#include <gtk/gtktext.h>
#include <gtk/gtkactionable.h>
#include <gtk/gtkorientable.h>
#include <gtk/gtknative.h>
#include <gtk/gtkroot.h>
#include <gtk/gtkwindow.h>
#include <gtk/gtkurilauncher.h>
#include <gtk/gtkapplication.h>
#include <gtk/gtkapplicationwindow.h>
#include <gtk/gtkbox.h>
#include <gtk/gtklabel.h>
#include <gtk/gtkbutton.h>
#include <gtk/gtkadjustment.h>
#include <gtk/gtkscrollable.h>
#include <gtk/gtkshortcut.h>
#include <gtk/gtkmediastream.h>
#include <gtk/gtkmediafile.h>
#include <gtk/gtkeditable.h>
#include <gtk/gtkentry.h>
#include <gtk/gtkentrybuffer.h>
#include <gtk/gtkspinbutton.h>
#include <gtk/gtksearchentry.h>
#include <gtk/gtkexpression.h>
#include <gtk/gtkbitset.h>
#include <gtk/gtkselectionmodel.h>
#include <gtk/gtksingleselection.h>
#include <gtk/gtknoselection.h>
#include <gtk/gtksorter.h>
#include <gtk/gtkcustomsorter.h>
#include <gtk/gtkstringsorter.h>
#include <gtk/gtksortlistmodel.h>
#include <gtk/gtkflattenlistmodel.h>
#include <gtk/gtksectionmodel.h>
#include <gtk/gtklistitem.h>
#include <gtk/gtklistheader.h>
#include <gtk/gtklistitemfactory.h>
#include <gtk/gtksignallistitemfactory.h>
#include <gtk/gtkbuilderlistitemfactory.h>
#include <gtk/gtklistview.h>
#include <gtk/gtkcolumnviewcolumn.h>
#include <gtk/gtkcolumnviewsorter.h>
#include <gtk/gtkcolumnview.h>
#include <gtk/gtkstringfilter.h>
#include <gtk/gtkboolfilter.h>
#include <gtk/gtkmultifilter.h>
#include <gtk/gtkstringlist.h>
#include <gtk/gtkdropdown.h>
#include <gtk/gtkcomboboxtext.h>
#include <gtk/gtktextiter.h>
#include <gtk/gtktextmark.h>
#include <gtk/gtktexttagtable.h>
#include <gtk/gtktextbuffer.h>
#include <gtk/gtktextview.h>
#include <gtk/gtkpicture.h>
#include <gtk/gtkinscription.h>
#include <gtk/gtklevelbar.h>
#include <gtk/gtkactionbar.h>
#include <gtk/gtkwindowhandle.h>
#include <gtk/gtkwindowcontrols.h>
#include <gtk/gtkheaderbar.h>
#include <gtk/gtktogglebutton.h>
#include <gtk/gtkcheckbutton.h>
#include <gtk/gtkswitch.h>
#include <gtk/gtkrange.h>
#include <gtk/gtkscale.h>
#include <gtk/gtkprogressbar.h>
#include <gtk/gtkspinner.h>
#include <gtk/gtkseparator.h>
#include <gtk/gtkscrolledwindow.h>
#include <gtk/gtklistbox.h>
#include <gtk/gtkgrid.h>
#include <gtk/gtkstack.h>
#include <gtk/gtkoverlay.h>
#include <gtk/gtkrevealer.h>
#include <gtk/gtkcenterbox.h>
#include <gtk/gtkframe.h>
#include <gtk/gtkviewport.h>
#include <gtk/gtksizegroup.h>
#include <gtk/gtkimage.h>
#include <gtk/gtkiconpaintable.h>
#include <gtk/gtkdragsource.h>
#include <gtk/gtkdroptarget.h>
#include <gtk/gtkdialogerror.h>
#include <gtk/gtkfilefilter.h>
#include <gtk/gtkfiledialog.h>
#include <gtk/gtkwindowgroup.h>
#include <gtk/gtksearchbar.h>
#include <gtk/gtkdroptargetasync.h>
#include <gtk/gtkmountoperation.h>
#include <gtk/gtksettings.h>
#include <gtk/gtkbinlayout.h>
#include <gtk/gtkicontheme.h>
#include <gtk/gtkpopover.h>
#include <gtk/gtkpopovermenu.h>
#include <gtk/gtkpopoverbin.h>
#include <gtk/gtkmenubutton.h>
#include <gtk/gtkmain.h>
#include <gtk/gtkcssprovider.h>
#include <gtk/gtkstylecontext.h>

#include <gtk/gtksymbolicpaintable.h>
#include <gtk/svg/gtksvg.h>
#include <gtk/gtksvgwidget.h>
#if defined(__has_include)
# if __has_include(<gtk/gtkvirtualkeyboard.h>)
#  include <gtk/gtkvirtualkeyboard.h>
# endif
#endif

#undef __GTK_H_INSIDE__

/**
 * SECTION:gtk
 * @title: GTK
 * @short_description: Widgets, windows, CSS and application support
 *
 * Widgets, windows, CSS and application support
 */

#endif /* __GTK_H__ */
