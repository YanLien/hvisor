#!/usr/bin/env bash
# Write CONFIG_* lines from repo-root .config to the board defconfig (sorted).
set -euo pipefail
ARCH="${1:?arch}"
BOARD="${2:?board}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
cd "$ROOT"

OUT="platform/${ARCH}/${BOARD}/kconfig/defconfig"
if [[ ! -f .config ]]; then
	echo "error: no .config in repo root" >&2
	exit 1
fi
configured_arch=$(sed -nE 's/^(# )?ARCH=//p' .config)
configured_board=$(sed -nE 's/^(# )?BOARD=//p' .config)
if [[ -n "$configured_arch" && "$configured_arch" != "$ARCH" ]] ||
   [[ -n "$configured_board" && "$configured_board" != "$BOARD" ]]; then
	echo "error: .config target $configured_arch/$configured_board differs from $ARCH/$BOARD" >&2
	exit 1
fi

# Finish extracting the configuration before opening the board file for writing.
options=$(grep '^CONFIG_' .config | LC_ALL=C sort) || {
	echo "error: failed to extract options from .config" >&2
	exit 1
}
mkdir -p "$(dirname "$OUT")"
printf '%s\n' "$options" >"$OUT"
echo "wrote $OUT"
