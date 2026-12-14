#!/usr/bin/env bash
#
# uninstall.sh — remove files installed by install.sh.
#
# The installer records every installed path in
#   $PREFIX/lib/vellum/install-manifest.txt
# This script removes exactly those entries and then prunes empty directories.
# It never removes a directory that still contains unrelated files.
#
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

PREFIX="${PREFIX:-/usr/local}"
DESTDIR="${DESTDIR:-}"
DRY_RUN=0
FORCE=0

usage() {
    cat <<EOF
Vellum UI uninstaller

Usage: $(basename "$0") [options]

Options:
  --prefix DIR     Installation prefix used by install.sh (default: $PREFIX)
  --destdir DIR    Staging root prepended to the prefix (default: empty)
  --dry-run        Print what would be removed without deleting anything
  --force          Succeed even if no install manifest exists
  -h, --help       Show this help

Environment:
  PREFIX, DESTDIR
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
        --prefix)       PREFIX="${2:?--prefix needs a value}"; shift 2 ;;
        --prefix=*)     PREFIX="${1#*=}"; shift ;;
        --destdir)      DESTDIR="${2:?--destdir needs a value}"; shift 2 ;;
        --destdir=*)    DESTDIR="${1#*=}"; shift ;;
        --dry-run)      DRY_RUN=1; shift ;;
        --force)        FORCE=1; shift ;;
        -h|--help)      usage; exit 0 ;;
        *) echo "error: unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
done

[ -n "$PREFIX" ] || { echo "error: --prefix must not be empty" >&2; exit 2; }
[ -n "$DESTDIR" ] || DESTDIR=""

log()  { printf '  %s\n' "$*"; }
run() {
    if [ "$DRY_RUN" -eq 1 ]; then
        printf '  [dry-run] %s\n' "$*"
    else
        "$@"
    fi
}

MANIFEST="$DESTDIR$PREFIX/lib/vellum/install-manifest.txt"

if [ ! -f "$MANIFEST" ]; then
    if [ "$FORCE" -eq 1 ]; then
        log "No manifest at $MANIFEST; nothing to do."
        exit 0
    fi
    echo "error: no install manifest found at:" >&2
    echo "  $MANIFEST" >&2
    echo "Use --force to accept an empty uninstall, or pass the same --prefix/--destdir used at install time." >&2
    exit 1
fi

printf '\nVellum UI uninstaller\n'
printf '  prefix:  %s\n' "$PREFIX"
printf '  destdir: %s\n' "${DESTDIR:-<none>}"
printf '  manifest:%s\n\n' "$MANIFEST"
[ "$DRY_RUN" -eq 1 ] && printf '  mode:    dry-run\n\n'

removed=0
while IFS= read -r rel || [ -n "$rel" ]; do
    # Ignore blank lines, comments and absolute paths (defensive).
    case "$rel" in
        ''|'#'*) continue ;;
        /*) echo "  skipping suspicious absolute manifest entry: $rel" >&2; continue ;;
    esac
    dest="$DESTDIR$PREFIX/$rel"
    if [ -e "$dest" ] || [ -L "$dest" ]; then
        run rm -f -- "$dest"
        removed=$((removed + 1))
    fi
done < "$MANIFEST"

# Remove the manifest itself.
run rm -f -- "$MANIFEST"

# Prune empty directories that the installer created. rmdir fails harmlessly
# when a directory still contains unrelated user files.
for dir in \
    "$DESTDIR$PREFIX/lib/pkgconfig" \
    "$DESTDIR$PREFIX/lib/vellum" \
    "$DESTDIR$PREFIX/lib" \
    "$DESTDIR$PREFIX/include" \
    "$DESTDIR$PREFIX"; do
    [ -d "$dir" ] || continue
    if [ "$DRY_RUN" -eq 1 ]; then
        printf '  [dry-run] rmdir (if empty) %s\n' "$dir"
    else
        rmdir "$dir" 2>/dev/null || true
    fi
done

printf '\nRemoved %d installed file(s).\n' "$removed"
