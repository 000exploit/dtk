# DTK Shell (`src/shell/`)

An optional module with two widgets:

- `DtkShell`: hosts layers, wallpaper, focus and modals
- `DtkShellWindow`: a window inside the shell

It is enabled by default and built into `libgtk-4`, with no separate library
or pkg-config file. Use `-Dshell=disabled` to omit it.

The headers are not included by `<gtk/gtk.h>`:

```c
#include <dtk-shell/dtk-shell.h>
#include <dtk-shell/dtk-shell-window.h>
```

The module is kept apart from the core GTK sources, so it can become a separate
library later without API changes. Recovery UI, such as status and navigation
bars, routing and CSS, belongs in the application.

The `shell` test (`tests/test-shell.c`) runs headless.
