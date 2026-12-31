#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Smoke/roundtrip checks for the standalone dtkcss-compile host tool.
set -eu
tool="$1"
src="$2"
fixture="$3"
dir="${TMPDIR:-/tmp}/dtkcss-tool-$$"
trap 'rm -rf "$dir"' EXIT
mkdir -p "$dir"

"$tool" "$src" "$dir/out.dtkcss"
"$tool" --to-css "$fixture" "$dir/fixture.css"
grep -q 'compiled-parent' "$dir/fixture.css"
grep -q ':not(.skip)' "$dir/fixture.css"
grep -q '!important' "$dir/fixture.css"
if grep -q '/\*' "$dir/fixture.css"; then
	echo "canonical CSS retained a comment" >&2
	exit 1
fi
"$tool" --to-css "$fixture" > "$dir/stdout.css"
cmp "$dir/fixture.css" "$dir/stdout.css"
"$tool" "$dir/fixture.css" "$dir/roundtrip.dtkcss"
"$tool" --to-css "$dir/roundtrip.dtkcss" "$dir/roundtrip.css"
cmp "$dir/fixture.css" "$dir/roundtrip.css"
# Rules before @keyframes and @media must normalize canonically on recompile.
cat > "$dir/order.css" <<'CSS'
.style { color: #123456; padding: 4px; }
@media (prefers-color-scheme: dark) { .style { color: #ffffff; } }
@keyframes pulse { from { opacity: 0.2; } to { opacity: 1; } }
.other { border-radius: 5px 6px 7px 8px; animation: pulse 100ms linear; }
CSS
"$tool" "$dir/order.css" "$dir/order1.dtkcss"
"$tool" --to-css "$dir/order1.dtkcss" "$dir/order1.css"
"$tool" "$dir/order1.css" "$dir/order2.dtkcss"
cmp "$dir/order1.dtkcss" "$dir/order2.dtkcss"
"$tool" --to-css "$dir/order2.dtkcss" "$dir/order2.css"
cmp "$dir/order1.css" "$dir/order2.css"
"$tool" "$dir/out.dtkcss" "$dir/out.css" 2>/dev/null || true
if "$tool" --to-css "$dir/out.dtkcss" "$dir/extra" "$dir/extra2" 2>/dev/null; then
	echo "bad usage unexpectedly succeeded" >&2
	exit 1
fi
# Corrupt binary must be rejected with nonzero exit status.
printf 'garbage' > "$dir/bad.dtkcss"
if "$tool" --to-css "$dir/bad.dtkcss" "$dir/bad.css" 2>/dev/null; then
	echo "corrupt binary accepted" >&2
	exit 1
fi
