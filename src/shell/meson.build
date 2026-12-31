# SPDX-License-Identifier: LGPL-2.1-or-later
# Optional DtkShell/DtkShellWindow module. Compiled into libgtk-4 when
# enabled; isolated here so it can be split into its own library later.
# Public headers stay under <dtk-shell/...> (include/gtk-4.0/dtk-shell).

shell_enabled = get_option('shell').allowed()
shell_sources = []
if shell_enabled
  shell_sources = files(
    'dtk-shell.c',
    'dtk-shell-window.c',
  )
  install_subdir('dtk-shell',
    install_dir: get_option('includedir') / 'gtk-4.0')
endif
