# SPDX-License-Identifier: LGPL-2.1-or-later
# Native SVG subsystem (GSK-owned; public headers installed under gtk/svg).

svg_sources = files(
  'svg-common.c',
  'svg-css.c',
  'svg-parse.c',
  'svg-raster.c',
  'gtksvg.c',
  'gtksvgerror.c',
  'gtksvgenumtypes.c',
)

# Public headers: src/gsk/svg/gtk/svg/*.h -> include/gtk-4.0/gtk/svg/*.h
install_subdir('gtk',
  install_dir: get_option('includedir') / 'gtk-4.0')
