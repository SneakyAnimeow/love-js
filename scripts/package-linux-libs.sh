#!/usr/bin/env bash
# Copyright (c) 2026 SneakyAnimeow — MIT License (see LICENSE-MIT)

set -euo pipefail

usage() {
  echo "Usage: $0 <path/to/staged/build/liblove_node.node>" >&2
}

if [ "$#" -ne 1 ]; then
  usage
  exit 1
fi

ADDON="$1"
if [ ! -f "$ADDON" ]; then
  echo "Error: native addon not found: $ADDON" >&2
  exit 1
fi

for tool in ldd patchelf; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Error: required tool '$tool' not found on PATH" >&2
    exit 1
  fi
done

ADDON_DIR="$(cd "$(dirname "$ADDON")" && pwd)"
ADDON="$ADDON_DIR/$(basename "$ADDON")"
LIBS_DIR="$ADDON_DIR/libs"
mkdir -p "$LIBS_DIR"

# Core system libraries that must come from the host (AppImage excludelist).
is_excluded_lib() {
  local name="$1"
  case "$name" in
    linux-vdso.so*|linux-gate.so*|ld-linux*.so*|ld-musl*.so*)
      return 0 ;;
    libc.so*|libm.so*|libdl.so*|libpthread.so*|librt.so*|libresolv.so*|libutil.so*|libnsl.so*|libcrypt.so*|libanl.so*|libBrokenLocale.so*|libmvec.so*|libthread_db.so*|libnss_*.so*)
      return 0 ;;
    libstdc++.so*|libgcc_s.so*|libgcc*.so*)
      return 0 ;;
    libz.so*)
      return 0 ;;
    libGL*.so*|libGLX*.so*|libGLdispatch*.so*|libEGL*.so*|libGLES*.so*|libOpenGL*.so*|libglapi*.so*|libdrm.so*|libgbm.so*)
      return 0 ;;
    libX*.so*|libxcb*.so*|libxkbcommon*.so*)
      return 0 ;;
    libwayland*.so*)
      return 0 ;;
    libexpat.so*|libasound.so*|libpulse*.so*)
      return 0 ;;
  esac
  return 1
}

WORK_DIR="$(mktemp -d "${TMPDIR:-/tmp}/love-js-linux-libs.XXXXXX")"
trap 'rm -rf "$WORK_DIR"' EXIT

# Recursively collect non-core shared libraries needed by the native addon and
# by each library we copy, following ldd on every bundled library.
LDD_QUEUE="$WORK_DIR/ldd-queue"
LDD_DONE="$WORK_DIR/ldd-done"
: > "$LDD_DONE"
printf '%s\n' "$ADDON" > "$LDD_QUEUE"

while [ -s "$LDD_QUEUE" ]; do
  target="$(head -n 1 "$LDD_QUEUE")"
  tail -n +2 "$LDD_QUEUE" > "$LDD_QUEUE.tmp" || true
  mv "$LDD_QUEUE.tmp" "$LDD_QUEUE"

  while IFS=$'\t' read -r name path; do
    [ -n "$name" ] || continue
    [ -n "$path" ] || continue
    if is_excluded_lib "$name"; then
      continue
    fi
    if grep -Fxq "$name" "$LDD_DONE"; then
      continue
    fi
    printf '%s\n' "$name" >> "$LDD_DONE"
    cp -L "$path" "$LIBS_DIR/$name"
    chmod 644 "$LIBS_DIR/$name"
    patchelf --set-rpath '$ORIGIN' "$LIBS_DIR/$name"
    printf '%s\n' "$path" >> "$LDD_QUEUE"
  done < <(ldd "$target" 2>/dev/null | awk '{ for (i = 1; i <= NF; i++) if ($i == "=>" && $(i + 1) ~ /^\//) { print $1 "\t" $(i + 1) } }')
done

patchelf --set-rpath '$ORIGIN/libs' "$ADDON"

COUNT="$(wc -l < "$LDD_DONE" | tr -d ' ')"
echo "Bundled $COUNT Linux shared libraries into $LIBS_DIR"
