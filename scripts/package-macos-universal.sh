#!/usr/bin/env bash
# Copyright (c) 2026 SneakyAnimeow — MIT License (see LICENSE-MIT)

set -euo pipefail

usage() {
  echo "Usage: $0 <arm64_stage_dir> <x64_stage_dir> <output_zip> <version_tag>" >&2
}

if [ "$#" -ne 4 ]; then
  usage
  exit 1
fi

ARM64_STAGE="$1"
X64_STAGE="$2"
OUTPUT_ZIP="$3"
VERSION_TAG="$4"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

for dir in "$ARM64_STAGE" "$X64_STAGE"; do
  if [ ! -d "$dir" ]; then
    echo "Error: stage directory not found: $dir" >&2
    exit 1
  fi
  if [ ! -f "$dir/build/liblove_node.node" ]; then
    echo "Error: missing build/liblove_node.node in $dir" >&2
    exit 1
  fi
done

WORK_DIR="$(mktemp -d "${TMPDIR:-/tmp}/love-js-macos-universal.XXXXXX")"
trap 'rm -rf "$WORK_DIR"' EXIT

APP_DIR="$WORK_DIR/love-js.app"
CONTENTS="$APP_DIR/Contents"
MACOS_DIR="$CONTENTS/MacOS"
RESOURCES_DIR="$CONTENTS/Resources/app"
mkdir -p "$MACOS_DIR" "$RESOURCES_DIR/build/libs"

copy_payload_dir() {
  local rel="$1"
  if [ -d "$ARM64_STAGE/$rel" ]; then
    cp -R "$ARM64_STAGE/$rel" "$RESOURCES_DIR/$rel"
  elif [ -d "$REPO_ROOT/$rel" ]; then
    cp -R "$REPO_ROOT/$rel" "$RESOURCES_DIR/$rel"
  else
    echo "Error: missing payload directory $rel" >&2
    exit 1
  fi
}

copy_payload_file() {
  local rel="$1"
  if [ -f "$ARM64_STAGE/$rel" ]; then
    cp "$ARM64_STAGE/$rel" "$RESOURCES_DIR/$rel"
  elif [ -f "$REPO_ROOT/$rel" ]; then
    cp "$REPO_ROOT/$rel" "$RESOURCES_DIR/$rel"
  else
    echo "Error: missing payload file $rel" >&2
    exit 1
  fi
}

copy_payload_dir "packages"
for file in package.json LICENSE-MIT license.txt readme.md; do
  copy_payload_file "$file"
done

# Merge the two architecture slices of the native addon into a universal binary.
lipo -create \
  "$ARM64_STAGE/build/liblove_node.node" \
  "$X64_STAGE/build/liblove_node.node" \
  -output "$RESOURCES_DIR/build/liblove_node.node"
chmod 644 "$RESOURCES_DIR/build/liblove_node.node"

# Merge bundled dylibs into universal binaries; copy single-arch libraries as-is.
LIB_NAMES="$WORK_DIR/lib-names.txt"
LIB_NAMES_SORTED="$WORK_DIR/lib-names-sorted.txt"
: > "$LIB_NAMES"
for dir in "$ARM64_STAGE/build/libs" "$X64_STAGE/build/libs"; do
  if [ -d "$dir" ]; then
    for lib in "$dir"/*.dylib; do
      [ -e "$lib" ] || continue
      basename "$lib" >> "$LIB_NAMES"
    done
  fi
done
sort -u "$LIB_NAMES" > "$LIB_NAMES_SORTED"

while IFS= read -r name; do
  [ -n "$name" ] || continue
  arm64_lib="$ARM64_STAGE/build/libs/$name"
  x64_lib="$X64_STAGE/build/libs/$name"
  out_lib="$RESOURCES_DIR/build/libs/$name"
  if [ -f "$arm64_lib" ] && [ -f "$x64_lib" ]; then
    lipo -create "$arm64_lib" "$x64_lib" -output "$out_lib"
  elif [ -f "$arm64_lib" ]; then
    cp "$arm64_lib" "$out_lib"
  elif [ -f "$x64_lib" ]; then
    cp "$x64_lib" "$out_lib"
  else
    continue
  fi
  chmod 644 "$out_lib"
done < "$LIB_NAMES_SORTED"

cat > "$CONTENTS/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key>
  <string>love-js</string>
  <key>CFBundleDisplayName</key>
  <string>love-js</string>
  <key>CFBundleIdentifier</key>
  <string>org.love2d.love-js</string>
  <key>CFBundleVersion</key>
  <string>${VERSION_TAG}</string>
  <key>CFBundleShortVersionString</key>
  <string>${VERSION_TAG}</string>
  <key>CFBundleExecutable</key>
  <string>love-js</string>
  <key>CFBundlePackageType</key>
  <string>APPL</string>
  <key>CFBundleInfoDictionaryVersion</key>
  <string>6.0</string>
  <key>NSHighResolutionCapable</key>
  <true/>
</dict>
</plist>
EOF

cat > "$MACOS_DIR/love-js" <<'EOF'
#!/bin/sh
# Copyright (c) 2026 SneakyAnimeow — MIT License (see LICENSE-MIT)
set -eu

APP_DIR="$(cd "$(dirname "$0")/.." && pwd)"
CLI="$APP_DIR/Resources/app/packages/cli/src/index.ts"

if [ ! -f "$CLI" ]; then
  echo "love-js: missing application entry point at $CLI" >&2
  exit 1
fi

if ! command -v node >/dev/null 2>&1; then
  echo "love-js requires Node.js 22 or newer on PATH, but 'node' was not found." >&2
  exit 1
fi

NODE_MAJOR="$(node -p 'process.versions.node.split(".")[0]' 2>/dev/null || echo 0)"
case "$NODE_MAJOR" in
  ''|*[!0-9]*) NODE_MAJOR=0 ;;
esac
if [ "$NODE_MAJOR" -lt 22 ]; then
  echo "love-js requires Node.js 22 or newer on PATH (found: $(node --version 2>/dev/null || echo unknown))." >&2
  exit 1
fi

exec node "$CLI" "$@"
EOF
chmod 755 "$MACOS_DIR/love-js"

# Ad-hoc sign every Mach-O binary inside the app bundle after all lipo merges.
while IFS= read -r -d '' file; do
  kind="$(file -b "$file")"
  case "$kind" in
    *Mach-O*)
      codesign --force --sign - "$file"
      ;;
  esac
done < <(find "$APP_DIR" -type f -print0)

mkdir -p "$(dirname "$OUTPUT_ZIP")"
rm -f "$OUTPUT_ZIP"
ditto -c -k --sequesterRsrc --keepParent "$APP_DIR" "$OUTPUT_ZIP"

echo "Packaged universal macOS app: $OUTPUT_ZIP"
