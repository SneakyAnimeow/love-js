#!/usr/bin/env bash
# Copyright (c) 2026 SneakyAnimeow — MIT License (see LICENSE-MIT)

set -euo pipefail

usage() {
  echo "Usage: $0 <stage_dir> <output_appimage> <arch: x86_64|aarch64>" >&2
}

if [ "$#" -ne 3 ]; then
  usage
  exit 1
fi

STAGE_DIR="$1"
OUTPUT_APPIMAGE="$2"
ARCH="$3"

case "$ARCH" in
  x86_64|aarch64) ;;
  *)
    echo "Error: unsupported architecture '$ARCH' (expected x86_64 or aarch64)" >&2
    exit 1
    ;;
esac

if [ ! -d "$STAGE_DIR" ]; then
  echo "Error: stage directory not found: $STAGE_DIR" >&2
  exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

if [ -f "$STAGE_DIR/build/liblove_node.node" ]; then
  NODE_ADDON="$STAGE_DIR/build/liblove_node.node"
elif [ -f "$REPO_ROOT/build/liblove_node.node" ]; then
  NODE_ADDON="$REPO_ROOT/build/liblove_node.node"
else
  echo "Error: missing build/liblove_node.node in $STAGE_DIR" >&2
  exit 1
fi

if ! command -v node >/dev/null 2>&1; then
  echo "Error: node not found on PATH" >&2
  exit 1
fi

WORK_DIR="$(mktemp -d "${TMPDIR:-/tmp}/love-js-appimage.XXXXXX")"
trap 'rm -rf "$WORK_DIR"' EXIT

APPDIR="$WORK_DIR/AppDir"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/lib" "$APPDIR/usr/share/love-js"

# Bundle the Node.js runtime that runs the TypeScript CLI.
NODE_BIN="$(command -v node)"
cp -L "$NODE_BIN" "$APPDIR/usr/bin/node"
chmod 755 "$APPDIR/usr/bin/node"

APP_PAYLOAD_DIR="$APPDIR/usr/share/love-js"
if [ -d "$STAGE_DIR/packages" ]; then
  cp -R "$STAGE_DIR/packages" "$APP_PAYLOAD_DIR/packages"
elif [ -d "$REPO_ROOT/packages" ]; then
  cp -R "$REPO_ROOT/packages" "$APP_PAYLOAD_DIR/packages"
else
  echo "Error: missing packages directory" >&2
  exit 1
fi

for rel in package.json LICENSE-MIT license.txt readme.md; do
  if [ -f "$STAGE_DIR/$rel" ]; then
    cp "$STAGE_DIR/$rel" "$APP_PAYLOAD_DIR/$rel"
  elif [ -f "$REPO_ROOT/$rel" ]; then
    cp "$REPO_ROOT/$rel" "$APP_PAYLOAD_DIR/$rel"
  else
    echo "Error: missing payload file $rel" >&2
    exit 1
  fi
done

mkdir -p "$APP_PAYLOAD_DIR/build"
cp "$NODE_ADDON" "$APP_PAYLOAD_DIR/build/liblove_node.node"
chmod 644 "$APP_PAYLOAD_DIR/build/liblove_node.node"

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
    libGL.so*|libGLX.so*|libGLdispatch.so*|libEGL.so*|libGLESv1_CM.so*|libGLESv2.so*|libOpenGL.so*|libglapi.so*|libdrm.so*|libgbm.so*)
      return 0 ;;
    libX*.so*|libxcb*.so*|libxkbcommon*.so*)
      return 0 ;;
    libwayland*.so*)
      return 0 ;;
  esac
  return 1
}

# Recursively collect non-core shared libraries needed by the native addon and
# by each library we copy, following ldd on every bundled library.
LDD_QUEUE="$WORK_DIR/ldd-queue"
LDD_DONE="$WORK_DIR/ldd-done"
: > "$LDD_DONE"
printf '%s\n' "$NODE_ADDON" > "$LDD_QUEUE"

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
    cp -L "$path" "$APPDIR/usr/lib/$name"
    chmod 644 "$APPDIR/usr/lib/$name"
    printf '%s\n' "$path" >> "$LDD_QUEUE"
  done < <(ldd "$target" 2>/dev/null | awk '{ for (i = 1; i <= NF; i++) if ($i == "=>" && $(i + 1) ~ /^\//) { print $1 "\t" $(i + 1) } }')
done

cat > "$APPDIR/AppRun" <<'EOF'
#!/bin/sh
# Copyright (c) 2026 SneakyAnimeow — MIT License (see LICENSE-MIT)
set -eu

HERE="$(cd "$(dirname "$0")" && pwd)"
export LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$HERE/usr/bin/node" "$HERE/usr/share/love-js/packages/cli/src/index.ts" "$@"
EOF
chmod 755 "$APPDIR/AppRun"

cat > "$APPDIR/love-js.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=love-js
Comment=LÖVE game framework on Node.js
Exec=love-js
Icon=love-js
Terminal=false
Categories=Game;
EOF
chmod 644 "$APPDIR/love-js.desktop"

if [ -f "$REPO_ROOT/platform/unix/love.svg" ]; then
  cp "$REPO_ROOT/platform/unix/love.svg" "$APPDIR/love-js.svg"
else
  cat > "$APPDIR/love-js.svg" <<'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256" viewBox="0 0 256 256">
  <rect width="256" height="256" rx="48" fill="#1b1f2a"/>
  <circle cx="128" cy="128" r="76" fill="#e74a99"/>
</svg>
EOF
fi
chmod 644 "$APPDIR/love-js.svg"

TOOL="/tmp/appimagetool-${ARCH}.AppImage"
if [ ! -s "$TOOL" ]; then
  echo "Downloading appimagetool-${ARCH}.AppImage..."
  TMP_TOOL="${TOOL}.download.$$"
  if ! curl -fsSL --retry 3 -o "$TMP_TOOL" \
    "https://github.com/AppImage/AppImageKit/releases/download/continuous/appimagetool-${ARCH}.AppImage"; then
    rm -f "$TMP_TOOL"
    curl -fsSL --retry 3 -o "$TMP_TOOL" \
      "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-${ARCH}.AppImage"
  fi
  chmod 755 "$TMP_TOOL"
  mv "$TMP_TOOL" "$TOOL"
fi
chmod 755 "$TOOL"

mkdir -p "$(dirname "$OUTPUT_APPIMAGE")"
rm -f "$OUTPUT_APPIMAGE"

ARCH="$ARCH" "$TOOL" --appimage-extract-and-run "$APPDIR" "$OUTPUT_APPIMAGE"

echo "Packaged Linux AppImage: $OUTPUT_APPIMAGE"
