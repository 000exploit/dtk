# SPDX-License-Identifier: LGPL-2.1-or-later
# Optional DtkVirtualKeyboard on-screen keyboard module. Compiled into
# libgtk-4 when enabled; kept separate (under src/osk) so it can be
# evaluated/split independently (e.g. against stevia-osk for Phosh).
# Public header: <gtk/gtkvirtualkeyboard.h> (include/gtk-4.0/gtk/).

osk_enabled = get_option('osk').allowed()
osk_sources = []
if osk_enabled
  osk_sources = files('gtkvirtualkeyboard.c')
  install_subdir('gtk',
    install_dir: get_option('includedir') / 'gtk-4.0')
endif
